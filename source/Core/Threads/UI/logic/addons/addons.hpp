// Add-ons for IronOS on the Sequre S99: games, dice, cheat sheet, memory viewer, USB.
// They run in the GUI thread and block it while they are open. The heater is cut off then (heaterBlocked in BSP.cpp).
#pragma once
#include <stdint.h>

#ifndef ADDONS_DATE_NR
#define ADDONS_DATE_NR 20261225 // build date: About screen and the PC page
#endif

// Texts on the screen: Polish in the firmware built with lang=PL, English in all others
#ifdef ADDONS_PL
#define TR(pl, en) pl
#else
#define TR(pl, en) en
#endif

// ---- screen ----
// x goes right, y goes down. Upright (rotation 1 or 2) the screen is 32 x 128.
extern uint8_t rotation; // 0 landscape, 1 upright, 2 upright and upside down
void           clear();
void           pix(int x, int y, bool on = true);
void           rect(int x, int y, int w, int h, bool on = true);
void           box(int x, int y, int w, int h);
void           invert(int x, int y, int w, int h);
int            drawText(int x, int y, const char *s, int scale = 1); // 6x8 font, UTF-8; returns x after the last character
int            textRight(int x, int y, const char *s);               // right aligned: ends at x
void           textCentred(int y, const char *s, int scale = 1);
int            number(int x, int y, int v, int scale = 1);
int            textLength(const char *s);                                                       // in characters
void           sprite(int x, int y, const uint32_t *rows, int w, int h, bool mirrored = false); // row: the highest used bit is on the left

// ---- buttons and time ----
enum : uint8_t { PLUS = 1, MINUS = 2, BOTH = 3 };
struct Buttons {
  uint8_t state;   // what is down now
  uint8_t pressed; // pressed in this frame (edge)
  uint8_t click;   // short press, reported on release
  uint8_t hold;    // long press: first after 0.35 s, then repeating
  bool    first;   // first report of this long press
  bool    done;    // both held for 0.6 s
};
extern Buttons k;
extern bool    bothNoExit; // 1: holding both belongs to the game and does not quit
// Sends the screen, waits for the end of the frame and reads the buttons.
void     frame(uint32_t ms);
void     release();               // waits until the buttons are released and forgets the presses
uint32_t now();                   // ms
uint32_t idleTime();              // ms since the last button
uint32_t randomBelow(uint32_t n); // 0..n-1
// List: - next item, + select, both back. Returns the index or -1.
int  listMenu(const char *const *items, int count, int &selected);
bool gameInfo(const char *title, const char *line1, const char *line2, const char *line3); // 0 = exit
bool gameOver(const char *text, int score, int &record);                                   // 1 = play again
bool startUpright(const char *const *rows16, uint8_t &page);                               // start screen of an upright game, selects the side; 0 = exit

// ---- sound (sound.cpp) ----
void     sound(uint32_t hz100, uint32_t ms, bool loud = false); // plays in the background and stops by itself; hz100 = frequency * 100
void     soundOff();
uint32_t noteFrequency(int midi);        // * 100, for MIDI notes up to 107
void     beep(uint32_t hz, uint32_t ms); // game effect, silent when the buzzer is off
struct Note {
  int8_t  tone; // semitones from the key note of the tune, 127 = rest
  uint8_t len;
};
extern bool       musicOn;                                                // music in games
void              music(const Note *n, int count, int tone, uint32_t ms); // looping background tune; nullptr = stop. frame() plays it
void              musicStep();
extern const Note korobeiniki[], gallop[], kitten[];
extern const int  korobeinikiCount, gallopCount, kittenCount;

// ---- screens ----
void           addons();  // main menu of the add-ons
void           restart(); // waits until the buttons are released
void           tips();
void           calibration();
void           greeting();
void           pong();
void           arkanoid();
void           tetris();
void           racing();
void           wolf();
void           snake();
void           doom();
void           timetable();
void           dice();
void           cheatSheet();
void           periodicTable();
void           calculator();
void           memoryViewer();
void           usbMode();
void           tunesMenu();
void           counters();
extern uint8_t scratch[2048]; // shared working memory of the add-on that is open
void           pagesSave(uint32_t address, uint32_t pages, const uint8_t *d, uint32_t n);
bool           pageAppend(uint32_t address, const uint8_t *d, uint32_t n);   // without erasing; true = the flash holds what it should
bool           ask(const char *line1, const char *line2, const char *line3); // a question, true = plus
// ---- tips (tips.cpp) ----
// Resistance, temperature and number of the selected tip are IronOS settings. Here are the other tips and the calibration of all of them.
#define TIPS_ADDRESS 0x0801E800u
#define TIP_COUNT    4
#define POINT_COUNT  4
#define CORR_MIN     -20 // only a small correction down: a badly placed thermometer reads low, and then the tip would run hotter
#define CORR_MAX     60
struct TipRecord {
  uint16_t temp; // always degrees C
  uint8_t  typ;  // tipType_t
  uint8_t  reserved;
  int8_t   corr[POINT_COUNT]; // thermometer minus iron at the calibration points
};
struct TipPage {
  uint32_t  magic;
  TipRecord g[TIP_COUNT];
  uint32_t  crc; // of everything above
};
#ifdef ADDONS_TIPS
int  selectedTip(); // 0..TIP_COUNT - 1
void tipsStart();
void tipsErase(); // together with the IronOS factory reset
bool tipsValid(const TipPage &x);
void tipsRestore(const TipPage &x);
void tipLabelHome();
void tipLabelSoldering();
void tipWatchResistance(); // restart after a change of resistance: the charger has to negotiate the voltage again
#else
inline int selectedTip() { return 0; }
#endif
// ---- heating time and energy counters (counters.cpp) ----
#define COUNTERS_ADDRESS 0x0801E000u // 2 pages
struct Counters {
  uint32_t idx;          // keeps growing, the highest one is valid
  uint32_t s[TIP_COUNT]; // seconds of heating
  uint32_t j[TIP_COUNT]; // joules
  uint32_t crc;          // of everything above
};
#ifdef ADDON_COUNTERS
void countersPower(uint32_t x10W); // from the PID thread
void countersStep();               // from the home, soldering and sleep screens
bool countersRestore(const uint8_t *d, uint32_t n);
#else
inline void countersPower(uint32_t) {}
inline void countersStep() {}
#endif
// ---- graph while heating (graph.cpp) ----
#ifdef ADDON_GRAPH
bool graphDraw();
void graphToggle();
void graphClear();
#else
inline void graphClear() {}
#endif
// ---- own tunes (tunes.cpp) ----
// Header and data: u8 count, then each tune: title ending with 0, u16 quarter notes per minute, u16 number of notes, notes {u8 MIDI or 0 = rest, u8 length in 1/64}
#define TUNES_ADDRESS 0x0801D800u // 2 pages
#define TUNES_SIZE    2048u
#define TUNES_MAX     16
#ifdef ADDON_OWNTUNES
bool tunesSave(const uint8_t *headerAndData, uint32_t n);
#endif
// ---- timetable and time (timetable.cpp) ----
// Pages 0801EC00 and 0801F000: header and UTF-8 text. \f separates days, \n lines, the first line of a day is its name.
#define TIMETABLE_ADDRESS 0x0801EC00u
#define TIMETABLE_SIZE    2048u
#ifdef ADDON_BACKUP
bool backupRestore(const uint8_t *d, uint32_t n); // backup.cpp: settings and tips from the page
#endif
#ifdef ADDON_TIMETABLE
bool     timetableSave(const uint8_t *headerAndText, uint32_t n); // checks the CRC and writes only these two pages
void     timeSet(uint32_t seconds);                               // local time, seconds since 1970-01-01
uint32_t timeNow();                                               // 0 = unknown
void     timeBeforeRestart();                                     // keeps the time in the BKP registers, which survive a restart
void     timeAfterStart();
#else
inline bool timetableSave(const uint8_t *, uint32_t) { return false; }
inline void timeSet(uint32_t) {}
inline void timeBeforeRestart() {}
#endif
// ---- optional DS3231 clock on the display bus (rtc.cpp) ----
#ifdef ADDON_RTC
bool     rtcFound(); // found at the last read
uint32_t rtcRead();  // 0 = missing or not set
bool     rtcWrite(uint32_t seconds);
#else
inline bool     rtcFound() { return false; }
inline uint32_t rtcRead() { return 0; }
inline bool     rtcWrite(uint32_t) { return false; }
#endif
extern "C" {
extern volatile bool heaterBlocked;
bool                 soundInterrupt(void); // from TIM3_IRQHandler; 1 = handled
void                 usbInterrupt(void);
uint32_t             crcAdd(uint32_t c, const uint8_t *p, uint32_t n);
}
