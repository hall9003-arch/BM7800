//
// bootmenu.h - Bare-metal Atari Multi-System Boot Menu for Raspberry Pi 4 & 5.
//
// BM7800 / BM-Atari Boot Menu
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program.  If not, see <https://www.gnu.org/licenses/>.
//

#ifndef BM_BOOTMENU_H_
#define BM_BOOTMENU_H_

#if !defined(RASPPI) || RASPPI < 4
#error "BM-Atari Boot Menu supports Raspberry Pi 4 and Raspberry Pi 5 only."
#endif

#include <SDCard/emmc.h>
#include <circle/actled.h>
#include <circle/bcmframebuffer.h>
#include <circle/cputhrottle.h>
#include <circle/devicenameservice.h>
#include <circle/exceptionhandler.h>
#include <circle/gpiomanager.h>
#include <circle/gpiopin.h>
#include <circle/interrupt.h>
#include <circle/koptions.h>
#include <circle/logger.h>
#include <circle/nulldevice.h>
#include <circle/sched/scheduler.h>
#include <circle/serial.h>
#include <circle/spinlock.h>
#include <circle/timer.h>
#include <circle/types.h>
#include <circle/usb/usbgamepad.h>
#include <circle/usb/usbhcidevice.h>
#include <circle/usb/usbkeyboard.h>
#include <fatfs/ff.h>
#include <stdint.h>

#include "../options.h"
#include "bootmenu_config.h"

#define BM_MENU_MAX_KBDS 4
#define BM_MENU_MAX_PADS 4

enum TBootMenuShutdown { BootShutdownNone, BootShutdownHalt, BootShutdownReboot };

class CBootMenuKernel {
public:
  CBootMenuKernel(void);
  ~CBootMenuKernel(void);

  bool Initialize(void);
  TBootMenuShutdown Run(void);

  void RequestPowerOff(void) { m_bPowerOffRequested = true; }
  static CBootMenuKernel *Get(void) { return s_pThis; }

private:
  // Display canvas (640x360 ARGB8888 scaled cleanly to any HDMI display)
  enum { CANVAS_W = 640, CANVAS_H = 360 };

  bool InitDisplay(void);
  void PresentCanvas(void);
  void Render(double countdown_left, const char *status_msg, bool status_error);

  void FillRect(int x, int y, int w, int h, uint32_t col);
  void DrawBorder(int x, int y, int w, int h, int thickness, uint32_t col);
  void DrawChar(int x, int y, char c, uint32_t fg, int scale);
  void DrawText(int x, int y, const char *s, uint32_t fg, int scale);
  void DrawTextCentered(int y, const char *s, uint32_t fg, int scale);

  // Storage & Tryboot
  bool FileExists(const char *path);
  bool FileExistsWithSize(const char *path, unsigned expected_size);
  bool FilesEqual(const char *path_a, const char *path_b);
  bool CopyFile(const char *src_path, const char *dst_path);
  void ScanC64RomDir(const char *dir_path, bool drives_only, bool sync_if_changed);
  void PrepareC64Roms(void);
  void LoadSettings(void);
  bool SaveSettings(void);
  bool LaunchTarget(enum bm_boot_target target, char *err_buf, size_t err_size);
  void PowerOff(void);

  // Input
  enum TNavAction {
    NavNone = 0,
    NavUp,
    NavDown,
    NavLeft,
    NavRight,
    NavOk,
    NavBoot7800,
    NavBoot800XL,
    NavBootC64,
    NavBootColeco,
    NavBoot2600,
    NavBootFBNeo,
    NavPowerOff
  };
  void UpdateUSB(void);
  void SetupKeyboards(void);
  void SetupGamePads(void);
  void SetupGPIO(void);
  TNavAction PollInput(void);

  static void KeyStatusHandlerRaw(unsigned char ucModifiers,
                                  const unsigned char RawKeys[6], void *pArg);
  static void KeyboardRemovedHandler(CDevice *pDevice, void *pContext);
  static void GamePadStatusHandler(unsigned nDeviceIndex,
                                   const TGamePadState *pState);
  static void GamePadRemovedHandler(CDevice *pDevice, void *pContext);
  void PushKey(int usage);

private:
  CActLED mActLED;
  CKernelOptions mKernelOptions;
  Options mOptions;
  CDeviceNameService mDeviceNameService;
  CNullDevice mNullDevice;
  CExceptionHandler mExceptionHandler;
  CInterruptSystem mInterrupt;
  CSerialDevice mSerial;
  CTimer mTimer;
  CLogger mLogger;
  CScheduler mScheduler;
  CGPIOManager mGPIOManager;
  CCPUThrottle mCPUThrottle;
  CEMMCDevice mEMMC;
  FATFS mFileSystem;
  CUSBHCIDevice mUSBHCI;

  CBcmFrameBuffer *m_pFB;
  unsigned m_nFBWidth;
  unsigned m_nFBHeight;
  unsigned m_nFBPitch;
  unsigned m_nFBDepth;
  uint32_t *m_pCanvas;
  uint32_t *m_pLineBuf;

  struct bm_bootmenu_settings m_Settings;
  bool m_bTargetReady[BM_TARGET_COUNT];
  bool m_bC64RomPresent[BM_C64_ROM_COUNT];
  bool m_bC64RomsReady;
  int m_nSelected; // 0..3 = systems, 4 = AutoBoot timer, 5 = Shut Down
  volatile bool m_bPowerOffRequested;

  // USB keyboards
  CUSBKeyboardDevice *m_pKeyboard[BM_MENU_MAX_KBDS];
  unsigned m_KeyboardIdx[BM_MENU_MAX_KBDS];
  unsigned char m_PrevKeys[BM_MENU_MAX_KBDS][6];
  enum { KEY_Q_SIZE = 32 };
  volatile unsigned m_KeyHead;
  volatile unsigned m_KeyTail;
  unsigned char m_KeyQueue[KEY_Q_SIZE];

  // USB gamepads
  CUSBGamePadDevice *m_pGamePad[BM_MENU_MAX_PADS];
  volatile int m_PadState[BM_MENU_MAX_PADS];
  int m_PadAxisX[BM_MENU_MAX_PADS];
  int m_PadAxisY[BM_MENU_MAX_PADS];
  int m_PrevPadBits;

  // GPIO joystick Port 1
  bool m_bGPIO;
  CGPIOPin *m_pJoyPins[6];
  int m_PrevGpioBits;

  CSpinLock m_Lock;
  static CBootMenuKernel *s_pThis;
};

#endif
