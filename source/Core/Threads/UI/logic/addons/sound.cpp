// Background sound (TIM3, buzzer on PB12) and music in games.
#include "configuration.h"
#ifdef ADDONS
#include "BSP.h"
#include "Pins.h"
#include "Settings.h"
#include "addons.hpp"
#include "cmsis_os.h"
#include "font_data.h"
#include "stm32f1xx_hal.h"

#define TIMER_HZ 8000000u // TIM3 without prescaler: 125 ns
#define LOUD_HZ  4500u    // Hz: the buzzer is loudest around 4 kHz, so the period of a note is filled with short pulses

static volatile bool     isPlaying;
static volatile uint32_t periods; // periods of the note left
static uint32_t          halfPulse, rest;
static uint8_t           phase, phases;
static bool              effect;

// Each interrupt sets the pin and the length of the next section. The timer measures the sections, so the pitch does not depend on the program.
bool soundInterrupt(void) {
  if (!isPlaying) {
    return false;
  }
  TIM3->SR = ~TIM_SR_UIF;
  if (phase == 0 && periods == 0) {
    soundOff();
    return true;
  }
  BUZZER_GPIO_Port->BSRR = (phase & 1) ? (uint32_t)BUZZER_Pin << 16 : BUZZER_Pin;
  if (++phase == phases) {
    phase = 0;
    periods--;
    TIM3->ARR = rest - 1;
  } else {
    TIM3->ARR = halfPulse - 1;
  }
  return true;
}

void soundOff() {
  if (!isPlaying) {
    return;
  }
  TIM3->CR1 &= ~TIM_CR1_CEN;
  TIM3->DIER &= ~TIM_DIER_UIE;
  isPlaying              = false;
  BUZZER_GPIO_Port->BSRR = (uint32_t)BUZZER_Pin << 16;
  TIM3->PSC              = 7; // as in MX_TIM3_Init, for the ordinary IronOS beeps
  TIM3->ARR              = 1000000u / (2 * BUZZER_FREQ_HZ) - 1;
  TIM3->EGR              = TIM_EGR_UG;
  TIM3->SR               = 0;
  NVIC_ClearPendingIRQ(TIM3_IRQn);
  NVIC_SetPriority(TIM3_IRQn, 14);
}

void sound(uint32_t hz100, uint32_t ms, bool loud) {
  soundOff();
  setBuzzer(false);
  effect                = false;
  const uint32_t period = (TIMER_HZ * 100u + hz100 / 2) / hz100;
  uint32_t       n      = 1;
  halfPulse             = period / 2;
  if (loud) {
    halfPulse = TIMER_HZ / 2 / LOUD_HZ; // half a pulse; as many whole pulses as fit in the period of the note
    n         = (period + halfPulse) / (2 * halfPulse);
    if ((2 * n - 1) * halfPulse + 320 > period) {
      n--; // leaves a gap of at least 40 us before the next period
    }
  }
  rest      = period - (2 * n - 1) * halfPulse;
  phases    = 2 * n;
  phase     = 0;
  periods   = ms * (TIMER_HZ / 1000) / period;
  TIM3->CR1 = 0;
  TIM3->PSC = 0;
  TIM3->ARR = 799;
  TIM3->EGR = TIM_EGR_UG;
  TIM3->SR  = 0;
  isPlaying = true;
  NVIC_SetPriority(TIM3_IRQn, 1); // above FreeRTOS: no jitter in the tone; the interrupt uses no system calls
  TIM3->DIER = TIM_DIER_UIE;
  TIM3->CR1  = TIM_CR1_CEN;
}

void beep(uint32_t hz, uint32_t ms) {
  if (getSettingValue(SettingsOptions::BuzzerEnabled)) {
    sound(hz * 100, ms);
    effect = true;
  }
}

// semitones from the "do" of the tune; _ = octave down, 1 = octave up
enum { DO_ = -12, SOL_ = -5, SI_ = -1, DO = 0, RE = 2, MI = 4, FA = 5, SOL = 7, LA = 9, SI = 11, DO1 = 12, RE1 = 14, MI1 = 16, FA1 = 17, REST = 127 };
// clang-format off
// Music in games: folk tunes and Rossini, length in eighths (gallop: in sixteenths)
const Note korobeiniki[] = {   // "do" = A
  {7,2},{2,1},{3,1},{5,2},{3,1},{2,1}, {0,2},{0,1},{3,1},{7,2},{5,1},{3,1}, {2,3},{3,1},{5,2},{7,2}, {3,2},{0,2},{0,2},{REST,2},
  {REST,1},{5,2},{8,1},{12,2},{10,1},{8,1}, {7,3},{3,1},{7,2},{5,1},{3,1}, {2,2},{2,1},{3,1},{5,2},{7,2}, {3,2},{0,2},{0,2},{REST,2},
};
const Note gallop[] = {
  {SOL_,1},{SOL_,1},{SOL_,2},{SOL_,1},{SOL_,1},{SOL_,2}, {SOL_,1},{SOL_,1},{DO,2},{RE,2},{MI,2},
  {SOL_,1},{SOL_,1},{SOL_,2},{SOL_,1},{SOL_,1},{DO,2}, {MI,1},{MI,1},{RE,2},{SI_,2},{SOL_,2},
  {SOL_,1},{SOL_,1},{SOL_,2},{SOL_,1},{SOL_,1},{SOL_,2}, {SOL_,1},{SOL_,1},{DO,2},{RE,2},{MI,2},
  {DO,1},{MI,1},{SOL,4},{FA,1},{MI,1}, {RE,1},{DO,2},{REST,1},{MI,2},{DO,2},
};
const Note kitten[] = {
  {SOL,2},{MI,2},{MI,2}, {FA,2},{RE,2},{RE,2}, {DO,1},{MI,1},{SOL,4}, {SOL,2},{MI,2},{MI,2}, {FA,2},{RE,2},{RE,2}, {DO,1},{MI,1},{DO,4},
};
const int korobeinikiCount = sizeof(korobeiniki) / sizeof(Note), gallopCount = sizeof(gallop) / sizeof(Note), kittenCount = sizeof(kitten) / sizeof(Note);

// frequency * 100 for MIDI 96 (C7) .. 107 (B7), lower octaves by division
static const uint32_t octave[12] = { 209300, 221746, 234932, 248902, 263702, 279383, 295996, 313596, 332244, 352000, 372931, 395107 };
// clang-format on

uint32_t noteFrequency(int midi) { return octave[midi % 12] >> (8 - midi / 12); }

// ---- background music ----
bool               musicOn = true;
static const Note *mNotes;
static int         mCount, mTone, mIndex;
static uint32_t    mMs, mNext;

void music(const Note *n, int count, int tone, uint32_t ms) {
  mNotes = musicOn ? n : nullptr;
  mCount = count;
  mTone  = tone;
  mMs    = ms;
  mIndex = 0;
  mNext  = now();
}

void musicStep() {
  if (!mNotes || (int32_t)(now() - mNext) < 0) {
    return;
  }
  const Note     n  = mNotes[mIndex];
  const uint32_t ms = n.len * mMs;
  if (n.tone != REST && !(isPlaying && effect)) { // a running effect goes first
    sound(noteFrequency(mTone + n.tone), ms - ms / 6);
  }
  mIndex = (mIndex + 1) % mCount;
  mNext += ms;
  if ((int32_t)(now() - mNext) > 500) { // do not catch up after a pause
    mNext = now();
  }
}
#endif
