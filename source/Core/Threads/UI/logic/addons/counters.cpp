// Counters of each tip: heating time and energy. The energy is calculated from voltage, tip resistance and PWM duty, nothing measures it.
// The two pages at COUNTERS_ADDRESS are a log: each save appends the whole state in a new place and leaves the previous one, so
// losing power while saving goes back to the previous state. A page is erased only when the other one is full.
// Saved when heating ends, and every 5 minutes while heating (append only, no page erase, which stops the CPU for 40 ms).
#include "configuration.h"
#ifdef ADDON_COUNTERS
#include "Settings.h"
#include "addons.hpp"
#include "cmsis_os.h"
#include "main.hpp"
#include <string.h>

#define PER_PAGE   (1024 / sizeof(Counters))
#define SAVE_EVERY 300000 // ms

static Counters          state;
static int               place = -1; // position of the current record, 0..2 * PER_PAGE - 1, -1 = none
static bool              loaded, changed;
static uint32_t          saved; // ms
static uint32_t          restMs, restJ;
static volatile uint32_t newMs, newJ; // from the PID thread: ms and 0.1 mJ

static const Counters *where(int i) { return (const Counters *)(COUNTERS_ADDRESS + i / PER_PAGE * 1024 + i % PER_PAGE * sizeof(Counters)); }

static uint32_t checksum(const Counters &x) { return ~crcAdd(~0u, (const uint8_t *)&x, offsetof(Counters, crc)); }

static void load() {
  loaded = true;
  for (int i = 0; i < (int)(2 * PER_PAGE); i++) {
    const Counters &x = *where(i);
    if (x.crc == checksum(x) && (place < 0 || x.idx > state.idx)) {
      state = x;
      place = i;
    }
  }
}

static bool emptySlot(int i) {
  const uint32_t *p = (const uint32_t *)where(i);
  for (unsigned j = 0; j < sizeof(Counters) / 4; j++) {
    if (p[j] != ~0u) {
      return false;
    }
  }
  return true;
}

static bool save(bool mayErase) {
  state.idx++;
  state.crc = checksum(state);
  for (int i = place + 1; place < 0 ? i < (int)PER_PAGE : i % PER_PAGE; i++) {
    if (emptySlot(i) && pageAppend((uint32_t)where(i), (const uint8_t *)&state, sizeof state)) {
      place = i;
      return true;
    }
  }
  if (!mayErase) {
    return false;
  }
  const int i = place >= 0 && place < (int)PER_PAGE ? PER_PAGE : 0;
  pagesSave((uint32_t)where(i), 1, (const uint8_t *)&state, sizeof state);
  if (memcmp(where(i), &state, sizeof state)) {
    return false;
  }
  place = i;
  return true;
}

// PID thread, after each change of power: until the next call the heater gets x10W
void countersPower(uint32_t x10W) {
  static uint32_t power, when;
  static bool     wasHeating;
  const uint32_t  t  = xTaskGetTickCount();
  uint32_t        dt = t - when;
  if (dt > 200) { // the controller was paused, the output was off then
    dt = 200;
  }
  if (wasHeating) {
    newMs += dt;
    newJ += power * dt;
  }
  when       = t;
  power      = x10W;
  wasHeating = currentTempTargetDegC > 0;
}

void countersStep() {
  if (!loaded) {
    load();
  }
  taskENTER_CRITICAL();
  restMs += newMs;
  restJ += newJ;
  newMs = newJ = 0;
  taskEXIT_CRITICAL();
  const int      g = selectedTip();
  const uint32_t s = restMs / 1000, j = restJ / 10000;
  if (s) { // less than a second waits for the next time, so that it does not cause a save of its own
    state.s[g] += s;
    state.j[g] += j;
    restMs %= 1000;
    restJ %= 10000;
    if (!changed) {
      saved = now();
    }
    changed = true;
  }
  const bool heating = currentTempTargetDegC > 0;
  if (changed && (!heating || now() - saved > SAVE_EVERY)) {
    saved   = now();
    changed = !save(!heating) && heating; // one attempt when not heating: a worn out page must not be erased over and over
  }
}

bool countersRestore(const uint8_t *d, uint32_t n) {
  const Counters &x = *(const Counters *)d;
  if (n != sizeof x || x.crc != checksum(x)) {
    return false;
  }
  countersStep();
  memcpy(state.s, x.s, sizeof state.s);
  memcpy(state.j, x.j, sizeof state.j);
  return save(true);
}

// Right aligned number: ends before x
static void rightAligned(int x, int y, uint32_t v) {
  do {
    x -= 6;
    const char c[2] = {(char)('0' + v % 10), 0};
    drawText(x, y, c);
    v /= 10;
  } while (v);
}

void counters() {
#ifdef ADDON_PROFILES
  const int count = TIP_COUNT;
#else
  const int count = 1;
#endif
  int w = selectedTip();
  countersStep();
  release();
  for (;;) {
    clear();
    for (int i = 0; i < count; i++) {
      const int      y = 8 * i;
      const uint32_t m = state.s[i] / 60, wh = state.j[i] / 360; // 0.1 Wh
      if (count > 1) {
        number(drawText(0, y, i == selectedTip() ? "*G" : " G"), y, i + 1);
      }
      rightAligned(52, y, m / 60);
      drawText(52, y, m % 60 < 10 ? "h0" : "h");
      rightAligned(70, y, m % 60);
      rightAligned(104, y, wh / 10);
      drawText(104, y, ".");
      rightAligned(116, y, wh % 10);
      drawText(116, y, "Wh");
    }
    if (count > 1) {
      invert(0, 8 * w, 128, 8);
    } else {
      drawText(0, 16, TR("trzymaj +: zeruj", "hold +: reset"));
    }
    frame(40);
    if (k.done || k.click == BOTH || idleTime() > 120000) {
      return;
    }
    if (k.click == MINUS) {
      w = (w + 1) % count;
    }
    if (k.hold == PLUS && k.first) {
      if (ask(TR("Wyzerować licznik?", "Reset the counter?"), count > 1 ? TR("Czas i energia grota.", "Time and energy.") : TR("Czas i energia.", "Time and energy."),
              TR("+ tak   - nie", "+ yes   - no"))) {
        state.s[w] = state.j[w] = 0;
        save(true);
      }
      release();
    }
  }
}
#endif
