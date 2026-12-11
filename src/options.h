//
// options.h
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
// Reads key=value options from cmdline.txt on the SD card, and from
// bm7800.cfg, where the BM7800 menu saves its settings. A setting in
// bm7800.cfg wins over the same option in cmdline.txt.
//

#ifndef BM7800_OPTIONS_H_
#define BM7800_OPTIONS_H_

#include <circle/bcmpropertytags.h>

#define OPTIONS_MAX 32
#define SETTINGS_MAX 48
#define SETTING_NAME_MAX 24
#define SETTING_VALUE_MAX 72

class Options {
public:
  Options(void);

  const char *Get(const char *name, const char *default_value = 0) const;
  int GetInt(const char *name, int default_value) const;
  double GetDouble(const char *name, double default_value) const;
  bool GetBool(const char *name, bool default_value) const;

  void LoadSettings(const char *path);
  bool Set(const char *name, const char *value);
  bool SaveSettings(void);

  static Options *Get(void);

private:
  int FindSetting(const char *name) const;

  char m_SettingsPath[64];
  int m_nSettings;
  char m_SettingName[SETTINGS_MAX][SETTING_NAME_MAX];
  char m_SettingValue[SETTINGS_MAX][SETTING_VALUE_MAX];

  TPropertyTagCommandLine m_TagCommandLine;
  int m_nCount;
  const char *m_pName[OPTIONS_MAX];
  const char *m_pValue[OPTIONS_MAX];

  static Options *s_pThis;
};

#endif
