// Tips: up to 4 profiles (resistance, temperature, calibration) and the calibration with a tip thermometer.
// The selected profile, its resistance and temperature are ordinary IronOS settings (TipProfile, SolderingTipType, SolderingTemp), so they are saved together.
// The page at TIPS_ADDRESS keeps the calibration of all tips, and the resistance and temperature of those that are not selected.
// A damaged or erased page = stock 5.5 ohm tip, 320 °C, no correction.
#include "configuration.h"
#ifdef ADDONS_TIPS
#include "BSP.h"
#include "Settings.h"
#include "TipThermoModel.h"
#include "Translation.h"
#include "addons.hpp"
#include "main.hpp"
#include "ui_drawing.hpp"
#include <string.h>

#define MAGIC 0x31544F47u // "GOT1"

extern uint8_t heaterThermalRunawayCounter;

static TipPage       tipData;
static volatile bool measured; // 1 = temperature without the correction
static uint8_t       resistanceAtStart;

static uint32_t checksum(const TipPage &x) { return ~crcAdd(~0u, (const uint8_t *)&x, offsetof(TipPage, crc)); }

int selectedTip() {
#ifdef ADDON_PROFILES
  return getSettingValue(SettingsOptions::TipProfile);
#else
  return 0;
#endif
}

// ================= calibration =================
static const int16_t point[POINT_COUNT] = {200, 280, 350, 400};

// Allowed correction at point i, depends on the previous one: the corrected temperature always rises by at least half a degree per degree
static void range(const int8_t *corr, int i, int &from, int &upTo) {
  from = CORR_MIN;
  upTo = CORR_MAX;
  if (i) {
    const int half = (point[i] - point[i - 1]) / 2;
    from           = corr[i - 1] - half > from ? corr[i - 1] - half : from;
    upTo           = corr[i - 1] + half < upTo ? corr[i - 1] + half : upTo;
  }
}

bool tipsValid(const TipPage &x) {
  if (x.magic != MAGIC || x.crc != checksum(x)) {
    return false;
  }
  for (const TipRecord &g : x.g) {
    if (g.temp < MIN_TEMP_C || g.temp > MAX_TEMP_C || g.typ >= tipType_t::TIP_TYPE_MAX) {
      return false;
    }
    for (int i = 0; i < POINT_COUNT; i++) {
      int from, upTo;
      range(g.corr, i, from, upTo);
      if (g.corr[i] < from || g.corr[i] > upTo) {
        return false;
      }
    }
  }
  return true;
}

static void stockTips() {
  memset(&tipData, 0, sizeof tipData);
  tipData.magic = MAGIC;
  for (TipRecord &g : tipData.g) {
    g.temp = SOLDERING_TEMP;
  }
}

void tipsStart() {
  memcpy(&tipData, (const void *)TIPS_ADDRESS, sizeof tipData);
  if (!tipsValid(tipData)) {
    stockTips();
  }
  resistanceAtStart = getTipResistanceX10();
}

static void save() {
  tipData.crc = checksum(tipData);
  if (memcmp((const void *)TIPS_ADDRESS, &tipData, sizeof tipData)) {
    pagesSave(TIPS_ADDRESS, 1, (const uint8_t *)&tipData, sizeof tipData);
  }
}

void tipsErase() {
  stockTips();
  save();
}

void tipsRestore(const TipPage &x) {
  tipData = x;
  save();
}

#ifdef ADDON_CALIBRATION
// From 25 °C to the first point the correction grows from zero, after the last one it is constant
TemperatureType_t tipCalibration(TemperatureType_t t) {
  if (measured || t <= 25) {
    return t;
  }
  const int8_t *corr = tipData.g[selectedTip()].corr;
  if (t < point[0]) {
    return t + corr[0] * (t - 25) / (point[0] - 25);
  }
  for (int i = 1; i < POINT_COUNT; i++) {
    if (t < point[i]) {
      return t + corr[i - 1] + (corr[i] - corr[i - 1]) * (t - point[i - 1]) / (point[i] - point[i - 1]);
    }
  }
  return t + corr[POINT_COUNT - 1];
}

static int tipNr(int x, int y) { // "G2 " before the resistance, only with profiles
#ifdef ADDON_PROFILES
  x = number(drawText(x, y, "G"), y, selectedTip() + 1);
#endif
  return x;
}

static const char *measure(int8_t *corr) { // nullptr = done, otherwise the reason of the abort
  const bool blank = !(corr[0] | corr[1] | corr[2] | corr[3]);
  for (int i = 0; i < POINT_COUNT; i++) {
    int from, upTo;
    range(corr, i, from, upTo);
    int w                = blank && i ? corr[i - 1] : corr[i]; // the first calibration suggests the correction of the previous point
    w                    = w < from ? from : w > upTo ? upTo : w;
    uint32_t steadySince = now();
    int      average     = 0; // * 256
    release();
    for (;;) {
      currentTempTargetDegC = point[i];
      const int t           = TipThermoModel::getTipInC();
      average += (t * 256 - average) / 32; // over about a second
      if (t < point[i] - 6 || t > point[i] + 6) {
        steadySince = now();
      }
      const bool complete = now() - steadySince > 8000; // the end of the tip needs time to warm up as well
      clear();
      drawText(number(drawText(number(drawText(0, 0, TR("Punkt ", "Point ")), 0, i + 1), 0, "/4  "), 0, point[i]), 0, "°C");
      invert(0, 0, 128, 8);
      drawText(drawText(number(drawText(0, 8, TR("Grot: ", "Tip:  ")), 8, t), 8, "°C "), 8, complete ? TR("MIERZ", "MEASURE") : TR("czekaj", "wait"));
      drawText(number(drawText(0, 16, TR("Termometr: ", "Thermom.:  ")), 16, point[i] + w), 16, "°C");
      drawText(0, 24, complete ? TR("+/- wpisz, oba dalej", "+/- set, both next") : TR("trzymaj oba: przerwij", "hold both: abort"));
      frame(40);
      if (heaterThermalRunawayCounter > 8) {
        heaterThermalRunawayCounter = 0;
        return TR("Alarm grzałki", "Heater alarm");
      }
      if (isTipDisconnected()) {
        return TR("Brak grota", "No tip");
      }
#ifdef POW_DC
      if (checkForUnderVoltage()) {
        return TR("Za niskie napięcie", "Voltage too low");
      }
#endif
      if (k.done || idleTime() > 180000) {
        return TR("Przerwane", "Aborted");
      }
      const int step = k.click ? 1 : k.hold ? 2 : 0;
      switch (k.click | k.hold) {
      case PLUS:
        w = w + step > upTo ? upTo : w + step;
        break;
      case MINUS:
        w = w - step < from ? from : w - step;
        break;
      default:
        break;
      }
      if (k.click == BOTH && complete) {
        break;
      }
    }
    // The tip can sit a few degrees off the point, what counts is the difference to what it really showed
    w += point[i] - (average + 128) / 256;
    corr[i] = w < from ? from : w > upTo ? upTo : w;
  }
  return nullptr;
}

void calibration() {
  TipRecord &g = tipData.g[selectedTip()];
  for (;;) {
    release();
    do {
      clear();
      tipNr(drawText(0, 0, TR("Kalibracja ", "Calibration ")), 0);
      invert(0, 0, 128, 8);
      for (int i = 0; i < POINT_COUNT; i++) {
        number(2 + 32 * i, 8, point[i]);
        const int x = g.corr[i] > 0 ? drawText(2 + 32 * i, 16, "+") : 2 + 32 * i;
        number(x, 16, g.corr[i]);
      }
      drawText(0, 24, TR("+ mierz   - skasuj", "+ measure   - clear"));
      frame(40);
      if (k.done || k.click == BOTH || idleTime() > 120000) {
        return;
      }
    } while (!k.click);
    if (k.click == MINUS) {
      if (ask(TR("Skasować kalibrację?", "Clear calibration?"), TR("Grot bez korekty.", "No correction then."), TR("+ tak   - nie", "+ yes   - no"))) {
        memset(g.corr, 0, sizeof g.corr);
        save();
      }
      continue;
    }
    if (!ask(TR("GROT BĘDZIE GORĄCY", "THE TIP WILL BE HOT"), TR("Do 400°C. Termometr?", "Up to 400°C. Ready?"), TR("+ grzej   - wróć", "+ heat   - back"))) {
      continue;
    }
    int8_t fresh[POINT_COUNT];
    memcpy(fresh, g.corr, sizeof fresh);
    measured           = true;
    heaterBlocked      = false;
    const char *reason = measure(fresh);
    // Order: stop heating first, only then change the temperature scale
    currentTempTargetDegC = 0;
    heaterBlocked         = true;
    measured              = false;
    lastButtonTime        = now();
    if (reason) {
      ask(reason, TR("Kalibracja bez zmian", "Calibration unchanged"), TR("klawisz: dalej", "any button: next"));
    } else if (ask(TR("Zapisać kalibrację?", "Save calibration?"), TR("Grzałka wyłączona.", "The heater is off."), TR("+ tak   - nie", "+ yes   - no"))) {
      memcpy(g.corr, fresh, sizeof fresh);
      save();
    }
  }
}
#endif

// ================= profiles =================
#ifdef ADDON_PROFILES
static int resistance(int x, int y, int typ) { return drawText(x, y, typ == tipType_t::C245_2_5_OHM ? "2.5Ω" : "5.5Ω"); }

static int tempC() {
  const int t = getSettingValue(SettingsOptions::SolderingTemp);
  return getSettingValue(SettingsOptions::TemperatureInF) ? TipThermoModel::convertFtoC(t) : t;
}

static bool question(int n, int typ) {
  clear();
  drawText(resistance(drawText(number(drawText(0, 0, TR("Grot ", "Tip ")), 0, n + 1), 0, ": "), 0, typ), 0, "?");
  invert(0, 0, 128, 8);
  drawText(0, 8, TR("Włóż właśnie taki.", "Insert this one now."));
  drawText(0, 16, TR("Potem będzie restart.", "Then it will restart."));
  drawText(0, 24, TR("+ tak   - nie", "+ yes   - no"));
  release();
  do {
    frame(40);
  } while (!k.click && !k.done && idleTime() < 60000);
  return k.click == PLUS;
}

// The heater is off here: addons() keeps heaterBlocked set
void tips() {
  int w = selectedTip();
  release();
  for (;;) {
    const int cur       = selectedTip();
    tipData.g[cur].typ  = getSettingValue(SettingsOptions::SolderingTipType); // may have changed in the IronOS settings
    const int temp      = tempC();
    tipData.g[cur].temp = temp < MIN_TEMP_C ? MIN_TEMP_C : temp > MAX_TEMP_C ? MAX_TEMP_C : temp;
    clear();
    for (int i = 0; i < TIP_COUNT; i++) {
      const TipRecord &g = tipData.g[i];
      number(drawText(2, i * 8, i == cur ? "*G" : " G"), i * 8, i + 1);
      resistance(26, i * 8, g.typ);
      drawText(number(56, i * 8, g.temp), i * 8, "°C");
#ifdef ADDON_CALIBRATION
      if (g.corr[0] | g.corr[1] | g.corr[2] | g.corr[3]) {
        drawText(92, i * 8, TR("kal.", "cal."));
      }
#endif
    }
    invert(0, w * 8, 122, 8);
    frame(40);
    if (k.done || k.click == BOTH || idleTime() > 120000) {
      return;
    }
    if (k.click == MINUS) {
      w = (w + 1) % TIP_COUNT;
    }
    int typ = tipData.g[w].typ;
    if (k.hold == PLUS && k.first) { // other resistance in this profile, selected or not
      typ = (typ + 1) % tipType_t::TIP_TYPE_MAX;
      if (w != cur) {
        tipData.g[w].typ = typ;
        save();
        continue;
      }
    } else if (k.click != PLUS || w == cur) {
      continue;
    }
    const bool newResistance = typ != tipData.g[cur].typ;
    if (newResistance && !question(w, typ)) {
      release();
      continue;
    }
    // The tip page first: if the power fails halfway, the settings still describe the previous tip
    tipData.g[w].typ = typ;
    save();
    const int t = tipData.g[w].temp;
    setSettingValue(SettingsOptions::TipProfile, w);
    setSettingValue(SettingsOptions::SolderingTipType, typ);
    setSettingValue(SettingsOptions::SolderingTemp, getSettingValue(SettingsOptions::TemperatureInF) ? TipThermoModel::convertCtoF(t) : t);
    saveSettings();
    if (newResistance) {
      restart();
    }
  }
}

void tipWatchResistance() {
  if (getTipResistanceX10() != resistanceAtStart) {
    rotation = 0;
    restart();
  }
}

// IronOS has left and right handed screens, the label goes to a free spot of each
void tipLabelHome() {
  const bool left = OLED::getRotation();
  if (!getSettingValue(SettingsOptions::DetailedIDLE)) {
    const int x = left ? 0 : 104;
    resistance(x, 0, getSettingValue(SettingsOptions::SolderingTipType));
    number(drawText(x + 6, 24, "G"), 24, selectedTip() + 1);
  } else if (!isTipDisconnected()) {
    number(drawText(left ? 0 : 60, 24, TR("Grot ", "Tip ")), 24, selectedTip() + 1);
  }
}

void tipLabelSoldering() {
  const bool left = OLED::getRotation();
  if (getSettingValue(SettingsOptions::DetailedSoldering)) {
    number(drawText(left ? 114 : 46, 0, "G"), 0, selectedTip() + 1);
  } else {
    resistance(number(drawText(left ? 8 : 70, 24, "G"), 24, selectedTip() + 1) + 6, 24, getSettingValue(SettingsOptions::SolderingTipType));
  }
}
#endif
#endif
