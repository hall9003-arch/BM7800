//
// kernel.cpp
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     https://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
//
// Based on BMA800XL (Copyright (C) 2026 aminch <https://github.com/aminch>)
// and BMC64. Adapted for BM7800 (Raspberry Pi 4 and 5 only, lean offline build).
//

#include "kernel.h"
#include "gamepad_profiles.h"
#include "logging.h"
#include "pi45/board.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

#include <circle/bcmpropertytags.h>
#include <circle/bcmwatchdog.h>
#include <circle/machineinfo.h>
#include <circle/startup.h>
#include <circle/synchronize.h>
#include <circle/usb/usbhid.h>
#include <circle_glue.h>

#ifndef EMU_NAME
#define EMU_NAME "BM7800"
#endif
#ifndef EMU_TAG
#define EMU_TAG "bm7800"
#endif
#ifndef EMU_CORE_LABEL
#define EMU_CORE_LABEL "ProSystem"
#endif
#ifndef EMU_CFG_FILE
#define EMU_CFG_FILE "SD:/bm7800.cfg"
#endif
#ifndef EMU_ENTRY_FN
#define EMU_ENTRY_FN bm7800_main
#endif

extern "C" {
// Emulator entry point on core 1 (bm7800_main or bmcoleco_main).
void EMU_ENTRY_FN(void);
}

static const char FromKernel[] = EMU_TAG;

static const char *const kUSBVolume[HOST_USB_STICKS] = {"USB:", "USB2:", "USB3:"};

#define USAGE_FIRST_MODIFIER 0xE0

// GPIO joystick wiring: BMC64/BMA800XL "GPIO Config 1" extended with a 6th pin
// per port for the Atari 7800 ProLine controller's second fire button.
// Pins are active low with internal pull-ups.
// Order: up, down, left, right, button 1 (fire), button 2 (fire2).
// Standard 1-button Atari 2600/800 joysticks remain compatible (pin 6 floats high).
static const unsigned kJoyGpio[2][6] = {
    {17, 18, 27, 22, 23, 24}, // Atari 7800 Port 1
    {5, 6, 12, 13, 19, 26},   // Atari 7800 Port 2
};

CKernel *CKernel::s_pThis = 0;

static volatile unsigned s_Core1Beat = 0;
static const char *volatile s_Core1Stage = "starting";

static inline void Core1Beat(const char *stage) {
  s_Core1Stage = stage;
  s_Core1Beat = s_Core1Beat + 1;
}

//
// CEmulatorCore
//

CEmulatorCore::CEmulatorCore(CMemorySystem *pMemorySystem)
    : CMultiCoreSupport(pMemorySystem), m_bLaunch(false) {}

void CEmulatorCore::Launch(void) {
  DataSyncBarrier();
  m_bLaunch = true;
  DataSyncBarrier();
}

void CEmulatorCore::Run(unsigned nCore) {
  if (nCore == 1) {
    while (!m_bLaunch) {
      DataMemBarrier();
    }
    EMU_ENTRY_FN();
  }
  // Cores 2 and 3 help draw smoothed and CRT frames when ARM fallback is used.
  if (nCore >= 2) {
    Pi4Video::WorkerLoop(nCore);
  }

  for (;;) {
    asm volatile("wfi");
  }
}

//
// CKernel
//

CKernel::CKernel(void)
    :
#if RASPPI >= 5
      // Circle's default on Pi 5 is the 3-pin debug connector, which Pi 500
      // lacks; device 0 is GPIO14/15, matching Pi 4.
      mSerial(0, FALSE, 0),
#endif
      mLog(&mSerial), mTimer(&mInterrupt), mLogger(mKernelOptions.GetLogLevel(), &mTimer),
      mGPIOManager(&mInterrupt),
      mEMMC(&mInterrupt, &mTimer, &mActLED),
      mUSBHCI(&mInterrupt, &mTimer, TRUE), mConsole(&mSerial, &mLog),
      mEmulatorCore(CMemorySystem::Get()),
      m_MergedModifiers(0),
      m_KeyQueueHead(0), m_KeyQueueTail(0), m_USBSticks(0),
      m_bGPIOJoysticks(false) {
  s_pThis = this;
  for (unsigned i = 0; i < HOST_USB_STICKS; i++) {
    m_pUSBStick[i] = 0;
    m_USBStickIndex[i] = i;
    m_USBStick[i] = 0;
  }
  for (unsigned i = 0; i < MAX_KEYBOARDS; i++) {
    m_pKeyboard[i] = 0;
    m_KeyboardIndex[i] = i;
    m_KeyboardModifiers[i] = 0;
    memset(m_KeyboardKeys[i], 0, sizeof m_KeyboardKeys[i]);
  }
  memset(m_KeyDown, 0, sizeof m_KeyDown);
  for (unsigned i = 0; i < HOST_PADS; i++) {
    m_pGamePad[i] = 0;
    m_PadState[i] = -1;
    memset(&m_PadInfo[i], 0, sizeof m_PadInfo[i]);
    m_PadButtons[i] = 0;
    memset(&m_PadInput[i], 0, sizeof m_PadInput[i]);
    m_PadAxisX[i] = 0;
    m_PadAxisY[i] = 1;
  }
  for (unsigned i = 0; i < MAX_MICE; i++) {
    m_pMouse[i] = 0;
    m_MouseIndex[i] = i;
    m_MouseButtons[i] = 0;
  }
  memset(m_pJoyPins, 0, sizeof m_pJoyPins);
}

CKernel::~CKernel(void) {}

bool CKernel::Initialize(void) {
  if (!mSerial.Initialize(115200)) {
    return false;
  }
  if (!mInterrupt.Initialize()) {
    return false;
  }
  if (!mLogger.Initialize(&mLog)) {
    return false;
  }
  mLogger.RegisterPanicHandler(PanicHandler);
  mLogger.Write(FromKernel, LogNotice, EMU_NAME " " BM7800_VERSION " (" BM7800_GIT
                ", " EMU_CORE_LABEL ")");
  if (mCPUThrottle.IsDynamic()) {
    mLogger.Write(FromKernel, LogNotice, "ARM clock %u MHz (maximum %u MHz)",
                  mCPUThrottle.GetClockRate() / 1000000,
                  mCPUThrottle.GetMaxClockRate() / 1000000);
  } else {
    mLogger.Write(FromKernel, LogNotice, "ARM clock %u MHz",
                  mCPUThrottle.GetClockRate() / 1000000);
  }

  if (!mTimer.Initialize()) {
    return false;
  }
  if (!mGPIOManager.Initialize()) {
    return false;
  }
  if (!mEMMC.Initialize()) {
    return false;
  }
  if (f_mount(&mFileSystem, "SD:", 1) != FR_OK) {
    mLogger.Write(FromKernel, LogError, "Cannot mount the SD card");
    return false;
  }
  // Settings saved by the emulator OSD menu win over cmdline.txt.
  mOptions.LoadSettings(EMU_CFG_FILE);

  const char *logging = mOptions.Get("enable_logging", "off");
  if (strcmp(logging, "file") == 0) {
    SetLogDestination(HOST_LOG_FILE);
  } else if (strcmp(logging, "uart") != 0) {
    SetLogDestination(HOST_LOG_OFF);
  }
  if (!mConsole.Initialize()) {
    return false;
  }
  CGlueStdioInit(mConsole);
  mLog.Flush();

  if (!mUSBHCI.Initialize()) {
    return false;
  }
  for (unsigned i = 0; i < HOST_USB_STICKS; i++) {
    if (f_mount(&mUSBFileSystem[i], kUSBVolume[i], 0) != FR_OK) {
      mLogger.Write(FromKernel, LogError, "Cannot mount %s", kUSBVolume[i]);
    }
  }
  mLog.Flush();

  const char *audio_out = mOptions.Get("audio_out", "auto");
  int volume = mOptions.GetInt("volume", 100);
  if (volume < 0) {
    volume = 0;
  } else if (volume > 100) {
    volume = 100;
  }

  Pi4Sound::Output sound_output = Pi4Sound::Output::Auto;
  if (strcmp(audio_out, "hdmi") == 0) {
    sound_output = Pi4Sound::Output::Hdmi;
  } else if (strcmp(audio_out, "analog") == 0 || strcmp(audio_out, "headphones") == 0) {
    sound_output = Pi4Sound::Output::Headphones;
  }

  const char *video_driver = mOptions.Get("video_driver", "kms");
  Pi4Video::Driver driver = Pi4Video::Driver::Kms;
  if (strcmp(video_driver, "hvs") == 0) {
    driver = Pi4Video::Driver::Hvs;
  } else if (strcmp(video_driver, "firmware") == 0) {
    driver = Pi4Video::Driver::Firmware;
  }
  bool rgb565 = false;
#ifdef EMU_VIDEO_RGB565
  rgb565 = true;
#endif
  if (!mVideo.Initialize(mOptions.GetBool("crt_shader", false),
                         mOptions.GetBool("smooth", false),
                         mOptions.GetBool("crt_curvature", false), driver,
                         rgb565)) {
    return false;
  }
  mLog.Flush();

  // Without sound the emulator still runs.
  mPi4Sound.Initialize(&mInterrupt, volume, sound_output);
  mLog.Flush();

  if (mOptions.GetBool("gpio_joysticks", false)) {
    SetupGPIOJoysticks();
  }

  bool ok = mEmulatorCore.Initialize();
  mLog.Flush();
  return ok;
}

void CKernel::UpdateUSBPlugAndPlay(void) {
  if (mUSBHCI.UpdatePlugAndPlay()) {
    SetupUSBKeyboards();
    SetupUSBGamePads();
    SetupUSBMice();
    SetupUSBSticks();
  }
}

TShutdownMode CKernel::Run(void) {
  SetupUSBKeyboards();
  SetupUSBGamePads();
  SetupUSBMice();
  SetupUSBSticks();
  mLog.Flush();
  mStarting = false;

  mEmulatorCore.Launch();

  // Bring up the V3D 3D GPU (4.2 on Pi 4, 7.1 on Pi 5) for CRT/smooth shaders.
#ifndef EMU_MAX_FB_W
#define EMU_MAX_FB_W 320
#endif
#ifndef EMU_MAX_FB_H
#define EMU_MAX_FB_H 292
#endif
  if (mOptions.GetBool("crt_gpu", true) && mGpu.Initialize() && mGpu.ClearTest() &&
      mRenderer.Initialize(&mGpu, 4096, 2160) &&
      mCrt.Initialize(&mGpu, &mRenderer, EMU_MAX_FB_W, EMU_MAX_FB_H)) {
    bool ok = true;
    if (mOptions.GetBool("crt_gpu_test", false)) {
      ok = mRenderer.CopyTest() && mCrt.Test();
    }
    if (ok) {
      mVideo.UseGpu(&mCrt);
    }
  }

  unsigned last_beat = 0;
  unsigned last_change = CTimer::GetClockTicks();
  bool stalled = false;
  for (;;) {
    UpdateUSBPlugAndPlay();

    unsigned beat = s_Core1Beat;
    unsigned now = CTimer::GetClockTicks();
    if (beat != last_beat) {
      if (stalled) {
        mLogger.Write(FromKernel, LogNotice, "Emulator running again after %u ms",
                      (now - last_change) / (CLOCKHZ / 1000));
        stalled = false;
      }
      last_beat = beat;
      last_change = now;
    } else if (beat != 0 && !stalled && now - last_change > 3 * CLOCKHZ) {
      mLogger.Write(FromKernel, LogWarning,
                    "Emulator has not moved for 3 s; last seen: %s",
                    (const char *)s_Core1Stage);
      stalled = true;
      if (strcmp((const char *)s_Core1Stage, "writing the log file") != 0) {
        mLog.Flush();
      }
    }
#if RASPPI >= 5
    Pi45BoardPoll();
#endif

    asm volatile("wfi");
  }

  return ShutdownHalt;
}

//
// USB keyboards
//

void CKernel::SetupUSBKeyboards(void) {
  for (unsigned i = 0; i < MAX_KEYBOARDS; i++) {
    if (m_pKeyboard[i] != 0) {
      continue;
    }
    char name[16];
    snprintf(name, sizeof name, "ukbd%u", i + 1);
    m_pKeyboard[i] =
        (CUSBKeyboardDevice *)mDeviceNameService.GetDevice(name, FALSE);
    if (m_pKeyboard[i] != 0) {
      m_pKeyboard[i]->RegisterRemovedHandler(KeyboardRemovedHandler,
                                             &m_KeyboardIndex[i]);
      m_pKeyboard[i]->RegisterKeyStatusHandlerRaw(KeyStatusHandlerRaw, FALSE,
                                                  &m_KeyboardIndex[i]);
      mLogger.Write(FromKernel, LogNotice, "Keyboard %u connected", i + 1);
    }
  }
}

void CKernel::KeyboardRemovedHandler(CDevice *pDevice, void *pContext) {
  (void)pDevice;
  CKernel *k = s_pThis;
  unsigned i = *(unsigned *)pContext;
  if (k == 0 || i >= MAX_KEYBOARDS) {
    return;
  }
  static const unsigned char no_keys[6] = {0, 0, 0, 0, 0, 0};
  KeyStatusHandlerRaw(0, no_keys, pContext);
  k->m_pKeyboard[i] = 0;
}

void CKernel::PushKeyEvent(int usage, int pressed) {
  unsigned head = m_KeyQueueHead;
  unsigned next = (head + 1) % KEY_QUEUE_SIZE;
  if (next == m_KeyQueueTail) {
    return;
  }
  m_KeyQueue[head] = (unsigned short)(usage | (pressed ? 0x100 : 0));
  DataMemBarrier();
  m_KeyQueueHead = next;
}

void CKernel::UpdateMergedKeys(void) {
  unsigned char down[256];
  unsigned char modifiers = 0;
  memset(down, 0, sizeof down);
  for (unsigned i = 0; i < MAX_KEYBOARDS; i++) {
    modifiers |= m_KeyboardModifiers[i];
    for (unsigned j = 0; j < 6; j++) {
      unsigned char key = m_KeyboardKeys[i][j];
      if (key > 3) {
        down[key] = 1;
      }
    }
  }
  for (unsigned bit = 0; bit < 8; bit++) {
    down[USAGE_FIRST_MODIFIER + bit] = (modifiers >> bit) & 1;
  }

  for (unsigned usage = 4; usage < 256; usage++) {
    if (down[usage] != m_KeyDown[usage]) {
      m_KeyDown[usage] = down[usage];
      PushKeyEvent(usage, down[usage]);
    }
  }
  m_MergedModifiers = modifiers;
}

void CKernel::KeyStatusHandlerRaw(unsigned char ucModifiers,
                                  const unsigned char RawKeys[6], void *pArg) {
  CKernel *k = s_pThis;
  unsigned i = *(unsigned *)pArg;
  if (k == 0 || i >= MAX_KEYBOARDS) {
    return;
  }
  for (unsigned j = 0; j < 6; j++) {
    if (RawKeys[j] == 0x01) {
      return;
    }
  }
  k->m_KeyboardModifiers[i] = ucModifiers;
  memcpy(k->m_KeyboardKeys[i], RawKeys, 6);
  k->UpdateMergedKeys();
}

int CKernel::KeyEvent(int *usage, int *pressed) {
  Core1Beat("reading keys");
  unsigned tail = m_KeyQueueTail;
  if (tail == m_KeyQueueHead) {
    return 0;
  }
  DataMemBarrier();
  unsigned short event = m_KeyQueue[tail];
  m_KeyQueueTail = (tail + 1) % KEY_QUEUE_SIZE;
  *usage = event & 0xff;
  *pressed = (event & 0x100) != 0;
  return 1;
}

int CKernel::KeyDown(int usage) {
  return usage >= 0 && usage < 256 ? m_KeyDown[usage] : 0;
}

unsigned CKernel::KeyModifiers(void) { return m_MergedModifiers; }

//
// USB gamepads
//

static void ReadPadAxes(const TGamePadState *state, bool known,
                        struct host_pad_input *input) {
  memset(input, 0, sizeof *input);
  input->has_dpad = known || state->nhats > 0;
  for (int axis = 0; axis < state->naxes && axis < HOST_PAD_AXES; axis++) {
    input->axes[axis].value = state->axes[axis].value;
    input->axes[axis].minimum = state->axes[axis].minimum;
    input->axes[axis].maximum = state->axes[axis].maximum;
    if (state->axes[axis].maximum > state->axes[axis].minimum)
      input->axis_mask |= 1u << axis;
  }
}

void CKernel::SetupUSBGamePads(void) {
  for (unsigned i = 0; i < HOST_PADS; i++) {
    if (m_pGamePad[i] != 0) {
      continue;
    }
    char name[16];
    snprintf(name, sizeof name, "upad%u", i + 1);
    m_pGamePad[i] =
        (CUSBGamePadDevice *)mDeviceNameService.GetDevice(name, FALSE);
    if (m_pGamePad[i] != 0) {
      CString *vendor = m_pGamePad[i]->GetDevice()->GetName(DeviceNameVendor);
      const char *product = m_pGamePad[i]->GetProperty(CDevice::PropertyProduct);
      if (product == 0) {
        product = "USB gamepad";
      }
      bool known = (m_pGamePad[i]->GetProperties() & GamePadPropertyIsKnown) != 0;
      const char *usb_id = vendor != 0 ? (const char *)*vendor : "";
      const bma_gamepad_profile *profile = BMA_GamepadProfile(usb_id, known);
      m_PadAxisX[i] = profile->axis_x;
      m_PadAxisY[i] = profile->axis_y;
      const TGamePadState *initial = m_pGamePad[i]->GetInitialState();
      unsigned count = initial->nbuttons > 0 ? initial->nbuttons : 0;
      uint32_t mask = count >= 32 ? UINT32_MAX : (UINT32_C(1) << count) - 1;
      struct host_pad_input input;
      ReadPadAxes(initial, known, &input);
      for (unsigned axis = 0; axis < HOST_PAD_AXES; axis++)
        input.axes[axis].value = ((int64_t)input.axes[axis].minimum
                                 + input.axes[axis].maximum) / 2;
      m_Lock.Acquire();
      snprintf(m_PadInfo[i].name, sizeof m_PadInfo[i].name, "%s",
               profile->name != 0 ? profile->name : product);
      snprintf(m_PadInfo[i].usb_id, sizeof m_PadInfo[i].usb_id, "%s", usb_id);
      m_PadInfo[i].known = known;
      m_PadInfo[i].button_mask = known ? 0xfff : host_pad_generic_buttons(mask);
      m_PadInfo[i].generation++;
      m_PadButtons[i] = 0;
      m_PadInput[i] = input;
      m_PadInfo[i].axis_mask = input.axis_mask;
      m_PadInfo[i].has_dpad = input.has_dpad;
      m_PadState[i] = 0;
      m_Lock.Release();
      m_pGamePad[i]->RegisterRemovedHandler(GamePadRemovedHandler);
      m_pGamePad[i]->RegisterStatusHandler(GamePadStatusHandler);
      mLogger.Write(FromKernel, LogNotice,
                    "Gamepad %u connected: %s (%s)%s, axes %d/%d", i + 1,
                    product, vendor != 0 ? (const char *)*vendor : "?",
                    known ? "" : " (generic)",
                    m_PadAxisX[i], m_PadAxisY[i]);
      delete vendor;
    }
  }
}

void CKernel::GamePadRemovedHandler(CDevice *pDevice, void *pContext) {
  (void)pContext;
  CKernel *k = s_pThis;
  if (k == 0) {
    return;
  }
  for (unsigned i = 0; i < HOST_PADS; i++) {
    if (k->m_pGamePad[i] == pDevice) {
      k->m_pGamePad[i] = 0;
      k->m_Lock.Acquire();
      k->m_PadState[i] = -1;
      k->m_PadButtons[i] = 0;
      k->m_Lock.Release();
    }
  }
}

static int AxisDirection(const TGamePadState *pState, int axis) {
  if (axis >= pState->naxes) {
    return 0;
  }
  int min = pState->axes[axis].minimum;
  int max = pState->axes[axis].maximum;
  if (max <= min) {
    return 0;
  }
  int centre = (min + max) / 2;
  int threshold = (max - min) / 4;
  int value = pState->axes[axis].value;
  if (value < centre - threshold) {
    return -1;
  }
  if (value > centre + threshold) {
    return 1;
  }
  return 0;
}

void CKernel::GamePadStatusHandler(unsigned nDeviceIndex,
                                   const TGamePadState *pState) {
  CKernel *k = s_pThis;
  if (k == 0 || nDeviceIndex >= HOST_PADS || k->m_pGamePad[nDeviceIndex] == 0) {
    return;
  }

  int state = 0;
  unsigned b = pState->buttons;
  bool known = (k->m_pGamePad[nDeviceIndex]->GetProperties() &
                GamePadPropertyIsKnown) != 0;

  if (known) {
    if (b & GamePadButtonA) state |= HOST_PAD_A;
    if (b & GamePadButtonB) state |= HOST_PAD_B;
    if (b & GamePadButtonX) state |= HOST_PAD_X;
    if (b & GamePadButtonY) state |= HOST_PAD_Y;
    if (b & (GamePadButtonLB | GamePadButtonLT)) state |= HOST_PAD_L;
    if (b & (GamePadButtonRB | GamePadButtonRT)) state |= HOST_PAD_R;
    if (b & (GamePadButtonSelect | GamePadButtonMinus)) state |= HOST_PAD_SELECT;
    if (b & (GamePadButtonStart | GamePadButtonPlus)) state |= HOST_PAD_START;
    if (b & GamePadButtonGuide) state |= HOST_PAD_HOME;
    if (b & GamePadButtonUp) state |= HOST_PAD_UP;
    if (b & GamePadButtonDown) state |= HOST_PAD_DOWN;
    if (b & GamePadButtonLeft) state |= HOST_PAD_LEFT;
    if (b & GamePadButtonRight) state |= HOST_PAD_RIGHT;
  } else {
    if (b & (1u << 0)) state |= HOST_PAD_A;
    if (b & (1u << 1)) state |= HOST_PAD_B;
    if (b & (1u << 2)) state |= HOST_PAD_X;
    if (b & (1u << 3)) state |= HOST_PAD_Y;
    if (b & ((1u << 4) | (1u << 6))) state |= HOST_PAD_L;
    if (b & ((1u << 5) | (1u << 7))) state |= HOST_PAD_R;
    if (b & (1u << 8)) state |= HOST_PAD_SELECT;
    if (b & (1u << 9)) state |= HOST_PAD_START;
    if (b & (1u << 12)) state |= HOST_PAD_HOME;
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

  struct host_pad_input input;
  ReadPadAxes(pState, known, &input);
  input.dpad = (state >> 12) & 0x0f;
  int x = AxisDirection(pState, known ? (int)GamePadAxisLeftX
                                      : k->m_PadAxisX[nDeviceIndex]);
  int y = AxisDirection(pState, known ? (int)GamePadAxisLeftY
                                      : k->m_PadAxisY[nDeviceIndex]);
  if (x < 0) state |= HOST_PAD_LEFT;
  if (x > 0) state |= HOST_PAD_RIGHT;
  if (y < 0) state |= HOST_PAD_UP;
  if (y > 0) state |= HOST_PAD_DOWN;

  uint32_t buttons;
  if (known) {
    buttons = state & 0xff;
    buttons &= ~(HOST_PAD_L | HOST_PAD_R);
    if (b & GamePadButtonLB) buttons |= 1u << 4;
    if (b & GamePadButtonRB) buttons |= 1u << 5;
    if (b & GamePadButtonLT) buttons |= 1u << 8;
    if (b & GamePadButtonRT) buttons |= 1u << 9;
    if (b & GamePadButtonL3) buttons |= 1u << 10;
    if (b & GamePadButtonR3) buttons |= 1u << 11;
    if (b & GamePadButtonTouchpad) buttons |= 1u << 13;
  } else {
    buttons = host_pad_generic_buttons(b);
  }
  k->m_Lock.Acquire();
  k->m_PadState[nDeviceIndex] = state;
  k->m_PadButtons[nDeviceIndex] = buttons;
  k->m_PadInfo[nDeviceIndex].button_mask |= buttons;
  k->m_PadInput[nDeviceIndex] = input;
  k->m_PadInfo[nDeviceIndex].axis_mask = input.axis_mask;
  k->m_PadInfo[nDeviceIndex].has_dpad = input.has_dpad;
  k->m_Lock.Release();
}

int CKernel::PadState(int pad) {
  if (pad < 0 || pad >= HOST_PADS) {
    return -1;
  }
  return m_PadState[pad];
}

int CKernel::PadInfo(int pad, struct host_pad_info *info) {
  if (pad < 0 || pad >= HOST_PADS) {
    return 0;
  }
  m_Lock.Acquire();
  int connected = m_PadState[pad] >= 0;
  if (connected) {
    *info = m_PadInfo[pad];
  }
  m_Lock.Release();
  return connected;
}

uint32_t CKernel::PadButtons(int pad) {
  if (pad < 0 || pad >= HOST_PADS) {
    return 0;
  }
  m_Lock.Acquire();
  uint32_t buttons = m_PadButtons[pad];
  m_Lock.Release();
  return buttons;
}

int CKernel::PadInput(int pad, struct host_pad_input *input) {
  if (pad < 0 || pad >= HOST_PADS)
    return 0;
  m_Lock.Acquire();
  int connected = m_PadState[pad] >= 0;
  if (connected)
    *input = m_PadInput[pad];
  m_Lock.Release();
  return connected;
}

//
// USB mice
//

static const unsigned kMouseDelay = 20000;
static const unsigned kMouseMaxSpan = 32000;

void CKernel::SetupUSBMice(void) {
  for (unsigned i = 0; i < MAX_MICE; i++) {
    if (m_pMouse[i] != 0) {
      continue;
    }
    char name[16];
    snprintf(name, sizeof name, "mouse%u", i + 1);
    CMouseDevice *mouse =
        (CMouseDevice *)mDeviceNameService.GetDevice(name, FALSE);
    if (mouse != 0) {
      mouse->RegisterRemovedHandler(MouseRemovedHandler, &m_MouseIndex[i]);
      mouse->RegisterStatusHandler(MouseStatusHandler, &m_MouseIndex[i]);
      m_pMouse[i] = mouse;
      mLogger.Write(FromKernel, LogNotice, "Mouse %u connected", i + 1);
    }
  }
}

void CKernel::MouseRemovedHandler(CDevice *pDevice, void *pContext) {
  (void)pDevice;
  CKernel *k = s_pThis;
  unsigned i = *(unsigned *)pContext;
  if (k == 0 || i >= MAX_MICE) {
    return;
  }
  k->m_Lock.Acquire();
  k->m_pMouse[i] = 0;
  k->m_MouseButtons[i] = 0;
  k->m_Lock.Release();
}

void CKernel::MouseStatusHandler(unsigned nButtons, int nDisplacementX,
                                 int nDisplacementY, int nWheelMove,
                                 void *pArg) {
  (void)nWheelMove;
  CKernel *k = s_pThis;
  unsigned i = *(unsigned *)pArg;
  if (k == 0 || i >= MAX_MICE) {
    return;
  }
  unsigned buttons = 0;
  if (nButtons & MOUSE_BUTTON_LEFT) buttons |= HOST_MOUSE_LEFT;
  if (nButtons & MOUSE_BUTTON_RIGHT) buttons |= HOST_MOUSE_RIGHT;
  if (nButtons & MOUSE_BUTTON_MIDDLE) buttons |= HOST_MOUSE_MIDDLE;
  unsigned now = CTimer::GetClockTicks();
  k->m_Lock.Acquire();
  k->m_MouseButtons[i] = buttons;
  if (nDisplacementX != 0 || nDisplacementY != 0) {
    unsigned start = k->m_MouseLastReport;
    if (now - start > kMouseMaxSpan) {
      start = now - kMouseMaxSpan;
    }
    k->m_MouseX += nDisplacementX;
    k->m_MouseY += nDisplacementY;
    TMouseReport &r = k->m_MouseHistory[k->m_MouseReports % MOUSE_HISTORY];
    r.start = start;
    r.end = now;
    r.x = k->m_MouseX;
    r.y = k->m_MouseY;
    r.dx = nDisplacementX;
    r.dy = nDisplacementY;
    k->m_MouseReports++;
  }
  k->m_MouseLastReport = now;
  k->m_Lock.Release();
}

unsigned CKernel::Mouse(int *dx, int *dy) {
  unsigned buttons = 0;
  unsigned when = CTimer::GetClockTicks() - kMouseDelay;
  m_Lock.Acquire();
  int x = m_MouseReadX, y = m_MouseReadY;
  unsigned kept = m_MouseReports < MOUSE_HISTORY ? m_MouseReports : MOUSE_HISTORY;
  for (unsigned n = 1; n <= kept; n++) {
    const TMouseReport &r = m_MouseHistory[(m_MouseReports - n) % MOUSE_HISTORY];
    if ((int)(when - r.start) < 0) {
      x = r.x - r.dx;
      y = r.y - r.dy;
      continue;
    }
    if ((int)(when - r.end) >= 0 || r.end == r.start) {
      x = r.x;
      y = r.y;
    } else {
      int left = (int)(r.end - when);
      int span = (int)(r.end - r.start);
      x = r.x - r.dx * left / span;
      y = r.y - r.dy * left / span;
    }
    break;
  }
  *dx = x - m_MouseReadX;
  *dy = y - m_MouseReadY;
  m_MouseReadX = x;
  m_MouseReadY = y;
  for (unsigned i = 0; i < MAX_MICE; i++) {
    buttons |= m_MouseButtons[i];
  }
  m_Lock.Release();
  return buttons;
}

//
// USB sticks
//

void CKernel::SetupUSBSticks(void) {
  for (unsigned i = 0; i < HOST_USB_STICKS; i++) {
    if (m_pUSBStick[i] != 0) {
      continue;
    }
    char name[16];
    snprintf(name, sizeof name, "umsd%u", i + 1);
    CDevice *stick = mDeviceNameService.GetDevice(name, TRUE);
    if (stick == 0) {
      continue;
    }
    stick->RegisterRemovedHandler(USBStickRemovedHandler, &m_USBStickIndex[i]);
    m_pUSBStick[i] = stick;
    if (++m_USBSticks == 0) {
      m_USBSticks = 1;
    }
    m_USBStick[i] = m_USBSticks;
    mLogger.Write(FromKernel, LogNotice, "USB stick connected as %s", kUSBVolume[i]);
  }
}

void CKernel::USBStickRemovedHandler(CDevice *pDevice, void *pContext) {
  CKernel *k = s_pThis;
  unsigned i = *(unsigned *)pContext;
  if (k == 0 || i >= HOST_USB_STICKS || pDevice != k->m_pUSBStick[i]) {
    return;
  }
  k->m_pUSBStick[i] = 0;
  k->m_USBStick[i] = 0;
  k->mLogger.Write(FromKernel, LogNotice, "USB stick %s removed", kUSBVolume[i]);
}

//
// GPIO joysticks (2-button Atari 7800 ProLine)
//

void CKernel::SetupGPIOJoysticks(void) {
  for (unsigned port = 0; port < 2; port++) {
    for (unsigned i = 0; i < 6; i++) {
      m_pJoyPins[port][i] = new CGPIOPin(kJoyGpio[port][i],
                                         GPIOModeInputPullUp, &mGPIOManager);
    }
  }
  m_bGPIOJoysticks = true;
  mLogger.Write(FromKernel, LogNotice, "GPIO 2-button joysticks enabled");
}

int CKernel::GpioJoystick(int port) {
  if (!m_bGPIOJoysticks || port < 0 || port > 1) {
    return 0;
  }
  static const int bits[6] = {HOST_JOY_UP, HOST_JOY_DOWN, HOST_JOY_LEFT,
                              HOST_JOY_RIGHT, HOST_JOY_FIRE, HOST_JOY_FIRE2};
  int state = 0;
  for (unsigned i = 0; i < 6; i++) {
    if (m_pJoyPins[port][i]->Read() == LOW) {
      state |= bits[i];
    }
  }
  return state;
}

//
// Video
//

int CKernel::VideoInit(int width, int height, uint8_t **pixels, int *pitch) {
  return mVideo.Allocate(width, height, pixels, pitch, 1);
}

int CKernel::VideoInitRgb565(int width, int height, uint16_t **pixels,
                             int *pitch_bytes) {
  uint8_t *raw = 0;
  int r = mVideo.Allocate(width, height, &raw, pitch_bytes, 2);
  *pixels = (uint16_t *)raw;
  return r;
}

void CKernel::VideoSetView(int x, int y, int w, int h, double aspect) {
  mVideo.SetView(x, y, w, h, aspect, mOptions.GetDouble("scale", 1.0));
}

void CKernel::VideoSetPalette(int index, uint32_t rgb) {
  mVideo.SetPalette(index, rgb);
}

void CKernel::DisplaySize(int *width, int *height) {
  mVideo.DisplaySize(width, height);
}

void CKernel::VideoUpdatePalette(void) { mVideo.UpdatePalette(); }

bool CKernel::DisplayMatchRate(double fps) {
  Core1Beat("setting the video mode");
  unsigned lines = 0;
  const char *resolution = mOptions.Get("resolution", "auto");
  if (strcmp(resolution, "1920x1080") == 0) {
    lines = 1080;
  } else if (strcmp(resolution, "1280x720") == 0) {
    lines = 720;
  }
  bool changed = mVideo.MatchRate(fps, Pi4Sound::SAMPLE_RATE, lines);
  Core1Beat("emulating");
  return changed;
}

bool CKernel::DisplayResolutionChoice(void) { return mVideo.ResolutionChoice(); }

void CKernel::VideoPresent(int wait_vsync) {
  Core1Beat("running Circle tasks");
  CScheduler::Get()->Yield();
  Core1Beat("writing the log file");
  mLog.Drain();
  Core1Beat("showing a frame (framebuffer)");
  mVideo.Present(wait_vsync != 0);
  Core1Beat("emulating");
}

//
// Sound
//

unsigned CKernel::SoundOpen(unsigned freq, int channels,
                            unsigned latency_frames) {
  (void)freq; // HDMI/PWM runs at Pi4Sound::SAMPLE_RATE (48000 Hz).
  return mPi4Sound.Open(channels, latency_frames);
}

void CKernel::SoundClose(void) {
  // Audio device stays open on core 0.
}

unsigned CKernel::SoundFreeFrames(void) { return mPi4Sound.FreeFrames(); }

unsigned CKernel::SoundQueuedFrames(void) { return mPi4Sound.QueuedFrames(); }

unsigned CKernel::SoundChunkFrames(void) { return Pi4Sound::ChunkFrames(); }

unsigned CKernel::SoundMinBufferMs(void) { return Pi4Sound::MinLatencyMs(); }

void CKernel::SoundWrite(const int16_t *samples, unsigned frames) {
  Core1Beat("writing sound (HDMI)");
  mPi4Sound.Write(samples, frames);
  Core1Beat("emulating");
}

//
// System
//

double CKernel::Time(void) {
  return (double)CTimer::GetClockTicks64() / CLOCKHZ;
}

void CKernel::Reboot(void) {
  mLogger.Write(FromKernel, LogNotice, "Rebooting");
  mLog.Close();
  reboot();
}

void CKernel::PowerOff(void) {
  mLogger.Write(FromKernel, LogNotice, "Powering off");
  mLog.Close();
  mVideo.Blank();
  CTimer::SimpleMsDelay(100);
  {
    CBcmPropertyTags tags;
    TPropertyTagSimple tag;
    tags.GetTag(0x00030048, &tag, sizeof tag, 0);
  }
  CBcmWatchdog watchdog;
  watchdog.Restart(CBcmWatchdog::PartitionHalt);
}

void CKernel::PanicHandler(void) { FlushStartupLog(); }

void FlushStartupLog(void) {
  CKernel *kernel = CKernel::Get();
  if (kernel != 0 && kernel->mStarting) {
    kernel->mLog.Flush();
  }
}

bool CKernel::SetLogDestination(int destination) {
  if (!mLog.SetDestination(destination)) {
    mSerial.Write("Cannot open " LOG_FILE "\n", sizeof("Cannot open " LOG_FILE "\n") - 1);
    return false;
  }
  if (destination == HOST_LOG_FILE) {
    char text[512];
    int len;
    while ((len = mLogger.Read(text, sizeof text)) > 0) {
      mLog.WriteFile(text, len);
    }
  }
  return true;
}

//
// host.h: C entry points for the emulator.
//

extern "C" {

const char *circle_get_disk_volume(void) { return "SD"; }

const char *host_option(const char *name, const char *default_value) {
  Options *o = Options::Get();
  return o ? o->Get(name, default_value) : default_value;
}

int host_option_int(const char *name, int default_value) {
  Options *o = Options::Get();
  return o ? o->GetInt(name, default_value) : default_value;
}

double host_option_double(const char *name, double default_value) {
  Options *o = Options::Get();
  return o ? o->GetDouble(name, default_value) : default_value;
}

int host_option_set(const char *name, const char *value) {
  Options *o = Options::Get();
  return o && o->Set(name, value);
}

int host_options_save(void) {
  Options *o = Options::Get();
  return o && o->SaveSettings();
}

const char *host_model_name(void) {
  return CMachineInfo::Get()->GetMachineName();
}

void host_display_size(int *width, int *height) {
  CKernel::Get()->DisplaySize(width, height);
}

int host_display_match_rate(double fps) {
  return CKernel::Get()->DisplayMatchRate(fps) ? 1 : 0;
}

int host_display_resolution_choice(void) {
  return CKernel::Get()->DisplayResolutionChoice() ? 1 : 0;
}

double host_time(void) { return CKernel::Get()->Time(); }

void host_sleep_us(unsigned us) {
  double end = host_time() + us / 1000000.0;
  for (;;) {
    Core1Beat("sleeping");
    CScheduler::Get()->Yield();
    CKernel::Get()->DrainLog();
    double left = end - host_time();
    if (left <= 0) {
      break;
    }
    unsigned step = left > 0.001 ? 1000 : (unsigned)(left * 1000000.0);
    if (step > 0) {
      CTimer::SimpleusDelay(step);
    }
  }
}

void host_yield(void) { CScheduler::Get()->Yield(); }

int host_video_init(int width, int height, uint8_t **pixels, int *pitch) {
  return CKernel::Get()->VideoInit(width, height, pixels, pitch);
}

int host_video_init_rgb565(int width, int height, uint16_t **pixels,
                           int *pitch_bytes) {
  return CKernel::Get()->VideoInitRgb565(width, height, pixels, pitch_bytes);
}

void host_video_set_view(int x, int y, int w, int h, double aspect) {
  CKernel::Get()->VideoSetView(x, y, w, h, aspect);
}

void host_video_set_palette(int index, uint32_t rgb) {
  CKernel::Get()->VideoSetPalette(index, rgb);
}

void host_video_update_palette(void) { CKernel::Get()->VideoUpdatePalette(); }

void host_video_present(int wait_vsync) {
  CKernel::Get()->VideoPresent(wait_vsync);
}

unsigned host_sound_open(unsigned freq, int channels, unsigned latency_frames) {
  return CKernel::Get()->SoundOpen(freq, channels, latency_frames);
}

void host_sound_close(void) { CKernel::Get()->SoundClose(); }

unsigned host_sound_free_frames(void) {
  return CKernel::Get()->SoundFreeFrames();
}

unsigned host_sound_queued_frames(void) {
  return CKernel::Get()->SoundQueuedFrames();
}

unsigned host_sound_chunk_frames(void) {
  return CKernel::Get()->SoundChunkFrames();
}

unsigned host_sound_min_buffer_ms(void) {
  return CKernel::Get()->SoundMinBufferMs();
}

void host_sound_write(const int16_t *samples, unsigned frames) {
  CKernel::Get()->SoundWrite(samples, frames);
}

int host_key_event(int *usage, int *pressed) {
  return CKernel::Get()->KeyEvent(usage, pressed);
}

int host_key_down(int usage) { return CKernel::Get()->KeyDown(usage); }

unsigned host_key_modifiers(void) { return CKernel::Get()->KeyModifiers(); }

int host_pad_state(int pad) { return CKernel::Get()->PadState(pad); }
int host_pad_info(int pad, struct host_pad_info *info) {
  return CKernel::Get()->PadInfo(pad, info);
}
uint32_t host_pad_buttons(int pad) { return CKernel::Get()->PadButtons(pad); }
int host_pad_input(int pad, struct host_pad_input *input) {
  return CKernel::Get()->PadInput(pad, input);
}

unsigned host_mouse(int *dx, int *dy) { return CKernel::Get()->Mouse(dx, dy); }

unsigned host_usb_stick(int n) { return CKernel::Get()->USBStick(n); }

const char *host_usb_root(int n) {
  static const char *const kRoot[HOST_USB_STICKS] = {"USB:/", "USB2:/", "USB3:/"};
  return n >= 0 && n < HOST_USB_STICKS ? kRoot[n] : 0;
}

int host_gpio_joystick(int port) { return CKernel::Get()->GpioJoystick(port); }

void host_reboot(void) { CKernel::Get()->Reboot(); }

void host_power_off(void) { CKernel::Get()->PowerOff(); }

void host_log(const char *message) {
  CLogger::Get()->Write(FromKernel, LogNotice, "%s", message);
}

int host_log_destination(void) { return CKernel::Get()->GetLogDestination(); }

int host_set_log_destination(int destination) {
  return CKernel::Get()->SetLogDestination(destination);
}

} // extern "C"
