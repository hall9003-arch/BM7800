Commodore 64 System ROMs (BMC64)
================================

BMC64 cannot start without the Commodore 64 system ROM files in this folder
(/C64/ on the SD card). Because Commodore ROMs are copyrighted, they are not
bundled with this SD card image.

Required ROM files in /C64/:
  kernal    (8,192 bytes)  - C64 KERNAL ROM  (VICE: kernal-901227-03.bin)
  basic     (8,192 bytes)  - C64 BASIC ROM   (VICE: basic-901226-01.bin)
  chargen   (4,096 bytes)  - C64 Character   (VICE: chargen-901225-01.bin)

Recommended drive ROM (for 1541-II disk images .d64 / .g64):
  d1541II  (16,384 bytes)  - 1541-II DOS ROM (VICE: dos1541ii-251968-03.bin)

Tip:
  You can either rename these files to exact lowercase/extensionless names
  (kernal, basic, chargen, d1541II), OR simply drop standard VICE 3.x ROM
  files (kernal-901227-03.bin, basic-901226-01.bin, chargen-901225-01.bin,
  dos1541ii-251968-03.bin) into /C64/ — the Retro Bare-Metal Boot Menu will
  automatically detect and copy them to the exact names BMC64 expects!
