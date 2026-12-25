// Controller for tips of about 5.5 ohm: heats in portions and reads the temperature only after the reading has settled.
// Measured on an iron: after each heater pulse the reading is 40 - 300 °C too high (depends on how the tip sits) and decays with a time constant of about 0.2 s.
// The ordinary PID then saw an overheated tip and held it up to 50 - 100 °C below the set point.
#include "configuration.h"
#ifdef ADDON_TRUETEMP
#include "BSP.h"
#include "portions.hpp"

#define CYCLE_MS       59   // TIM2 period with the measuring gap
#define PER_DEGREE     500  // mJ per missing 1 °C, what the lightest tip needs
#define PER_DEGREE_MAX 1000 // the most that the warm-up may teach; must not overdo it when a large mass is heated
#define PORTION_MAX    42   // cycles, about 2.5 s
#define HOLD_MAX       360  // x10 W

static int32_t  hold; // holding power, x10 W
static int32_t  lastTarget;
static int32_t  average; // x10 W, power spread over the portion and the rest after it
static int32_t  perDegree = PER_DEGREE;
static int32_t  portionTemp, energy; // last portion of the warm-up: temperature before it, and mJ
static uint16_t sincePortion;        // cycles since the start of the last portion
static uint8_t  remaining;

int32_t portionsAverage() { return average; }

int32_t portions(int32_t target, int32_t temp, bool settled, int32_t power) {
  if (target != lastTarget) {
    if (target < lastTarget) {
      remaining = 0;
    }
    lastTarget   = target;
    hold         = target > 30 ? (target - 30) / 4 : 0;
    sincePortion = 0;
    energy       = 0;
    perDegree    = PER_DEGREE;
  }
  if (target <= 0 || power <= 0) {
    remaining = 0;
    average   = 0;
    return 0;
  }
  if (sincePortion < 1000) {
    sincePortion++;
  }
  if (remaining) {
    remaining--;
    return power;
  }
  if (!settled) {
    return 0;
  }
  const int32_t error = target - temp;
  const int32_t cycle = power * 48 / 10 + 1; // mJ delivered in one cycle
  const int32_t loss  = hold * sincePortion * CYCLE_MS / 10;
  if (energy > 20000) { // a large portion shows how much energy this tip really takes
    const int32_t rise = temp - portionTemp;
    perDegree          = rise > 10 ? (energy - loss) * 9 / 10 / rise : PER_DEGREE_MAX;
    perDegree          = perDegree < PER_DEGREE ? PER_DEGREE : perDegree > PER_DEGREE_MAX ? PER_DEGREE_MAX : perDegree;
    energy             = 0;
  }
  const int32_t needed = loss + error * perDegree;
  if (error < 0) {
    average = 0;
  }
  if (needed < cycle) {
    return 0;
  }
  int32_t count = (needed + cycle / 2) / cycle;
  count         = count > PORTION_MAX ? PORTION_MAX : count;
  if (error > -30 && error < 30) {
    hold += error / 2 + 2 * ((error > 0) - (error < 0));
    hold = hold < 0 ? 0 : hold > HOLD_MAX ? HOLD_MAX : hold;
  }
  average      = count * cycle * 10 / ((count + 10) * CYCLE_MS);
  energy       = error > 60 ? count * cycle : 0;
  portionTemp  = temp;
  sincePortion = 0;
  remaining    = count - 1;
  return power;
}
#endif
