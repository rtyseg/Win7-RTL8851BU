/* Realtek "RTBTCore" (v2) patch parser, after Linux drivers/bluetooth/btrtl.c (GPL-2.0) */
#include <stdint.h>
#include <string.h>
typedef struct { const uint8_t *p; uint32_t len; uint8_t prio; } Sub;
static uint32_t le32(const uint8_t *p){return p[0]|p[1]<<8|p[2]<<16|(uint32_t)p[3]<<24;}
/* returns bytes written to out, or -1 */
static int build_patch(const uint8_t *f, uint32_t flen, uint8_t rom, uint8_t key, uint8_t *out){
    Sub s[256]; int n=0,total=0; uint32_t pos=20,end,i,ns;
    if(flen<27||memcmp(f,"RTBTCore",8)) return -1;
    end=flen-7; ns=le32(f+16);
    for(i=0;i<ns&&pos+8<=end;i++){
        uint32_t op=le32(f+pos),sl=le32(f+pos+4),q,stop; int c,k;
        pos+=8; if(sl>end-pos) break;
        q=pos; stop=pos+sl; pos=stop;
        if(op<1||op>3||(op==3&&!key)||sl<4) continue;
        c=f[q]|f[q+1]<<8; q+=4;
        for(k=0;k<c&&q+8<=stop;k++){
            const uint8_t *h=f+q; uint32_t l=le32(h+4); int at;
            q+=8; if(l>stop-q) break;
            q+=l;
            if(h[0]!=rom+1||(op==3&&h[2]!=key)||n==256) continue;
            for(at=0;at<n&&s[at].prio<h[1];at++);
            memmove(s+at+1,s+at,(n-at)*sizeof(Sub));
            s[at].p=h+8; s[at].len=l; s[at].prio=h[1]; n++;
        }
    }
    for(i=0;i<(uint32_t)n;i++){memcpy(out+total,s[i].p,s[i].len); total+=s[i].len;}
    return total?total:-1;
}
