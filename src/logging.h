//
// logging.h
//
// BM7800 - A bare metal Atari 7800 emulator for Raspberry Pi 4 and 5
// Based on BMA800XL (Copyright (C) 2026 aminch <https://github.com/aminch>)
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
// Where the log (Circle's logger and stdio) goes: the serial port (UART),
// the serial port and /bm7800.log on the SD card (file), or nowhere.
//

#ifndef BM7800_LOGGING_H_
#define BM7800_LOGGING_H_

#include <circle/device.h>
#include <circle/spinlock.h>

#include "host.h"
#include "sdcard/sd_fs.h"

#ifndef EMU_LOG_FILE
#define EMU_LOG_FILE "/bm7800.log"
#endif

#define LOG_FILE EMU_LOG_FILE

// During start up, writes the log to the card now if it goes to the file
// (see CLogDevice::Flush()); afterwards does nothing. Implemented by the
// kernel.
void FlushStartupLog(void);

class CLogDevice : public CDevice {
public:
  CLogDevice(CDevice *pSerial);

  bool SetDestination(int destination);
  int GetDestination(void) const { return m_Destination; }

  int Write(const void *pBuffer, size_t nCount) override;
  void WriteFile(const void *pBuffer, size_t nCount);

  void Drain(void);
  void Flush(void);
  void Close(void);

private:
  enum { QUEUE_SIZE = 32768, WRITE_SIZE = 1024 };

  CDevice *m_pSerial;
  volatile int m_Destination;
  sd_file *m_pFile;
  CSpinLock m_Lock;
  char m_Queue[QUEUE_SIZE];
  char m_WriteBuffer[WRITE_SIZE];
  unsigned m_QueueRead;
  unsigned m_QueueWrite;
  volatile unsigned m_QueueLength;
  unsigned m_Dropped;
  unsigned m_LastSync;
  bool m_bUnsynced;
};

#endif
