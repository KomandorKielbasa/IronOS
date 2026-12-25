// Restoring a backup of settings and tips. The PC page puts the data together, here it is checked as a whole and only then saved:
//   u32 "KOP1", u32 CRC32 of the rest, u16 IronOS settings marker, u16 number of settings, u16 values..., (padded to 4), Tips or nothing
// All or nothing: one value out of range rejects the backup.
#include "configuration.h"
#ifdef ADDON_BACKUP
#include "Settings.h"
#include "addons.hpp"
#include <string.h>

#define MAGIC 0x31504F4Bu

struct Backup {
  uint32_t magic, crc;
  uint16_t version, count, u[SettingsOptions::SettingsOptionsLength + SettingsOptions::SettingsOptionsLength % 2];
};

bool backupRestore(const uint8_t *d, uint32_t n) {
  const Backup &p = *(const Backup *)d;
  if (n < sizeof p || p.magic != MAGIC || p.crc != ~crcAdd(~0u, d + 8, n - 8) || p.version != SETTINGSVERSION || p.count != SettingsOptions::SettingsOptionsLength) {
    return false;
  }
  for (int i = 0; i < SettingsOptions::SettingsOptionsLength; i++) {
    if (p.u[i] < settingsConstants[i].min || p.u[i] > settingsConstants[i].max) {
      return false;
    }
  }
  if (!p.u[SettingsOptions::TemperatureInF] && p.u[SettingsOptions::SolderingTemp] > MAX_TEMP_C) {
    return false;
  }
#ifdef ADDONS_TIPS
  if (n == sizeof p + sizeof(TipPage)) {
    const TipPage &g = *(const TipPage *)(d + sizeof p);
    if (!tipsValid(g)) {
      return false;
    }
    tipsRestore(g);
  } else
#endif
      if (n != sizeof p) {
    return false;
  }
  for (int i = 0; i < SettingsOptions::SettingsOptionsLength; i++) {
    setSettingValue((SettingsOptions)i, p.u[i]);
  }
  saveSettings();
  return !memcmp((const uint8_t *)SETTINGS_START_PAGE + 4, p.u, 2 * SettingsOptions::SettingsOptionsLength);
}
#endif
