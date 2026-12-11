Commodore 64 System ROMs & Folder Structure (BMC64)
===================================================

All Commodore 64 files live cleanly under /C64/:
  /C64/bios/       System & drive ROMs (place your ROM files here!)
  /C64/disks/      Disk images (.d64 .g64 .d71 .d81) & .prg files
  /C64/carts/      Cartridge images (.crt .bin)
  /C64/tapes/      Tape images (.tap .t64)
  /C64/prg/        Program files (.prg .p00)
  /C64/snapshots/  BMC64 snapshots

(The root /settings.txt sets dir_convention=1 so BMC64's menus open directly
in /C64/disks, /C64/carts, /C64/tapes, and /C64/snapshots.)

Required ROM files in /C64/bios/:
  kernal    (8,192 bytes)  - C64 KERNAL ROM  (VICE: kernal-901227-03.bin)
  basic     (8,192 bytes)  - C64 BASIC ROM   (VICE: basic-901226-01.bin)
  chargen   (4,096 bytes)  - C64 Character   (VICE: chargen-901225-01.bin)

Recommended drive ROM in /C64/bios/ (for 1541-II disk images .d64 / .g64):
  d1541II  (16,384 bytes)  - 1541-II DOS ROM (VICE: dos1541ii-251968-03.bin)

How It Works:
  Because Commodore ROMs are copyrighted, they are not bundled with this SD
  card image. Drop your legally obtained ROMs into /C64/bios/ — either using
  BMC64's exact names (kernal, basic, chargen, d1541II) OR standard VICE 3.x
  filenames (kernal-901227-03.bin, basic-901226-01.bin, chargen-901225-01.bin,
  dos1541ii-251968-03.bin). The Retro Bare-Metal Boot Menu automatically syncs
  and normalizes them from /C64/bios/ into /C64/ before launching BMC64.
