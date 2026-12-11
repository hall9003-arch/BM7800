//
// main.cpp - Entry point for the BM-Atari Boot Menu kernel (Pi 4 & Pi 5).
//

#include "bootmenu.h"
#include <circle/startup.h>

int main(void) {
  static CBootMenuKernel Kernel;
  if (!Kernel.Initialize()) {
    halt();
    return EXIT_HALT;
  }

  TBootMenuShutdown mode = Kernel.Run();
  if (mode == BootShutdownReboot) {
    reboot();
    return EXIT_REBOOT;
  }
  halt();
  return EXIT_HALT;
}
