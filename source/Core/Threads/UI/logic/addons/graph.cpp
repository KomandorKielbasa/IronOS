// Graph of the last 32 s of heating: temperature (line), set point (dots) and power (bars at the bottom).
// Holding both buttons while heating switches it. The history is also collected behind the ordinary screen.
#include "configuration.h"
#ifdef ADDON_GRAPH
#include "Settings.h"
#include "TipThermoModel.h"
#include "addons.hpp"
#include "main.hpp"
#include "portions.hpp"
#include "power.hpp"
#include <string.h>

#define COUNT 128
#define EVERY 250 // ms

// Buffer shared with the add-ons: while they are open the heater is off, and graphClear() starts a new history
struct History {
  int16_t temp[COUNT];
  uint8_t power[COUNT]; // W
};
static_assert(sizeof(History) <= sizeof(scratch));
static History &h = *(History *)scratch;
static uint8_t  samplePos, count; // position: next sample
static uint32_t when;
static bool     visible;

void graphClear() { count = 0; }
void graphToggle() { visible = !visible; }

static int st(int c) { return getSettingValue(SettingsOptions::TemperatureInF) ? TipThermoModel::convertCtoF(c) : c; }

bool graphDraw() { // true = drawn, the ordinary screen is not needed
  const int t = TipThermoModel::getTipInC(), w = (x10WattHistory.average() + 5) / 10;
  if (!count || now() - when > COUNT * EVERY) { // also after setting the temperature for longer than the whole graph
    count = 0;
    when  = now() - EVERY;
  }
  while (now() - when >= EVERY) {
    when += EVERY;
    h.temp[samplePos]  = t;
    h.power[samplePos] = w > 255 ? 255 : w;
    samplePos          = (samplePos + 1) % COUNT;
    count += count < COUNT;
  }
  if (!visible) {
    return false;
  }
  const int target = currentTempTargetDegC;
  int       min = target, max = target, maxPower = 20;
  for (int i = 0; i < count; i++) {
    const int p = (samplePos - 1 - i) & (COUNT - 1);
    min         = h.temp[p] < min ? h.temp[p] : min;
    max         = h.temp[p] > max ? h.temp[p] : max;
    maxPower    = h.power[p] > maxPower ? h.power[p] : maxPower;
  }
  if (max - min < 14) { // 1 pixel is at least 1 degree, otherwise the noise would look like swings
    max = (max + min) / 2 + 7;
    min = max - 14;
  }
  auto y   = [&](int c) { return 23 - ((c - min) * 14 + (max - min) / 2) / (max - min); };
  rotation = 0;
  clear();
  int x = drawText(number(0, 0, st(t)), 0, "/");
  drawText(number(x, 0, st(target)), 0, getSettingValue(SettingsOptions::TemperatureInF) ? "°F" : "°C");
#ifdef ADDON_TRUETEMP
  if (tipNeedsRest() && readingExcess() > 30) { // how much too high the reading was right after the pulse: poor contact of the tip?
    number(drawText(w > 99 ? 72 : 78, 0, "+"), 0, readingExcess());
  } else
#endif
  {
#ifdef ADDON_PROFILES
    number(drawText(72, 0, "G"), 0, selectedTip() + 1);
#endif
  }
  drawText(number(w > 99 ? 104 : w > 9 ? 110 : 116, 0, w), 0, "W");
  for (int i = 0; i < COUNT; i += 4) {
    pix(i, y(target));
  }
  int prev = y(t);
  for (int i = 0; i < count; i++) {
    const int p = (samplePos - 1 - i) & (COUNT - 1), a = y(h.temp[p]), d = h.power[p] * 7 / maxPower;
    x = COUNT - 1 - i;
    rect(x, a < prev ? a : prev, 1, (a < prev ? prev - a : a - prev) + 1);
    rect(x, 32 - d, 1, d);
    prev = a;
  }
  return true;
}
#endif
