rtlboot - Bluetooth for the RTL8851BU (USB 0BDA:B851) on Windows 7 x64

Experimental. BACK UP FIRST. FULLY AI SLOPCODED. USE *AT YOUR OWN RISK.*

Download by clicking code then download zip, or cloning the repository.

Steps:
  1. Switch the adapter to Bluetooth mode (eject its virtual CD).
  2. With Zadig (https://zadig.akeo.ie) install WinUSB for 0BDA B851, interface 00.
     Then in Device Manager switch it back to "Generic Bluetooth Adapter".
     Keep the WinUSB driver package installed.
  3. Run install.bat as administrator. "install.bat check" only reports drivers.
  4. Restart, or run:  schtasks /run /tn rtlboot
  Log: %ProgramFiles%\rtlboot\rtlboot.log

Build (MinGW-w64):
    ```x86_64-w64-mingw32-gcc -O2 -s -static -D_WIN32_WINNT=0x0601 rtlboot.c -o rtlboot.exe
    -lwinusb -lsetupapi -lnewdev -lcfgmgr32 -lole32 -ladvapi32 -luser32```   (one line)

License: GPL-2.0 (see LICENSE.txt). Firmware parsing follows Linux drivers/bluetooth/btrtl.c.
