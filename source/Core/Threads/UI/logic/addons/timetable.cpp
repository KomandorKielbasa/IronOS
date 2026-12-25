// Timetable: the PC page uploads the text in USB mode. The time also comes from the PC and lasts until the power is unplugged, unless there is a DS3231.
#include "configuration.h"
#ifdef ADDON_TIMETABLE
#include "BSP.h"
#include "addons.hpp"
#include "stm32f1xx_hal.h"
#include <string.h>

struct Header {
  uint32_t magic, length, crc; // crc32 of the text alone
};
#define MAGIC 0x4E414C50u // "PLAN"

static const Header *const header = (const Header *)TIMETABLE_ADDRESS;
static const char *const   body   = (const char *)(TIMETABLE_ADDRESS + sizeof(Header));

static bool isValid(const Header *h) {
  return h->magic == MAGIC && h->length && h->length < TIMETABLE_SIZE - sizeof(Header) && ~crcAdd(~0u, (const uint8_t *)(h + 1), h->length) == h->crc && ((const char *)(h + 1))[h->length - 1] == 0;
}

bool timetableSave(const uint8_t *d, uint32_t n) {
  if (n > TIMETABLE_SIZE || n < sizeof(Header) || !isValid((const Header *)d) || ((const Header *)d)->length + sizeof(Header) > n) {
    return false;
  }
  pagesSave(TIMETABLE_ADDRESS, TIMETABLE_SIZE / 1024, d, n);
  return isValid(header);
}

// ================= time =================
static uint32_t timeBase, timeTick;

void timeSet(uint32_t s) {
  timeBase = s;
  timeTick = now();
}

uint32_t timeNow() {
  if (!timeBase) {
    return 0;
  }
  const uint32_t s = (now() - timeTick) / 1000; // moves the base, so that the ms counter may wrap around
  timeBase += s;
  timeTick += s * 1000;
  return timeBase;
}

#define TIME_MARK 0x5A43
static void bkp() {
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_RCC_BKP_CLK_ENABLE();
  HAL_PWR_EnableBkUpAccess();
}

void timeBeforeRestart() {
  const uint32_t t = timeNow();
  bkp();
  BKP->DR1 = t & 0xFFFF;
  BKP->DR2 = t >> 16;
  BKP->DR3 = t ? TIME_MARK : 0;
  __HAL_RCC_CLEAR_RESET_FLAGS();
}

void timeAfterStart() {
  bkp();
  // Only after our own restart: after a power cut the stored time would be out of date
  if (BKP->DR3 == TIME_MARK && (RCC->CSR & RCC_CSR_SFTRSTF) && !(RCC->CSR & RCC_CSR_PORRSTF)) {
    timeSet((BKP->DR1 | BKP->DR2 << 16) + 2);
  }
  BKP->DR3         = 0;
  const uint32_t z = rtcRead(); // the chip with a battery wins
  if (z) {
    timeSet(z);
  }
}

// ================= screen =================
static const char *line(const char *s, char *b) { // copies a line; returns the start of the next one or nullptr at the end of the day
  int n = 0;
  while (*s && *s != '\n' && *s != '\f') {
    if (n < 47) {
      b[n++] = *s;
    }
    s++;
  }
  b[n] = 0;
  return *s == '\n' ? s + 1 : nullptr;
}

static int minutes(const char *s) { // "8:05 ..." -> minutes, -1 when the line does not start with a time
  int h = 0, m = 0, i = 0;
  while (*s >= '0' && *s <= '9' && i++ < 2) {
    h = h * 10 + *s++ - '0';
  }
  if (!i || (*s != ':' && *s != '.') || s[1] < '0' || s[1] > '5' || s[2] < '0' || s[2] > '9' || h > 23) {
    return -1;
  }
  m = (s[1] - '0') * 10 + s[2] - '0';
  return h * 60 + m;
}

void timetable() {
  char b[48];
  if (!isValid(header)) {
    clear();
    textCentred(0, TR("PLAN LEKCJI", "TIMETABLE"));
    invert(0, 0, 128, 8);
    drawText(0, 8, TR("Brak planu. Podłącz", "None yet. Connect to"));
    drawText(0, 16, TR("PC, włącz USB i wgraj", "a PC, start USB and"));
    drawText(0, 24, TR("plik CSV ze strony.", "upload a CSV file."));
    release();
    do {
      frame(40);
    } while (!k.click && !k.done && idleTime() < 120000);
    return;
  }
  int days = 1;
  for (const char *s = body; *s; s++) {
    days += *s == '\f';
  }
  static int remembered;
  int        day = remembered < days ? remembered : 0, from = -1; // from: first visible lesson, -1 = choose by the time
  if (rtcFound()) {
    const uint32_t z = rtcRead();
    if (z) {
      timeSet(z);
    }
  }
  uint32_t c = timeNow();
  if (c) {
    const int d = (c / 86400 + 3) % 7; // 0 = Monday
    day         = d < days ? d : 0;
  }
  release();
  for (;;) {
    c                 = timeNow();
    const int   today = c ? (c / 86400 + 3) % 7 : -1, min = c / 60 % 1440;
    const char *s = body;
    for (int i = 0; i < day; i++) {
      s = strchr(s, '\f') + 1;
    }
    char name[48];
    s = line(s, name);
    // how many lessons and which one is on
    int         count = 0, current = -1;
    const char *p = s;
    while (p) {
      p           = line(p, b);
      const int g = minutes(b);
      if (day == today && g >= 0 && min >= g && min < g + 45) {
        current = count;
      }
      count++;
    }
    if (from < 0) {
      from = current > 0 ? current - 1 : 0;
    }
    if (from > count - 3) {
      from = count > 3 ? count - 3 : 0;
    }
    clear();
    drawText(1, 0, name);
    if (c) {
      const int h = min / 60, m = min % 60, x = number(h > 9 ? 98 : 104, 0, h);
      number(drawText(x, 0, m > 9 ? ":" : ":0"), 0, m);
    } else {
      textRight(127, 0, TR("- dzień", "- day"));
    }
    invert(0, 0, 128, 8);
    p = s;
    for (int i = 0; p && i < from + 3; i++) {
      p = line(p, b);
      if (i >= from) {
        drawText(0, 8 + (i - from) * 8, b);
        if (i == current) {
          invert(0, 8 + (i - from) * 8, 126, 8);
        }
      }
    }
    if (count > 3) {
      rect(127, 8 + 24 * from / count, 1, 24 * 3 / count + 1);
    }
    frame(40);
    if (k.done || k.click == BOTH || idleTime() > 300000) {
      return;
    }
    if (k.click == MINUS) {
      day = remembered = (day + 1) % days;
      from             = -1;
    }
    if (k.click == PLUS) {
      from = from + 3 >= count ? 0 : from + 3;
    } else if (k.hold == PLUS && k.first) {
      from = 0;
    }
  }
}
#endif
