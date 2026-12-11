//
// bootmenu.cpp - Bare-metal Atari Multi-System Boot Menu for Raspberry Pi 4 & 5.
//
// Lets the user choose between Atari 7800 (BM7800) and Atari 800XL (BMA800XL)
// on a single FAT32 SD card using Raspberry Pi 4 & 5 native hardware tryboot
// (mailbox tag 0x00038064 + SD:/tryboot.txt + CBcmWatchdog::Restart(0)).
//

#include "bootmenu.h"

#include "../gamepad_profiles.h"
#include "../host.h"
#include "../pi45/board.h"
#include "../usb_hid_keys.h"

#include <circle/bcmpropertytags.h>
#include <circle/bcmwatchdog.h>
#include <circle/machineinfo.h>
#include <circle/startup.h>
#include <circle/synchronize.h>
#include <stdio.h>
#include <string.h>

static const char FromMenu[] = "bootmenu";

// Raspberry Pi firmware mailbox tags
static const u32 TagNotifyReboot   = 0x00030048;
static const u32 TagSetRebootFlags = 0x00038064;
static const u32 RebootFlagTryboot = 1;

// Port 1 GPIO pins (BMC64/BMA800XL/BM7800 Config 1: Up, Down, Left, Right, Fire1, Fire2)
static const unsigned kPort1Gpio[6] = {17, 18, 27, 22, 23, 24};

// ARGB8888 palette
static const uint32_t kColBg         = 0xFF0B0E18;
static const uint32_t kColPanel      = 0xFF141B2D;
static const uint32_t kColCard       = 0xFF1A243C;
static const uint32_t kColCardSel    = 0xFF233B6B;
static const uint32_t kColBorder     = 0xFF33476E;
static const uint32_t kColBorderSel  = 0xFFFFB830;
static const uint32_t kColText       = 0xFFF2F6FF;
static const uint32_t kColMuted      = 0xFF9FB0CF;
static const uint32_t kColGold       = 0xFFFFC845;
static const uint32_t kColReady      = 0xFF4ADE80;
static const uint32_t kColError      = 0xFFFF5C6C;
static const uint32_t kColStripe1    = 0xFFE53935;
static const uint32_t kColStripe2    = 0xFFFB8C00;
static const uint32_t kColStripe3    = 0xFFFDD835;
static const uint32_t kColStripe4    = 0xFF43A047;
static const uint32_t kColStripe5    = 0xFF1E88E5;

// Embedded 8x8 ASCII bitmap font (ASCII 32..126)
static const uint8_t kFont8x8[95][8] = {
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, {0x18,0x3C,0x3C,0x18,0x18,0x00,0x18,0x00},
    {0x6C,0x6C,0x48,0x00,0x00,0x00,0x00,0x00}, {0x6C,0x6C,0xFE,0x6C,0xFE,0x6C,0x6C,0x00},
    {0x18,0x7E,0xC0,0x7C,0x06,0xFC,0x18,0x00}, {0x00,0xC6,0xCC,0x18,0x30,0x66,0xC6,0x00},
    {0x38,0x6C,0x38,0x76,0xDC,0xCC,0x76,0x00}, {0x30,0x30,0x60,0x00,0x00,0x00,0x00,0x00},
    {0x18,0x30,0x60,0x60,0x60,0x30,0x18,0x00}, {0x60,0x30,0x18,0x18,0x18,0x30,0x60,0x00},
    {0x00,0x66,0x3C,0xFF,0x3C,0x66,0x00,0x00}, {0x00,0x18,0x18,0x7E,0x18,0x18,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x30}, {0x00,0x00,0x00,0x7E,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x00}, {0x06,0x0C,0x18,0x30,0x60,0xC0,0x80,0x00},
    {0x7C,0xC6,0xCE,0xDE,0xF6,0xE6,0x7C,0x00}, {0x18,0x38,0x18,0x18,0x18,0x18,0x7E,0x00},
    {0x7C,0xC6,0x06,0x1C,0x30,0x60,0xFE,0x00}, {0x7C,0xC6,0x06,0x3C,0x06,0xC6,0x7C,0x00},
    {0x1C,0x3C,0x6C,0xCC,0xFE,0x0C,0x0C,0x00}, {0xFE,0xC0,0xFC,0x06,0x06,0xC6,0x7C,0x00},
    {0x38,0x60,0xC0,0xFC,0xC6,0xC6,0x7C,0x00}, {0xFE,0xC6,0x0C,0x18,0x30,0x30,0x30,0x00},
    {0x7C,0xC6,0xC6,0x7C,0xC6,0xC6,0x7C,0x00}, {0x7C,0xC6,0xC6,0x7E,0x06,0x0C,0x78,0x00},
    {0x00,0x18,0x18,0x00,0x00,0x18,0x18,0x00}, {0x00,0x18,0x18,0x00,0x00,0x18,0x18,0x30},
    {0x0C,0x18,0x30,0x60,0x30,0x18,0x0C,0x00}, {0x00,0x00,0x7E,0x00,0x7E,0x00,0x00,0x00},
    {0x60,0x30,0x18,0x0C,0x18,0x30,0x60,0x00}, {0x7C,0xC6,0x0C,0x18,0x18,0x00,0x18,0x00},
    {0x7C,0xC6,0xDE,0xDE,0xDC,0xC0,0x7C,0x00}, {0x38,0x6C,0xC6,0xFE,0xC6,0xC6,0xC6,0x00},
    {0xFC,0x66,0x66,0x7C,0x66,0x66,0xFC,0x00}, {0x3C,0x66,0xC0,0xC0,0xC0,0x66,0x3C,0x00},
    {0xF8,0x6C,0x66,0x66,0x66,0x6C,0xF8,0x00}, {0xFE,0x62,0x68,0x78,0x68,0x62,0xFE,0x00},
    {0xFE,0x62,0x68,0x78,0x68,0x60,0xF0,0x00}, {0x3C,0x66,0xC0,0xC0,0xCE,0x66,0x3E,0x00},
    {0xC6,0xC6,0xC6,0xFE,0xC6,0xC6,0xC6,0x00}, {0x3C,0x18,0x18,0x18,0x18,0x18,0x3C,0x00},
    {0x1E,0x0C,0x0C,0x0C,0xCC,0xCC,0x78,0x00}, {0xE6,0x66,0x6C,0x78,0x6C,0x66,0xE6,0x00},
    {0xF0,0x60,0x60,0x60,0x62,0x66,0xFE,0x00}, {0xC6,0xEE,0xFE,0xD6,0xC6,0xC6,0xC6,0x00},
    {0xC6,0xE6,0xF6,0xDE,0xCE,0xC6,0xC6,0x00}, {0x7C,0xC6,0xC6,0xC6,0xC6,0xC6,0x7C,0x00},
    {0xFC,0x66,0x66,0x7C,0x60,0x60,0xF0,0x00}, {0x7C,0xC6,0xC6,0xC6,0xD6,0xDE,0x7C,0x06},
    {0xFC,0x66,0x66,0x7C,0x6C,0x66,0xE6,0x00}, {0x7C,0xC6,0xE0,0x78,0x0E,0xC6,0x7C,0x00},
    {0x7E,0x5A,0x18,0x18,0x18,0x18,0x3C,0x00}, {0xC6,0xC6,0xC6,0xC6,0xC6,0xC6,0x7C,0x00},
    {0xC6,0xC6,0xC6,0xC6,0x6C,0x38,0x10,0x00}, {0xC6,0xC6,0xC6,0xD6,0xFE,0xEE,0xC6,0x00},
    {0xC6,0xC6,0x6C,0x38,0x6C,0xC6,0xC6,0x00}, {0x66,0x66,0x66,0x3C,0x18,0x18,0x3C,0x00},
    {0xFE,0xC6,0x0C,0x18,0x30,0x66,0xFE,0x00}, {0x3C,0x30,0x30,0x30,0x30,0x30,0x3C,0x00},
    {0xC0,0x60,0x30,0x18,0x0C,0x06,0x02,0x00}, {0x3C,0x0C,0x0C,0x0C,0x0C,0x0C,0x3C,0x00},
    {0x10,0x38,0x6C,0xC6,0x00,0x00,0x00,0x00}, {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0xFF},
    {0x30,0x18,0x0C,0x00,0x00,0x00,0x00,0x00}, {0x00,0x00,0x78,0x0C,0x7C,0xCC,0x76,0x00},
    {0xE0,0x60,0x7C,0x66,0x66,0x66,0xDC,0x00}, {0x00,0x00,0x7C,0xC6,0xC0,0xC6,0x7C,0x00},
    {0x1C,0x0C,0x7C,0xCC,0xCC,0xCC,0x76,0x00}, {0x00,0x00,0x7C,0xC6,0xFE,0xC0,0x7C,0x00},
    {0x38,0x6C,0x60,0xF8,0x60,0x60,0xF0,0x00}, {0x00,0x00,0x76,0xCC,0xCC,0x7C,0x0C,0x78},
    {0xE0,0x60,0x6C,0x76,0x66,0x66,0xE6,0x00}, {0x18,0x00,0x38,0x18,0x18,0x18,0x3C,0x00},
    {0x06,0x00,0x0E,0x06,0x06,0x66,0x66,0x3C}, {0xE0,0x60,0x66,0x6C,0x78,0x6C,0xE6,0x00},
    {0x38,0x18,0x18,0x18,0x18,0x18,0x3C,0x00}, {0x00,0x00,0xEC,0xFE,0xD6,0xD6,0xC6,0x00},
    {0x00,0x00,0xDC,0x66,0x66,0x66,0x66,0x00}, {0x00,0x00,0x7C,0xC6,0xC6,0xC6,0x7C,0x00},
    {0x00,0x00,0xDC,0x66,0x66,0x7C,0x60,0xF0}, {0x00,0x00,0x76,0xCC,0xCC,0x7C,0x0C,0x1E},
    {0x00,0x00,0xDC,0x76,0x60,0x60,0xF0,0x00}, {0x00,0x00,0x7C,0xC0,0x7C,0x06,0xFC,0x00},
    {0x30,0x30,0xFC,0x30,0x30,0x36,0x1C,0x00}, {0x00,0x00,0xCC,0xCC,0xCC,0xCC,0x76,0x00},
    {0x00,0x00,0xC6,0xC6,0xC6,0x6C,0x38,0x00}, {0x00,0x00,0xC6,0xD6,0xD6,0xFE,0x6C,0x00},
    {0x00,0x00,0xC6,0x6C,0x38,0x6C,0xC6,0x00}, {0x00,0x00,0xC6,0xC6,0xC6,0x7E,0x06,0x7C},
    {0x00,0x00,0xFE,0x0C,0x38,0x60,0xFE,0x00}, {0x0E,0x18,0x18,0x70,0x18,0x18,0x0E,0x00},
    {0x18,0x18,0x18,0x00,0x18,0x18,0x18,0x00}, {0x70,0x18,0x18,0x0E,0x18,0x18,0x70,0x00},
    {0x76,0xDC,0x00,0x00,0x00,0x00,0x00,0x00},
};

CBootMenuKernel *CBootMenuKernel::s_pThis = 0;

// Pi 5 physical power button hook (called by src/pi45/board.cpp)
extern "C" void bma_request_power(int power_off) {
  (void)power_off;
  if (CBootMenuKernel::Get()) {
    CBootMenuKernel::Get()->RequestPowerOff();
  }
}

// Required by src/logging.h if referenced, no-op here
void FlushStartupLog(void) {}

static void WriteAlignedToFB(void *dst, const void *src, unsigned bytes) {
  if (((uintptr)dst & 7) == 0 && ((uintptr)src & 7) == 0 && (bytes & 15) == 0) {
    const uint64_t *s = (const uint64_t *)src;
    uint64_t *d = (uint64_t *)dst;
    for (unsigned i = 0; i < bytes / 8; i += 2) {
      uint64_t a = s[i];
      uint64_t b = s[i + 1];
      asm volatile("stp %x0, %x1, [%2]" : : "r"(a), "r"(b), "r"(d + i) : "memory");
    }
    return;
  }
  memcpy(dst, src, bytes);
}

static uint16_t ToRgb565(uint32_t argb) {
  unsigned r = (argb >> 16) & 0xFF;
  unsigned g = (argb >> 8) & 0xFF;
  unsigned b = argb & 0xFF;
  return (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
}

CBootMenuKernel::CBootMenuKernel(void)
    :
#if RASPPI >= 5
      mSerial(0, FALSE, 0),
#endif
      mTimer(&mInterrupt), mLogger(mKernelOptions.GetLogLevel(), &mTimer),
      mGPIOManager(&mInterrupt), mEMMC(&mInterrupt, &mTimer, &mActLED),
      mUSBHCI(&mInterrupt, &mTimer, TRUE), m_pFB(0), m_nFBWidth(0),
      m_nFBHeight(0), m_nFBPitch(0), m_nFBDepth(32), m_pCanvas(0), m_pLineBuf(0),
      m_bC64RomsReady(false), m_nSelected(0), m_bPowerOffRequested(false), m_KeyHead(0),
      m_KeyTail(0), m_PrevPadBits(0), m_bGPIO(false), m_PrevGpioBits(0) {
  s_pThis = this;
  bm_bootmenu_defaults(&m_Settings);
  for (int i = 0; i < BM_TARGET_COUNT; i++) {
    m_bTargetReady[i] = false;
  }
  for (int i = 0; i < BM_C64_ROM_COUNT; i++) {
    m_bC64RomPresent[i] = false;
  }
  for (unsigned i = 0; i < BM_MENU_MAX_KBDS; i++) {
    m_pKeyboard[i] = 0;
    m_KeyboardIdx[i] = i;
    memset(m_PrevKeys[i], 0, sizeof m_PrevKeys[i]);
  }
  for (unsigned i = 0; i < BM_MENU_MAX_PADS; i++) {
    m_pGamePad[i] = 0;
    m_PadState[i] = -1;
    m_PadAxisX[i] = 0;
    m_PadAxisY[i] = 1;
  }
  memset(m_pJoyPins, 0, sizeof m_pJoyPins);
}

CBootMenuKernel::~CBootMenuKernel(void) {
  delete m_pFB;
  delete[] m_pCanvas;
  delete[] m_pLineBuf;
}

bool CBootMenuKernel::InitDisplay(void) {
  const unsigned depths[2] = {32, 16};
  for (unsigned i = 0; i < 2; i++) {
    m_pFB = new CBcmFrameBuffer(0, 0, depths[i], 0, 0, 0, FALSE);
    if (m_pFB->Initialize()) {
      unsigned w = m_pFB->GetWidth();
      unsigned h = m_pFB->GetHeight();
      unsigned pitch = m_pFB->GetPitch();
      unsigned bpp = w != 0 ? (pitch / w) * 8 : 0;
      if ((bpp == 32 || bpp == 16) && w >= 640 && h >= 360) {
        m_nFBWidth = w;
        m_nFBHeight = h;
        m_nFBPitch = pitch;
        m_nFBDepth = bpp;
        break;
      }
    }
    delete m_pFB;
    m_pFB = 0;
  }
  if (!m_pFB) {
    return false;
  }

  m_pCanvas = new uint32_t[CANVAS_W * CANVAS_H];
  m_pLineBuf = new uint32_t[m_nFBWidth + 4];

  // Clear entire framebuffer to background color once.
  uint8_t *fb = (uint8_t *)(uintptr)m_pFB->GetBuffer();
  if (m_nFBDepth == 32) {
    for (unsigned x = 0; x < m_nFBWidth; x++)
      m_pLineBuf[x] = kColBg;
    for (unsigned y = 0; y < m_nFBHeight; y++)
      WriteAlignedToFB(fb + y * m_nFBPitch, m_pLineBuf, m_nFBWidth * 4);
  } else {
    uint16_t *l16 = (uint16_t *)m_pLineBuf;
    uint16_t bg16 = ToRgb565(kColBg);
    for (unsigned x = 0; x < m_nFBWidth; x++)
      l16[x] = bg16;
    for (unsigned y = 0; y < m_nFBHeight; y++)
      WriteAlignedToFB(fb + y * m_nFBPitch, m_pLineBuf, m_nFBWidth * 2);
  }
  return true;
}

bool CBootMenuKernel::Initialize(void) {
  if (!mSerial.Initialize(115200)) return false;
  if (!mInterrupt.Initialize()) return false;
  if (!mLogger.Initialize(&mSerial)) return false;
  mLogger.Write(FromMenu, LogNotice, "BM-Atari Boot Menu " BM7800_VERSION " (" BM7800_GIT ")");

  if (!mTimer.Initialize()) return false;
  if (!mGPIOManager.Initialize()) return false;
  if (!mEMMC.Initialize()) return false;
  if (f_mount(&mFileSystem, "SD:", 1) != FR_OK) {
    mLogger.Write(FromMenu, LogError, "Cannot mount SD card");
    return false;
  }
  if (!mUSBHCI.Initialize()) return false;
  if (!InitDisplay()) {
    mLogger.Write(FromMenu, LogError, "Cannot initialize framebuffer");
    return false;
  }

  if (mOptions.GetBool("gpio_joysticks", false)) {
    SetupGPIO();
  }

  LoadSettings();

  // Probe which kernels are installed on the SD card.
  char path[64];
  for (int i = 0; i < BM_TARGET_COUNT; i++) {
    snprintf(path, sizeof path, "SD:/%s",
             bm_bootmenu_kernel_file((enum bm_boot_target)i, RASPPI));
    m_bTargetReady[i] = FileExists(path);
  }

  // Ensure BMC64 runtime directories exist and auto-normalize VICE C64 ROM names.
  PrepareC64Roms();

  m_nSelected = m_Settings.last_target;
  if (m_nSelected < 0 || m_nSelected >= BM_TARGET_COUNT) {
    m_nSelected = BM_TARGET_BM7800;
  }
  return true;
}

bool CBootMenuKernel::FileExists(const char *path) {
  FILINFO fno;
  return f_stat(path, &fno) == FR_OK && fno.fsize > 0;
}

bool CBootMenuKernel::FileExistsWithSize(const char *path, unsigned expected_size) {
  FILINFO fno;
  if (f_stat(path, &fno) != FR_OK) {
    return false;
  }
  if (fno.fattrib & AM_DIR) {
    return false;
  }
  return expected_size == 0 ? (fno.fsize > 0) : (fno.fsize == expected_size);
}

bool CBootMenuKernel::FilesEqual(const char *path_a, const char *path_b) {
  FIL fa, fb;
  if (f_open(&fa, path_a, FA_READ) != FR_OK) {
    return false;
  }
  if (f_open(&fb, path_b, FA_READ) != FR_OK) {
    f_close(&fa);
    return false;
  }
  bool same = (f_size(&fa) == f_size(&fb));
  uint8_t ba[1024], bb[1024];
  while (same) {
    UINT ra = 0, rb = 0;
    if (f_read(&fa, ba, sizeof ba, &ra) != FR_OK ||
        f_read(&fb, bb, sizeof bb, &rb) != FR_OK ||
        ra != rb) {
      same = false;
      break;
    }
    if (ra == 0) {
      break;
    }
    if (memcmp(ba, bb, ra) != 0) {
      same = false;
      break;
    }
  }
  f_close(&fb);
  f_close(&fa);
  return same;
}

bool CBootMenuKernel::CopyFile(const char *src_path, const char *dst_path) {
  FIL fin, fout;
  if (f_open(&fin, src_path, FA_READ) != FR_OK) {
    return false;
  }
  if (f_open(&fout, dst_path, FA_WRITE | FA_CREATE_ALWAYS) != FR_OK) {
    f_close(&fin);
    return false;
  }
  uint8_t buf[2048];
  bool ok = true;
  for (;;) {
    UINT br = 0;
    if (f_read(&fin, buf, sizeof buf, &br) != FR_OK) {
      ok = false;
      break;
    }
    if (br == 0) {
      break;
    }
    UINT bw = 0;
    if (f_write(&fout, buf, br, &bw) != FR_OK || bw != br) {
      ok = false;
      break;
    }
  }
  if (ok && f_sync(&fout) != FR_OK) {
    ok = false;
  }
  f_close(&fout);
  f_close(&fin);
  return ok;
}

void CBootMenuKernel::ScanC64RomDir(const char *dir_path, bool drives_only, bool sync_if_changed) {
  DIR dir;
  if (f_opendir(&dir, dir_path) != FR_OK) {
    return;
  }
  bool synced_slot[BM_C64_ROM_COUNT] = {false, false, false, false};
  FILINFO fno;
  while (f_readdir(&dir, &fno) == FR_OK && fno.fname[0] != '\0') {
    if (fno.fattrib & AM_DIR) {
      continue;
    }
    enum bm_c64_rom_slot slot = bm_c64_match_rom_slot(fno.fname, (unsigned)fno.fsize);
    if (slot == BM_C64_ROM_NONE) {
      continue;
    }
    if (drives_only && slot != BM_C64_ROM_D1541II) {
      continue;
    }
    if (sync_if_changed) {
      if (synced_slot[slot]) {
        continue;
      }
    } else if (m_bC64RomPresent[slot]) {
      continue;
    }
    char src[192], dst[96];
    snprintf(src, sizeof src, "%s/%s", dir_path, fno.fname);
    snprintf(dst, sizeof dst, "SD:/C64/%s", bm_c64_rom_canonical_name(slot));
    if (m_bC64RomPresent[slot] && FilesEqual(src, dst)) {
      synced_slot[slot] = true;
      continue;
    }
    if (CopyFile(src, dst)) {
      m_bC64RomPresent[slot] = true;
      synced_slot[slot] = true;
      mLogger.Write(FromMenu, LogNotice, "BMC64: synced %s -> %s", src, dst);
    }
  }
  f_closedir(&dir);
}

void CBootMenuKernel::PrepareC64Roms(void) {
  // Ensure BMC64 structured folders and runtime scratch directory exist.
  f_mkdir("SD:/tmp");
  f_mkdir("SD:/C64");
  f_mkdir("SD:/C64/bios");

  for (int i = 0; i < BM_C64_ROM_COUNT; i++) {
    enum bm_c64_rom_slot slot = (enum bm_c64_rom_slot)i;
    char dst[96];
    snprintf(dst, sizeof dst, "SD:/C64/%s", bm_c64_rom_canonical_name(slot));
    m_bC64RomPresent[i] = FileExistsWithSize(dst, bm_c64_rom_expected_size(slot));
  }

  // Primary structured BIOS folder: SD:/C64/bios/ -> synced into SD:/C64/ for BMC64.
  ScanC64RomDir("SD:/C64/bios", false, true);

  // Backwards-compatible fallback: VICE-named ROMs directly in SD:/C64/ or SD:/DRIVES/.
  if (!m_bC64RomPresent[BM_C64_ROM_KERNAL] ||
      !m_bC64RomPresent[BM_C64_ROM_BASIC] ||
      !m_bC64RomPresent[BM_C64_ROM_CHARGEN] ||
      !m_bC64RomPresent[BM_C64_ROM_D1541II]) {
    ScanC64RomDir("SD:/C64", false, false);
  }
  if (!m_bC64RomPresent[BM_C64_ROM_D1541II]) {
    ScanC64RomDir("SD:/DRIVES", true, false);
  }

  m_bC64RomsReady = m_bC64RomPresent[BM_C64_ROM_KERNAL] &&
                    m_bC64RomPresent[BM_C64_ROM_BASIC] &&
                    m_bC64RomPresent[BM_C64_ROM_CHARGEN];
}

void CBootMenuKernel::LoadSettings(void) {
  FIL f;
  if (f_open(&f, "SD:/bootmenu.cfg", FA_READ) != FR_OK) {
    return;
  }
  char buf[256];
  UINT br = 0;
  if (f_read(&f, buf, sizeof(buf) - 1, &br) == FR_OK) {
    buf[br] = '\0';
    bm_bootmenu_parse_cfg(buf, &m_Settings);
  }
  f_close(&f);
}

bool CBootMenuKernel::SaveSettings(void) {
  char buf[256];
  int len = bm_bootmenu_format_cfg(&m_Settings, buf, sizeof buf);
  if (len <= 0) return false;
  FIL f;
  if (f_open(&f, "SD:/bootmenu.cfg", FA_WRITE | FA_CREATE_ALWAYS) != FR_OK) {
    return false;
  }
  UINT bw = 0;
  FRESULT r1 = f_write(&f, buf, (UINT)len, &bw);
  FRESULT r2 = f_sync(&f);
  FRESULT r3 = f_close(&f);
  return r1 == FR_OK && r2 == FR_OK && r3 == FR_OK && bw == (UINT)len;
}

bool CBootMenuKernel::LaunchTarget(enum bm_boot_target target, char *err_buf, size_t err_size) {
  const char *kernel = bm_bootmenu_kernel_file(target, RASPPI);
  char path[64];
  snprintf(path, sizeof path, "SD:/%s", kernel);
  if (!FileExists(path)) {
    snprintf(err_buf, err_size, "Missing %s on SD card!", kernel);
    return false;
  }

  if (target == BM_TARGET_BMC64) {
    PrepareC64Roms();
    if (!m_bC64RomsReady) {
      char missing[64] = "";
      if (!m_bC64RomPresent[BM_C64_ROM_KERNAL])  strcat(missing, " kernal");
      if (!m_bC64RomPresent[BM_C64_ROM_BASIC])   strcat(missing, " basic");
      if (!m_bC64RomPresent[BM_C64_ROM_CHARGEN]) strcat(missing, " chargen");
      snprintf(err_buf, err_size, "BMC64 needs SD:/C64/bios/ ROMs:%s", missing);
      return false;
    }
  }

  m_Settings.last_target = (int)target;
  SaveSettings();

  char tryboot_text[1024];
  int len = bm_bootmenu_format_tryboot(target, tryboot_text, sizeof tryboot_text);
  if (len <= 0) {
    snprintf(err_buf, err_size, "Failed to format tryboot.txt");
    return false;
  }

  FIL f;
  if (f_open(&f, "SD:/tryboot.txt", FA_WRITE | FA_CREATE_ALWAYS) != FR_OK) {
    snprintf(err_buf, err_size, "Cannot write SD:/tryboot.txt");
    return false;
  }
  UINT bw = 0;
  bool write_ok = (f_write(&f, tryboot_text, (UINT)len, &bw) == FR_OK &&
                   bw == (UINT)len && f_sync(&f) == FR_OK);
  f_close(&f);
  if (!write_ok) {
    snprintf(err_buf, err_size, "Write failed for SD:/tryboot.txt");
    return false;
  }

  // Show launch splash before resetting.
  const char *msg = "Booting emulator...";
  switch (target) {
  case BM_TARGET_BM7800:   msg = "Booting Atari 7800 ProSystem (BM7800)..."; break;
  case BM_TARGET_BMA800XL: msg = "Booting Atari 800XL / XE / 5200 (BMA800XL)..."; break;
  case BM_TARGET_BMC64:    msg = "Booting Commodore 64 (BMC64)..."; break;
  case BM_TARGET_BMCOLECO: msg = "Booting ColecoVision (BMColeco)..."; break;
  case BM_TARGET_BM2600:   msg = "Booting Atari 2600 VCS (BM2600 / Stella)..."; break;
  case BM_TARGET_BMFBNEO:  msg = "Booting FinalBurn Neo Arcade (BMFBNeo)..."; break;
  default: break;
  }
  Render(-1.0, msg, false);
  PresentCanvas();
  CTimer::SimpleMsDelay(120);

  // Arm one-shot hardware tryboot flag via Raspberry Pi firmware mailbox.
  CBcmPropertyTags tags;
  TPropertyTagSimple tb;
  tb.nValue = RebootFlagTryboot;
  if (!tags.GetTag(TagSetRebootFlags, &tb, sizeof tb, sizeof(u32))) {
    snprintf(err_buf, err_size, "Tryboot mailbox failed (update Pi EEPROM)");
    return false;
  }

  // Notify firmware and trigger clean watchdog reboot into tryboot.txt.
  TPropertyTagSimple notify;
  tags.GetTag(TagNotifyReboot, &notify, sizeof notify, 0);
  CBcmWatchdog watchdog;
  watchdog.Restart(0);
  return true;
}

void CBootMenuKernel::PowerOff(void) {
  Render(-1.0, "Shutting down Raspberry Pi...", false);
  PresentCanvas();
  CTimer::SimpleMsDelay(100);
  {
    CBcmPropertyTags tags;
    TPropertyTagSimple tag;
    tags.GetTag(TagNotifyReboot, &tag, sizeof tag, 0);
  }
  CBcmWatchdog watchdog;
  watchdog.Restart(CBcmWatchdog::PartitionHalt);
}

//
// Drawing
//

void CBootMenuKernel::FillRect(int x, int y, int w, int h, uint32_t col) {
  if (x < 0) { w += x; x = 0; }
  if (y < 0) { h += y; y = 0; }
  if (x + w > CANVAS_W) w = CANVAS_W - x;
  if (y + h > CANVAS_H) h = CANVAS_H - y;
  if (w <= 0 || h <= 0) return;
  for (int iy = 0; iy < h; iy++) {
    uint32_t *row = m_pCanvas + (y + iy) * CANVAS_W + x;
    for (int ix = 0; ix < w; ix++)
      row[ix] = col;
  }
}

void CBootMenuKernel::DrawBorder(int x, int y, int w, int h, int t, uint32_t col) {
  FillRect(x, y, w, t, col);
  FillRect(x, y + h - t, w, t, col);
  FillRect(x, y, t, h, col);
  FillRect(x + w - t, y, t, h, col);
}

void CBootMenuKernel::DrawChar(int x, int y, char c, uint32_t fg, int scale) {
  if ((unsigned char)c < 32 || (unsigned char)c > 126) c = '?';
  const uint8_t *g = kFont8x8[(unsigned char)c - 32];
  for (int row = 0; row < 8; row++) {
    uint8_t bits = g[row];
    for (int col = 0; col < 8; col++) {
      if (bits & (0x80u >> col)) {
        FillRect(x + col * scale, y + row * scale, scale, scale, fg);
      }
    }
  }
}

void CBootMenuKernel::DrawText(int x, int y, const char *s, uint32_t fg, int scale) {
  int cx = x;
  while (*s) {
    DrawChar(cx, y, *s++, fg, scale);
    cx += 8 * scale;
  }
}

void CBootMenuKernel::DrawTextCentered(int y, const char *s, uint32_t fg, int scale) {
  int w = (int)strlen(s) * 8 * scale;
  DrawText((CANVAS_W - w) / 2, y, s, fg, scale);
}

void CBootMenuKernel::PresentCanvas(void) {
  unsigned scale = 1;
  while ((scale + 1) * CANVAS_W <= m_nFBWidth && (scale + 1) * CANVAS_H <= m_nFBHeight) {
    scale++;
  }
  unsigned dst_w = CANVAS_W * scale;
  unsigned dst_h = CANVAS_H * scale;
  unsigned off_x = ((m_nFBWidth - dst_w) / 2) & ~3u;
  unsigned off_y = (m_nFBHeight - dst_h) / 2;
  uint8_t *fb = (uint8_t *)(uintptr)m_pFB->GetBuffer();

  for (unsigned sy = 0; sy < CANVAS_H; sy++) {
    const uint32_t *src = m_pCanvas + sy * CANVAS_W;
    if (m_nFBDepth == 32) {
      uint32_t *out = m_pLineBuf;
      for (unsigned sx = 0; sx < CANVAS_W; sx++) {
        uint32_t px = src[sx];
        for (unsigned k = 0; k < scale; k++)
          *out++ = px;
      }
      for (unsigned r = 0; r < scale; r++) {
        WriteAlignedToFB(fb + (off_y + sy * scale + r) * m_nFBPitch + off_x * 4,
                         m_pLineBuf, dst_w * 4);
      }
    } else {
      uint16_t *out = (uint16_t *)m_pLineBuf;
      for (unsigned sx = 0; sx < CANVAS_W; sx++) {
        uint16_t px = ToRgb565(src[sx]);
        for (unsigned k = 0; k < scale; k++)
          *out++ = px;
      }
      for (unsigned r = 0; r < scale; r++) {
        WriteAlignedToFB(fb + (off_y + sy * scale + r) * m_nFBPitch + off_x * 2,
                         m_pLineBuf, dst_w * 2);
      }
    }
  }
}

void CBootMenuKernel::Render(double countdown_left, const char *status_msg, bool status_error) {
  FillRect(0, 0, CANVAS_W, CANVAS_H, kColBg);

  // Main panel
  FillRect(18, 8, CANVAS_W - 36, CANVAS_H - 16, kColPanel);
  DrawBorder(18, 8, CANVAS_W - 36, CANVAS_H - 16, 2, kColBorder);

  // Retro rainbow stripe bar
  static const uint32_t stripes[5] = {
      kColStripe1, kColStripe2, kColStripe3, kColStripe4, kColStripe5};
  for (int i = 0; i < 5; i++) {
    FillRect(20 + i * 120, 10, 120, 4, stripes[i]);
  }

  DrawTextCentered(18, "RETRO BARE-METAL BOOT MENU", kColGold, 2);

  char sub[96];
  snprintf(sub, sizeof sub, "%s  |  v%s (%s)",
           CMachineInfo::Get()->GetMachineName(), BM7800_VERSION, BM7800_GIT);
  DrawTextCentered(37, sub, kColMuted, 1);

  static const char *const kTitles[BM_TARGET_COUNT] = {
      "1. ATARI 7800 ProSystem  (BM7800)",
      "2. ATARI 800XL / XE/5200 (BMA800XL)",
      "3. COMMODORE 64          (BMC64)",
      "4. COLECOVISION          (BMColeco)",
      "5. ATARI 2600 VCS        (BM2600)",
      "6. FINALBURN NEO ARCADE  (BMFBNeo)",
  };
  static const char *const kDetails[BM_TARGET_COUNT] = {
      "ProSystem + BupChip | SD:/atari7800/{roms,bios}",
      "atari800 + AltirraOS | SD:/atari800/{ROM,disks,...}",
      "VICE Bare-Metal | SD:/C64/{bios,disks,carts,tapes,prg}",
      "Gearcoleco Z80/TMS9918A | SD:/coleco/{roms,bios}",
      "Stella 2600 VCS | SD:/atari2600/{roms,states}",
      "FBNeo Arcade (CPS/NeoGeo/80s-90s) | SD:/fbneo/{roms,bios}",
  };

  for (int i = 0; i < BM_TARGET_COUNT; i++) {
    bool sel = (m_nSelected == i);
    int cy = 49 + i * 35;
    const char *detail = kDetails[i];
    const char *badge = m_bTargetReady[i] ? "[READY]" : "[MISSING]";
    uint32_t badge_col = m_bTargetReady[i] ? kColReady : kColError;
    if (i == BM_TARGET_BMC64 && m_bTargetReady[i] && !m_bC64RomsReady) {
      detail = "Add kernal, basic, chargen (+ d1541II) to SD:/C64/bios/";
      badge = "[NO ROMS]";
      badge_col = kColError;
    }
    FillRect(38, cy, 564, 32, sel ? kColCardSel : kColCard);
    DrawBorder(38, cy, 564, 32, 2, sel ? kColBorderSel : kColBorder);
    DrawText(52, cy + 5, kTitles[i], sel ? kColGold : kColText, 1);
    DrawText(52, cy + 18, detail, kColMuted, 1);
    DrawText(522, cy + 5, badge, badge_col, 1);
  }

  // Row 5: Auto-Boot timer setting
  {
    bool sel = (m_nSelected == BM_TARGET_COUNT);
    char tbuf[64];
    if (m_Settings.timeout_seconds > 0)
      snprintf(tbuf, sizeof tbuf, "Auto-Boot Last System:  < %d sec >", m_Settings.timeout_seconds);
    else
      snprintf(tbuf, sizeof tbuf, "Auto-Boot Last System:  < Off >");
    FillRect(38, 264, 564, 22, sel ? kColCardSel : kColCard);
    DrawBorder(38, 264, 564, 22, 2, sel ? kColBorderSel : kColBorder);
    DrawText(52, 271, tbuf, sel ? kColGold : kColText, 1);
  }

  // Row 6: Shut Down Pi
  {
    bool sel = (m_nSelected == BM_TARGET_COUNT + 1);
    FillRect(38, 290, 564, 22, sel ? kColCardSel : kColCard);
    DrawBorder(38, 290, 564, 22, 2, sel ? kColBorderSel : kColBorder);
    DrawText(52, 297, "Shut Down Raspberry Pi", sel ? kColGold : kColText, 1);
  }

  // Status or auto-boot countdown bar
  if (status_msg && *status_msg) {
    DrawTextCentered(320, status_msg, status_error ? kColError : kColReady, 1);
  } else if (countdown_left > 0.0) {
    char cbuf[80];
    int secs = (int)(countdown_left + 0.99);
    const char *tname = bm_bootmenu_target_name((enum bm_boot_target)m_Settings.last_target);
    snprintf(cbuf, sizeof cbuf, "Auto-booting %s in %d s... (press any key to cancel)", tname, secs);
    DrawTextCentered(320, cbuf, kColGold, 1);
  } else {
    DrawTextCentered(320, "Tip: Selecting 'Reboot' in any emulator returns here.", kColMuted, 1);
  }

  DrawTextCentered(334, "Up/Down: Select   Enter/A/Fire: Boot   1-6: Quick Launch", kColMuted, 1);
}

//
// Input (USB Keyboard + USB Gamepad + GPIO Port 1)
//

void CBootMenuKernel::UpdateUSB(void) {
  if (mUSBHCI.UpdatePlugAndPlay()) {
    SetupKeyboards();
    SetupGamePads();
  }
}

void CBootMenuKernel::SetupKeyboards(void) {
  for (unsigned i = 0; i < BM_MENU_MAX_KBDS; i++) {
    if (m_pKeyboard[i]) continue;
    char name[16];
    snprintf(name, sizeof name, "ukbd%u", i + 1);
    m_pKeyboard[i] = (CUSBKeyboardDevice *)mDeviceNameService.GetDevice(name, FALSE);
    if (m_pKeyboard[i]) {
      m_pKeyboard[i]->RegisterRemovedHandler(KeyboardRemovedHandler, &m_KeyboardIdx[i]);
      m_pKeyboard[i]->RegisterKeyStatusHandlerRaw(KeyStatusHandlerRaw, FALSE, &m_KeyboardIdx[i]);
    }
  }
}

void CBootMenuKernel::KeyboardRemovedHandler(CDevice *pDevice, void *pContext) {
  (void)pDevice;
  CBootMenuKernel *k = s_pThis;
  unsigned i = *(unsigned *)pContext;
  if (k && i < BM_MENU_MAX_KBDS) {
    k->m_pKeyboard[i] = 0;
    memset(k->m_PrevKeys[i], 0, 6);
  }
}

void CBootMenuKernel::PushKey(int usage) {
  unsigned next = (m_KeyHead + 1) % KEY_Q_SIZE;
  if (next == m_KeyTail) return;
  m_KeyQueue[m_KeyHead] = (unsigned char)usage;
  DataMemBarrier();
  m_KeyHead = next;
}

void CBootMenuKernel::KeyStatusHandlerRaw(unsigned char ucModifiers,
                                          const unsigned char RawKeys[6], void *pArg) {
  (void)ucModifiers;
  CBootMenuKernel *k = s_pThis;
  unsigned idx = *(unsigned *)pArg;
  if (!k || idx >= BM_MENU_MAX_KBDS) return;
  for (unsigned j = 0; j < 6; j++) {
    if (RawKeys[j] == 0x01) return;
  }
  for (unsigned j = 0; j < 6; j++) {
    unsigned char key = RawKeys[j];
    if (key <= 3) continue;
    bool was_down = false;
    for (unsigned p = 0; p < 6; p++) {
      if (k->m_PrevKeys[idx][p] == key) {
        was_down = true;
        break;
      }
    }
    if (!was_down) k->PushKey(key);
  }
  memcpy(k->m_PrevKeys[idx], RawKeys, 6);
}

void CBootMenuKernel::SetupGamePads(void) {
  for (unsigned i = 0; i < BM_MENU_MAX_PADS; i++) {
    if (m_pGamePad[i]) continue;
    char name[16];
    snprintf(name, sizeof name, "upad%u", i + 1);
    m_pGamePad[i] = (CUSBGamePadDevice *)mDeviceNameService.GetDevice(name, FALSE);
    if (m_pGamePad[i]) {
      CString *vendor = m_pGamePad[i]->GetDevice()->GetName(DeviceNameVendor);
      bool known = (m_pGamePad[i]->GetProperties() & GamePadPropertyIsKnown) != 0;
      const char *usb_id = vendor ? (const char *)*vendor : "";
      const bma_gamepad_profile *prof = BMA_GamepadProfile(usb_id, known);
      m_PadAxisX[i] = prof->axis_x;
      m_PadAxisY[i] = prof->axis_y;
      m_PadState[i] = 0;
      m_pGamePad[i]->RegisterRemovedHandler(GamePadRemovedHandler);
      m_pGamePad[i]->RegisterStatusHandler(GamePadStatusHandler);
      delete vendor;
    }
  }
}

void CBootMenuKernel::GamePadRemovedHandler(CDevice *pDevice, void *pContext) {
  (void)pContext;
  CBootMenuKernel *k = s_pThis;
  if (!k) return;
  for (unsigned i = 0; i < BM_MENU_MAX_PADS; i++) {
    if (k->m_pGamePad[i] == pDevice) {
      k->m_pGamePad[i] = 0;
      k->m_PadState[i] = -1;
    }
  }
}

static int PadAxisDir(const TGamePadState *s, int axis) {
  if (axis >= s->naxes) return 0;
  int mn = s->axes[axis].minimum, mx = s->axes[axis].maximum;
  if (mx <= mn) return 0;
  int c = (mn + mx) / 2, t = (mx - mn) / 4, v = s->axes[axis].value;
  if (v < c - t) return -1;
  if (v > c + t) return 1;
  return 0;
}

void CBootMenuKernel::GamePadStatusHandler(unsigned nDeviceIndex,
                                           const TGamePadState *pState) {
  CBootMenuKernel *k = s_pThis;
  if (!k || nDeviceIndex >= BM_MENU_MAX_PADS || !k->m_pGamePad[nDeviceIndex]) return;
  bool known = (k->m_pGamePad[nDeviceIndex]->GetProperties() & GamePadPropertyIsKnown) != 0;
  unsigned b = pState->buttons;
  int state = 0;
  if (known) {
    if (b & (GamePadButtonA | GamePadButtonB | GamePadButtonStart | GamePadButtonPlus))
      state |= HOST_PAD_A;
    if (b & GamePadButtonUp) state |= HOST_PAD_UP;
    if (b & GamePadButtonDown) state |= HOST_PAD_DOWN;
    if (b & GamePadButtonLeft) state |= HOST_PAD_LEFT;
    if (b & GamePadButtonRight) state |= HOST_PAD_RIGHT;
  } else {
    if (b & ((1u << 0) | (1u << 1) | (1u << 9))) state |= HOST_PAD_A;
  }
  if (pState->nhats > 0) {
    switch (pState->hats[0]) {
    case 0: state |= HOST_PAD_UP; break;
    case 1: state |= HOST_PAD_UP | HOST_PAD_RIGHT; break;
    case 2: state |= HOST_PAD_RIGHT; break;
    case 3: state |= HOST_PAD_DOWN | HOST_PAD_RIGHT; break;
    case 4: state |= HOST_PAD_DOWN; break;
    case 5: state |= HOST_PAD_DOWN | HOST_PAD_LEFT; break;
    case 6: state |= HOST_PAD_LEFT; break;
    case 7: state |= HOST_PAD_UP | HOST_PAD_LEFT; break;
    default: break;
    }
  }
  int ax = PadAxisDir(pState, known ? (int)GamePadAxisLeftX : k->m_PadAxisX[nDeviceIndex]);
  int ay = PadAxisDir(pState, known ? (int)GamePadAxisLeftY : k->m_PadAxisY[nDeviceIndex]);
  if (ax < 0) state |= HOST_PAD_LEFT;
  if (ax > 0) state |= HOST_PAD_RIGHT;
  if (ay < 0) state |= HOST_PAD_UP;
  if (ay > 0) state |= HOST_PAD_DOWN;
  k->m_PadState[nDeviceIndex] = state;
}

void CBootMenuKernel::SetupGPIO(void) {
  for (unsigned i = 0; i < 6; i++) {
    m_pJoyPins[i] = new CGPIOPin(kPort1Gpio[i], GPIOModeInputPullUp, &mGPIOManager);
  }
  m_bGPIO = true;
}

CBootMenuKernel::TNavAction CBootMenuKernel::PollInput(void) {
  if (m_bPowerOffRequested) {
    m_bPowerOffRequested = false;
    return NavPowerOff;
  }

  // 1. Keyboard events
  if (m_KeyTail != m_KeyHead) {
    DataMemBarrier();
    unsigned char key = m_KeyQueue[m_KeyTail];
    m_KeyTail = (m_KeyTail + 1) % KEY_Q_SIZE;
    switch (key) {
    case K_UP:         return NavUp;
    case K_DOWN:       return NavDown;
    case K_LEFT:       return NavLeft;
    case K_RIGHT:      return NavRight;
    case K_RETURN:
    case K_KP_ENTER:
    case K_SPACE:      return NavOk;
    case K_1:
    case K_KP_1:       return NavBoot7800;
    case K_1 + 1:
    case K_KP_2:       return NavBoot800XL;
    case K_1 + 2:
    case K_KP_3:       return NavBootC64;
    case K_1 + 3:
    case K_KP_4:       return NavBootColeco;
    case K_1 + 4:
    case K_KP_5:       return NavBoot2600;
    case K_1 + 5:
    case K_KP_6:       return NavBootFBNeo;
    case K_POWER:      return NavPowerOff;
    default:           return NavNone;
    }
  }

  // 2. Merged USB gamepad edge detection
  int merged = 0;
  for (unsigned i = 0; i < BM_MENU_MAX_PADS; i++) {
    int st = m_PadState[i];
    if (st >= 0) merged |= st;
  }
  int pressed = merged & ~m_PrevPadBits;
  m_PrevPadBits = merged;
  if (pressed & HOST_PAD_UP)    return NavUp;
  if (pressed & HOST_PAD_DOWN)  return NavDown;
  if (pressed & HOST_PAD_LEFT)  return NavLeft;
  if (pressed & HOST_PAD_RIGHT) return NavRight;
  if (pressed & HOST_PAD_A)     return NavOk;

  // 3. GPIO Port 1 joystick edge detection
  if (m_bGPIO) {
    int g = 0;
    for (unsigned i = 0; i < 6; i++) {
      if (m_pJoyPins[i]->Read() == LOW) g |= (1 << i);
    }
    int gp = g & ~m_PrevGpioBits;
    m_PrevGpioBits = g;
    if (gp & (1 << 0)) return NavUp;
    if (gp & (1 << 1)) return NavDown;
    if (gp & (1 << 2)) return NavLeft;
    if (gp & (1 << 3)) return NavRight;
    if (gp & ((1 << 4) | (1 << 5))) return NavOk;
  }

  return NavNone;
}

//
// Main loop
//

TBootMenuShutdown CBootMenuKernel::Run(void) {
  SetupKeyboards();
  SetupGamePads();

  static const int kTimeouts[4] = {0, 3, 5, 10};
  double start_time = (double)CTimer::GetClockTicks64() / CLOCKHZ;
  bool auto_active = (m_Settings.timeout_seconds > 0 &&
                      m_bTargetReady[m_Settings.last_target] &&
                      (m_Settings.last_target != BM_TARGET_BMC64 || m_bC64RomsReady));
  int last_shown_sec = -1;
  char status_msg[96] = "";
  bool status_err = false;
  bool dirty = true;

  for (;;) {
    UpdateUSB();
#if RASPPI >= 5
    Pi45BoardPoll();
#endif

    double now = (double)CTimer::GetClockTicks64() / CLOCKHZ;
    double left = auto_active ? (start_time + m_Settings.timeout_seconds - now) : -1.0;

    if (auto_active && left <= 0.0) {
      auto_active = false;
      if (!LaunchTarget((enum bm_boot_target)m_Settings.last_target, status_msg, sizeof status_msg)) {
        status_err = true;
        dirty = true;
      }
    }

    TNavAction act = PollInput();
    if (act != NavNone) {
      auto_active = false;
      status_msg[0] = '\0';
      status_err = false;
      dirty = true;

      enum { kTotalRows = BM_TARGET_COUNT + 2 };
      switch (act) {
      case NavUp:
        m_nSelected = (m_nSelected + kTotalRows - 1) % kTotalRows;
        break;
      case NavDown:
        m_nSelected = (m_nSelected + 1) % kTotalRows;
        break;
      case NavLeft:
      case NavRight:
        if (m_nSelected == BM_TARGET_COUNT) {
          int dir = (act == NavRight) ? 1 : -1;
          int idx = 0;
          for (int i = 0; i < 4; i++) {
            if (kTimeouts[i] == m_Settings.timeout_seconds) {
              idx = i;
              break;
            }
          }
          m_Settings.timeout_seconds = kTimeouts[(idx + dir + 4) % 4];
          SaveSettings();
        }
        break;
      case NavOk:
        if (m_nSelected >= 0 && m_nSelected < BM_TARGET_COUNT) {
          if (!LaunchTarget((enum bm_boot_target)m_nSelected, status_msg, sizeof status_msg))
            status_err = true;
        } else if (m_nSelected == BM_TARGET_COUNT) {
          int idx = 0;
          for (int i = 0; i < 4; i++) {
            if (kTimeouts[i] == m_Settings.timeout_seconds) {
              idx = i;
              break;
            }
          }
          m_Settings.timeout_seconds = kTimeouts[(idx + 1) % 4];
          SaveSettings();
        } else if (m_nSelected == BM_TARGET_COUNT + 1) {
          PowerOff();
        }
        break;
      case NavBoot7800:
        m_nSelected = BM_TARGET_BM7800;
        if (!LaunchTarget(BM_TARGET_BM7800, status_msg, sizeof status_msg))
          status_err = true;
        break;
      case NavBoot800XL:
        m_nSelected = BM_TARGET_BMA800XL;
        if (!LaunchTarget(BM_TARGET_BMA800XL, status_msg, sizeof status_msg))
          status_err = true;
        break;
      case NavBootC64:
        m_nSelected = BM_TARGET_BMC64;
        if (!LaunchTarget(BM_TARGET_BMC64, status_msg, sizeof status_msg))
          status_err = true;
        break;
      case NavBootColeco:
        m_nSelected = BM_TARGET_BMCOLECO;
        if (!LaunchTarget(BM_TARGET_BMCOLECO, status_msg, sizeof status_msg))
          status_err = true;
        break;
      case NavBoot2600:
        m_nSelected = BM_TARGET_BM2600;
        if (!LaunchTarget(BM_TARGET_BM2600, status_msg, sizeof status_msg))
          status_err = true;
        break;
      case NavBootFBNeo:
        m_nSelected = BM_TARGET_BMFBNEO;
        if (!LaunchTarget(BM_TARGET_BMFBNEO, status_msg, sizeof status_msg))
          status_err = true;
        break;
      case NavPowerOff:
        PowerOff();
        break;
      default:
        break;
      }
    }

    int cur_sec = auto_active ? (int)(left + 0.99) : -1;
    if (cur_sec != last_shown_sec) {
      last_shown_sec = cur_sec;
      dirty = true;
    }

    if (dirty) {
      Render(auto_active ? left : -1.0, status_msg, status_err);
      PresentCanvas();
      dirty = false;
    }

    CTimer::SimpleMsDelay(16);
  }

  return BootShutdownHalt;
}
