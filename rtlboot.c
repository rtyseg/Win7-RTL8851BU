/* rtlboot: loads Realtek Bluetooth firmware for USB 0BDA:B851 on Windows 7 x64. GPL-2.0 */
#include <windows.h>
#include <setupapi.h>
#include <winusb.h>
#include <objbase.h>
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <newdev.h>
#include <cfgmgr32.h>
#include <winioctl.h>
#include <stdarg.h>
#include "fw.h"

static WINUSB_INTERFACE_HANDLE usb;

static int find_path(char *path,size_t size){
    HDEVINFO all=SetupDiGetClassDevsA(NULL,"USB",NULL,DIGCF_PRESENT|DIGCF_ALLCLASSES),set;
    SP_DEVINFO_DATA d={sizeof(d)}; DWORD i,j,k;
    for(i=0;SetupDiEnumDeviceInfo(all,i,&d);i++){
        char id[512]={0},g[512]={0}; DWORD n=sizeof(g)-2,c; HKEY key; WCHAR w[64]; GUID guid;
        SetupDiGetDeviceInstanceIdA(all,&d,id,sizeof(id),NULL);
        for(j=0;id[j];j++) id[j]=toupper((unsigned char)id[j]);
        if(!strstr(id,"VID_0BDA&PID_B851&MI_00")) continue;
        key=SetupDiOpenDevRegKey(all,&d,DICS_FLAG_GLOBAL,0,DIREG_DEV,KEY_READ);
        if(key==INVALID_HANDLE_VALUE) continue;
        c=RegQueryValueExA(key,"DeviceInterfaceGUIDs",NULL,NULL,(BYTE*)g,&n);
        if(c){n=sizeof(g)-2; c=RegQueryValueExA(key,"DeviceInterfaceGUID",NULL,NULL,(BYTE*)g,&n);}
        RegCloseKey(key);
        if(c) continue;
        MultiByteToWideChar(CP_ACP,0,g,-1,w,64);
        if(CLSIDFromString(w,&guid)!=S_OK) continue;
        set=SetupDiGetClassDevsA(&guid,NULL,NULL,DIGCF_PRESENT|DIGCF_DEVICEINTERFACE);
        SP_DEVICE_INTERFACE_DATA itf={sizeof(itf)};
        for(k=0;SetupDiEnumDeviceInterfaces(set,NULL,&guid,k,&itf);k++){
            union{SP_DEVICE_INTERFACE_DETAIL_DATA_A d;char b[1024];}u;
            u.d.cbSize=sizeof(u.d);
            if(!SetupDiGetDeviceInterfaceDetailA(set,&itf,&u.d,sizeof(u),NULL,NULL)) continue;
            char low[1024]={0};
            for(j=0;u.d.DevicePath[j]&&j<1023;j++) low[j]=tolower((unsigned char)u.d.DevicePath[j]);
            if(strstr(low,"vid_0bda&pid_b851&mi_00")){snprintf(path,size,"%s",u.d.DevicePath);return 1;}
        }
    }
    return 0;
}

/* send one HCI command, wait for its Command Complete; returns parameter length */
static int hci(uint16_t op,const void *par,int plen,uint8_t *rp,int max){
    uint8_t cmd[258]={(uint8_t)op,(uint8_t)(op>>8),(uint8_t)plen},ev[600];
    WINUSB_SETUP_PACKET sp={0x20,0,0,0,(USHORT)(plen+3)};
    ULONG got; int have=0,tries;
    if(plen) memcpy(cmd+3,par,plen);
    if(!WinUsb_ControlTransfer(usb,sp,cmd,plen+3,&got,NULL)) return -1;
    for(tries=0;tries<20;tries++){
        if(!WinUsb_ReadPipe(usb,0x81,ev+have,sizeof(ev)-have,&got,NULL)) return -1;
        have+=got;
        if(have<2||have<ev[1]+2) continue;
        if(ev[0]==0x0e&&ev[1]>=3&&(ev[3]|ev[4]<<8)==op){
            int n=ev[1]-3; if(n>max) n=max;
            memcpy(rp,ev+5,n); return n;
        }
        have=0;
    }
    return -1;
}


static void say(const char *fmt,...){
    va_list a; SYSTEMTIME t; GetLocalTime(&t);
    printf("%02d:%02d:%02d ",t.wHour,t.wMinute,t.wSecond);
    va_start(a,fmt); vprintf(fmt,a); va_end(a); printf("\n"); fflush(stdout);
}

/* present device whose instance ID contains key */
static int present(const char *key){
    HDEVINFO s=SetupDiGetClassDevsA(NULL,"USB",NULL,DIGCF_PRESENT|DIGCF_ALLCLASSES);
    SP_DEVINFO_DATA d={sizeof(d)}; DWORD i; int found=0;
    for(i=0;!found&&SetupDiEnumDeviceInfo(s,i,&d);i++){
        char id[512]={0}; SetupDiGetDeviceInstanceIdA(s,&d,id,sizeof(id),NULL);
        CharUpperA(id); found=strstr(id,key)!=NULL;
    }
    SetupDiDestroyDeviceInfoList(s); return found;
}

/* eject the adapter's virtual CD, and only that one */
static void eject_cd(void){
    static const GUID cdrom={0x53f56308,0xb6bf,0x11d0,{0x94,0xf2,0x00,0xa0,0xc9,0x1e,0xfb,0x8b}};
    HDEVINFO s=SetupDiGetClassDevsA(&cdrom,NULL,NULL,DIGCF_PRESENT|DIGCF_DEVICEINTERFACE);
    SP_DEVICE_INTERFACE_DATA itf={sizeof(itf)}; DWORD k,got;
    for(k=0;SetupDiEnumDeviceInterfaces(s,NULL,&cdrom,k,&itf);k++){
        union{SP_DEVICE_INTERFACE_DETAIL_DATA_A d;char b[1024];}u; SP_DEVINFO_DATA dd={sizeof(dd)};
        DEVINST node; int up,ours=0;
        u.d.cbSize=sizeof(u.d);
        if(!SetupDiGetDeviceInterfaceDetailA(s,&itf,&u.d,sizeof(u),NULL,&dd)) continue;
        node=dd.DevInst;
        for(up=0;up<4&&!ours;up++){
            char id[512]={0};
            if(CM_Get_Device_IDA(node,id,sizeof(id),0)) break;
            CharUpperA(id); ours=strstr(id,"VID_0BDA&PID_1A2B")!=NULL;
            if(CM_Get_Parent(&node,node,0)) break;
        }
        if(!ours) continue;
        HANDLE h=CreateFileA(u.d.DevicePath,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,OPEN_EXISTING,0,NULL);
        if(h==INVALID_HANDLE_VALUE){say("cannot open virtual CD (%lu)",GetLastError());continue;}
        int ok=DeviceIoControl(h,IOCTL_STORAGE_EJECT_MEDIA,NULL,0,NULL,0,&got,NULL);
        say("eject virtual CD: %s",ok?"sent":"failed");
        CloseHandle(h);
    }
    SetupDiDestroyDeviceInfoList(s);
}

/* newest oem*.inf that names our interface and WinUSB (the one Zadig installed) */
static int zadig_inf(char *out){
    char dir[MAX_PATH],pat[MAX_PATH],path[MAX_PATH]; WIN32_FIND_DATAA fd; FILETIME best={0,0}; int found=0;
    static char b[1<<18];
    GetWindowsDirectoryA(dir,sizeof(dir)); snprintf(pat,sizeof(pat),"%s\\inf\\oem*.inf",dir);
    HANDLE h=FindFirstFileA(pat,&fd);
    if(h==INVALID_HANDLE_VALUE) return 0;
    do{
        snprintf(path,sizeof(path),"%s\\inf\\%s",dir,fd.cFileName);
        FILE *f=fopen(path,"rb"); if(!f) continue;
        size_t n=fread(b,1,sizeof(b)-1,f),i,m=0; fclose(f);
        for(i=0;i<n;i++) if(b[i]) b[m++]=toupper((unsigned char)b[i]);  /* also flattens UTF-16 */
        b[m]=0;
        if(strstr(b,"PID_B851&MI_00")&&strstr(b,"WINUSB")&&CompareFileTime(&fd.ftLastWriteTime,&best)>=0){
            best=fd.ftLastWriteTime; strcpy(out,path); found=1;
        }
    }while(FindNextFileA(h,&fd));
    FindClose(h); return found;
}

static int set_driver(const char *inf){
    BOOL reboot=FALSE; int t;
    for(t=0;t<5;t++){
        if(UpdateDriverForPlugAndPlayDevicesA(NULL,"USB\\VID_0BDA&PID_B851&MI_00",inf,
               INSTALLFLAG_FORCE|INSTALLFLAG_NONINTERACTIVE,&reboot)){
            say("driver set from %s%s",inf,reboot?" (Windows asks for a reboot)":""); return 1;
        }
        say("driver change failed: %08lx",GetLastError()); Sleep(3000);
    }
    return 0;
}

static int upload(void){
    char path[1024],file[MAX_PATH]; int t,len,i,frags,j=0; uint8_t r[64],rom,key; uint32_t flen;
    static uint8_t fw[1<<18],patch[1<<18]; HANDLE h; FILE *f; ULONG ms=3000;
    GetModuleFileNameA(NULL,file,sizeof(file));
    strcpy(strrchr(file,'\\')+1,"rtl8851b_bt_fw_rom_patch.dat");
    f=fopen(file,"rb"); if(!f){say("firmware file missing");return 0;}
    flen=fread(fw,1,sizeof(fw),f); fclose(f);
    for(t=0;t<30&&!find_path(path,sizeof(path));t++) Sleep(1000);
    if(t==30){say("WinUSB interface did not appear");return 0;}
    h=CreateFileA(path,GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,OPEN_EXISTING,FILE_FLAG_OVERLAPPED,NULL);
    if(h==INVALID_HANDLE_VALUE||!WinUsb_Initialize(h,&usb)){say("cannot open adapter (%lu)",GetLastError());return 0;}
    WinUsb_SetPipePolicy(usb,0x81,PIPE_TRANSFER_TIMEOUT,sizeof(ms),&ms);
    int ok=0;
    do{
        if(hci(0x1001,NULL,0,r,sizeof(r))<9||r[0]){say("no version reply");break;}
        if((r[7]|r[8]<<8)!=0x8851){say("firmware already loaded");ok=1;break;}
        if(hci(0xfc6d,NULL,0,r,sizeof(r))<2||r[0]) break;
        rom=r[1];
        static const uint8_t sec[5]={0x10,0xa4,0xad,0x00,0xb0};
        if(hci(0xfc61,sec,5,r,sizeof(r))!=3||r[0]) break;
        key=r[1];
        len=build_patch(fw,flen,rom,key,patch);
        if(len<0){say("no patch for this chip");break;}
        frags=len/252+1;
        for(i=0;i<frags;i++){
            uint8_t d[253]; int n=252,idx=j++;
            if(idx==0x7f) j=1;
            if(i==frags-1){idx|=0x80;n=len%252;}
            d[0]=idx; memcpy(d+1,patch+i*252,n);
            if(hci(0xfc20,d,n+1,r,sizeof(r))!=2||r[0]) break;
        }
        if(i==frags){say("uploaded %d bytes",len);ok=1;} else say("upload failed at block %d",i);
    }while(0);
    WinUsb_Free(usb); CloseHandle(h);      /* release before the driver changes */
    return ok;
}

int main(void){
    char log[MAX_PATH],winusb[MAX_PATH],bth[MAX_PATH]; int t,ok;
    GetModuleFileNameA(NULL,log,sizeof(log)); strcpy(strrchr(log,'\\')+1,"rtlboot.log");
    freopen(log,"w",stdout);
    say("start");
    for(t=0;t<60&&!present("VID_0BDA&PID_B851&MI_00");t++){
        if(present("VID_0BDA&PID_1A2B")&&t%5==0) eject_cd();
        Sleep(1000);
    }
    if(t==60){say("adapter not found");return 1;}
    if(!zadig_inf(winusb)){say("Zadig's WinUSB driver is not installed");return 1;}
    GetWindowsDirectoryA(bth,sizeof(bth)); strcat(bth,"\\inf\\bth.inf");
    Sleep(3000);                             /* let Windows finish setting it up */
    ok=set_driver(winusb)&&upload();
    if(!set_driver(bth)) ok=0;               /* always try to restore Bluetooth */
    say(ok?"done":"FAILED");
    return !ok;
}
