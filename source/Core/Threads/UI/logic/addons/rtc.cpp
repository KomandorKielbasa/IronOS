// Optional DS3231 / DS3231M clock on the display bus (SCL = PB6, SDA = PB7), with its own battery. Without the chip nothing changes.
// Also on this bus: the display 0x3C and, on board H1.4, the USB-PD chip FS2711 0x2D (0x2C when waking up). 0x68 is free.
#include "configuration.h"
#ifdef ADDON_RTC
#include "I2CBB2.hpp"
#include "addons.hpp"
#include <string.h>

#define DS_ADDRESS (0x68 << 1)
enum { DS_TIME = 0x00, DS_CONTROL = 0x0E, DS_STATUS = 0x0F, DS_TEMP_ML = 0x12, DS_COUNT = 0x13 };

static bool detected;

static bool    bcd(uint8_t b, uint8_t from, uint8_t upTo) { return (b & 15) < 10 && b >= from && b <= upTo; } // limits in BCD as well
static int     fromBcd(uint8_t b) { return (b >> 4) * 10 + (b & 15); }
static uint8_t toBcd(uint32_t v) { return v / 10 << 4 | v % 10; }

// Another chip at 0x68 (MPU6050, DS1307) does not have a valid date, zeros in the reserved bits and an address that wraps after 0x12, all at once.
static bool readChip(uint8_t *r) {
  if (!I2CBB2::Mem_Read(DS_ADDRESS, 0, r, DS_COUNT + 1)) {
    return false;
  }
  const uint8_t g = r[2];
  return bcd(r[0], 0, 0x59) && bcd(r[1], 0, 0x59) && ((g & 0x40) ? !(g & 0x80) && bcd(g & 0x1F, 1, 0x12) : bcd(g, 0, 0x23)) && r[3] >= 1 && r[3] <= 7 && bcd(r[4], 1, 0x31) &&
         bcd(r[5] & 0x7F, 1, 0x12) && bcd(r[6], 0, 0x99) && !(r[DS_STATUS] & 0x70) && !(r[DS_TEMP_ML] & 0x3F) && (r[DS_COUNT] == r[0] || r[DS_COUNT] == toBcd((fromBcd(r[0]) + 1) % 60));
}

static uint32_t daysSince1970(int r, int m, int d) { // Gregorian calendar
  r -= m <= 2;
  const int e = r / 400, y = r - e * 400, n = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  return e * 146097 + y * 365 + y / 4 - y / 100 + n - 719468;
}

bool rtcFound() { return detected; }

uint32_t rtcRead() { // 0 = no chip, or it does not know the time
  uint8_t r[DS_COUNT + 1];
  detected = readChip(r) || readChip(r);  // again, in case the read was disturbed
  if (!detected || r[DS_STATUS] & 0x80) { // OSF: the clock has stopped, for example no battery
    return 0;
  }
  int h = r[2] & 0x40 ? fromBcd(r[2] & 0x1F) % 12 + (r[2] & 0x20 ? 12 : 0) : fromBcd(r[2]);
  return daysSince1970(2000 + fromBcd(r[6]), fromBcd(r[5] & 0x1F), fromBcd(r[4])) * 86400 + h * 3600 + fromBcd(r[1]) * 60 + fromBcd(r[0]);
}

bool rtcWrite(uint32_t s) {
  uint8_t r[DS_COUNT + 1];
  detected = readChip(r) || readChip(r); // never write to an unknown chip
  if (!detected || s < 946684800u) {
    return false;
  }
  const uint32_t days = s / 86400;
  int            year = 2000, month = 1;
  while (daysSince1970(year + 1, 1, 1) <= days) {
    year++;
  }
  while (month < 12 && daysSince1970(year, month + 1, 1) <= days) {
    month++;
  }
  if (year > 2099) {
    return false;
  }
  const uint8_t c[7]  = {toBcd(s % 60), toBcd(s / 60 % 60), toBcd(s / 3600 % 24), (uint8_t)((days + 3) % 7 + 1), toBcd(days - daysSince1970(year, month, 1) + 1), toBcd(month), toBcd(year - 2000)};
  const uint8_t st[2] = {0x1C, 0x00}; // the clock also runs on the battery, no alarms, no 32 kHz output, OSF cleared
  return I2CBB2::Mem_Write(DS_ADDRESS, DS_TIME, c, 7) && I2CBB2::Mem_Write(DS_ADDRESS, DS_CONTROL, st, 2) && rtcRead() - s < 3;
}
#endif
