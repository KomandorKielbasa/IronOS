// Well known tunes with joking titles. All of them are in the public domain, transcribed by ourselves, single voice.
// With the option owntunes the list ends with tunes uploaded from the PC page, the format is described in addons.hpp.
// Each plays for about 5-20 seconds, any button stops it. The heater is off, as in every add-on.
#include "configuration.h"
#ifdef ADDON_TUNES
#include "Buttons.hpp"
#include "addons.hpp"
#include <string.h>

// clang-format off
// {tone, length}: tone in semitones from the base of the tune, P = rest
enum : int8_t { P = 127 };

// Beethoven, Symphony No. 9. Base C, unit: eighth
static const Note ode[] = {
  {4,2},{4,2},{5,2},{7,2}, {7,2},{5,2},{4,2},{2,2}, {0,2},{0,2},{2,2},{4,2}, {4,3},{2,1},{2,4},
  {4,2},{4,2},{5,2},{7,2}, {7,2},{5,2},{4,2},{2,2}, {0,2},{0,2},{2,2},{4,2}, {2,3},{0,1},{0,4},
};
// Chopin, Sonata in B flat minor op. 35, funeral march. Base B flat, unit: sixteenth
static const Note funeralMarch[] = {
  {0,4},{0,3},{0,1},{0,8}, {0,4},{0,3},{0,1},{0,4}, {3,3},{2,1}, {2,3},{0,1},{0,3},{0,1},{0,8},
};
// Bach (attributed), Toccata in D minor BWV 565. Base D, unit: thirty-second
static const Note toccata[] = {
  {19,1},{17,1},{19,12},{P,2}, {17,1},{15,1},{14,1},{12,1},{11,2},{12,12},{P,8},
  {7,1},{5,1},{7,12},{P,2}, {2,2},{3,2},{-1,2},{0,12},{P,8},
  {-5,1},{-7,1},{-5,12},{P,2}, {-7,1},{-9,1},{-10,1},{-12,1},{-13,2},{-12,14},{P,8},
  {12,1},{14,1},{11,1}, {12,1},{14,1},{11,1}, {12,1},{14,1},{11,1}, {12,1},{14,1},
  {15,1},{17,1},{14,1}, {15,1},{17,1},{14,1}, {15,1},{17,1},{14,1}, {15,1},{17,1},
  {19,1},{20,1},{17,1}, {19,1},{20,1},{17,1}, {19,1},{20,1},{17,1}, {19,10},
};
// Beethoven, Symphony No. 5. Base C, unit: eighth
static const Note fifth[] = {
  {7,1},{7,1},{7,1},{3,7},{P,1}, {5,1},{5,1},{5,1},{2,9},{P,1},
  {7,1},{7,1},{7,1},{3,1}, {8,1},{8,1},{8,1},{7,1}, {15,1},{15,1},{15,1},{12,5},
  {7,1},{7,1},{7,1},{2,1}, {8,1},{8,1},{8,1},{7,1}, {17,1},{17,1},{17,1},{14,5},
  {19,1},{19,1},{17,1},{15,4},{14,1}, {19,1},{19,1},{17,1},{15,4},{14,1}, {19,1},{19,1},{17,1},{15,2},{P,2},{12,2},{P,2},{19,8},
};
// Grieg, Peer Gynt op. 46 no. 4. Base B, unit: eighth
#define KING_A {0,1},{2,1},{3,1},{5,1},{7,1},{3,1},{7,2}, {6,1},{2,1},{6,2},{5,1},{1,1},{5,2}
#define KING_B {0,1},{2,1},{3,1},{5,1},{7,1},{3,1},{7,1},{12,1}, {10,1},{7,1},{3,1},{7,1},{10,4}
#define KING_C {7,1},{9,1},{11,1},{12,1},{14,1},{11,1},{14,2}, {15,1},{11,1},{15,2},{14,1},{11,1},{14,2}
static const Note hallOfKing[] = { KING_A, KING_B, KING_A, KING_B, KING_C, KING_C, KING_A, KING_B, KING_A, {0,1},{2,1},{3,1},{5,1},{7,1},{3,1},{7,1},{12,1}, {10,1},{7,1},{10,1},{12,3} };
// Offenbach, Orpheus in the Underworld. Base C, unit: eighth
#define CANCAN {0,4},{2,1},{5,1},{4,1},{2,1}, {7,2},{7,2},{7,1},{9,1},{4,1},{5,1}, {2,2},{2,2},{2,1},{5,1},{4,1},{2,1}
static const Note cancan[] = {
  CANCAN, {0,1},{12,1},{11,1},{9,1},{7,1},{5,1},{4,1},{2,1},
  CANCAN, {0,1},{7,1},{2,1},{4,1},{0,2},{P,2},
};
// Tarrega, Gran Vals. Base A, unit: eighth
static const Note granVals[] = { {19,1},{17,1},{9,2},{11,2}, {16,1},{14,1},{5,2},{7,2}, {14,1},{12,1},{4,2},{7,2}, {12,6},{P,6} };
// Fucik, Entrance of the Gladiators. Base F, unit: sixteenth
#define GLADIATORS {18,2},{17,2},{16,1},{17,1},{16,1},{15,1}, {14,2},{13,2},{12,2},{13,2}, {15,2},{14,2},{13,1},{14,1},{13,1},{12,1}, {11,2},{10,2},{9,2},{10,2}
static const Note gladiators[] = {
  GLADIATORS, {13,2},{11,1},{11,1},{7,2},{8,2}, {13,2},{11,1},{11,1},{7,2},{8,2}, {5,1},{6,1},{7,1},{8,1},{9,1},{10,1},{11,1},{12,1}, {13,1},{14,1},{15,1},{17,1},{15,2},{13,2},
  GLADIATORS, {9,2},{9,1},{9,1},{12,2},{5,2}, {13,1},{15,1},{13,1},{12,1},{10,2},{5,2}, {17,2},{17,1},{17,1},{17,2},{17,4},
};

#define N(a) a, sizeof(a) / sizeof(*a)
static const struct { const char *title, *author; const Note *n; uint8_t count, tone, repeats, ms, msEnd; } tunes[] = {   // tone: base in MIDI, ms: unit at the beginning and at the end
  { TR("Projekt działa", "The project works"),       TR("Oda do radości", "Ode to Joy"),       N(ode),          91, 1, 205, 205 },
  { TR("Układ spalony", "Burnt chip"),        TR("Chopin, marsz żał.", "Chopin, funeral m."),   N(funeralMarch), 82, 1, 235, 235 },
  { TR("Zwarcie", "Short circuit"),              TR("Bach, toccata d-moll", "Bach, Toccata"), N(toccata),      74, 1,  85,  85 },
  { TR("Kolokwium", "The exam"),            TR("Beethoven, V symf.", "Beethoven, Symph. 5"),   N(fifth),        84, 1, 150, 150 },
  { TR("Prowadzący idzie", "The boss is coming"),     TR("Grieg, Król Gór", "Grieg, Mountain King"),      N(hallOfKing),        83, 1, 215,  85 },
  { TR("5 minut do oddania", "5 min to deadline"),   TR("Offenbach, kankan", "Offenbach, can-can"),    N(cancan),       91, 2, 120, 100 },
  { TR("Dzwoni telefon", "Phone is ringing"),       "Tarrega, Gran Vals",   N(granVals),   81, 3, 140, 140 },
  { TR("Piątek, 15:00", "Friday, 3 PM"),        TR("Fucik, gladiatorzy", "Fucik, Gladiators"),   N(gladiators),  77, 1, 125, 125 },
};
// clang-format on
static const int COUNT = sizeof(tunes) / sizeof(*tunes);

static void title(const char *t, const char *author) {
  clear();
  textCentred(6, t);
  textCentred(18, author);
  box(0, 0, 128, 32);
  release();
}

#ifdef ADDON_OWNTUNES
#define MAGIC 0x314C454Du // "MEL1"
struct Header {
  uint32_t magic, length, crc; // of the data alone
};
static const Header *const uploaded = (const Header *)TUNES_ADDRESS;

struct OwnTune {
  const char    *title;
  const uint8_t *notes; // {MIDI, length}
  int            tempo, count;
};

// Reads the tune at p and returns the start of the next one; nullptr = something is wrong
static const uint8_t *readTune(const uint8_t *p, const uint8_t *end, OwnTune &m) {
  m.title = (const char *)p;
  while (p < end && *p) {
    p++;
  }
  if (end - p < 5) {
    return nullptr;
  }
  m.tempo = p[1] | p[2] << 8;
  m.count = p[3] | p[4] << 8;
  m.notes = p + 5;
  if (m.tempo < 20 || m.tempo > 900 || m.count * 2 > end - m.notes) {
    return nullptr;
  }
  for (int i = 0; i < m.count; i++) {
    const int tone = m.notes[2 * i];
    if ((tone && (tone < 36 || tone > 107)) || !m.notes[2 * i + 1]) {
      return nullptr;
    }
  }
  return m.notes + 2 * m.count;
}

static int tuneList(const Header *h, OwnTune *w) { // number of tunes, -1 = damaged or missing data
  if (h->magic != MAGIC || !h->length || h->length > TUNES_SIZE - sizeof *h || ~crcAdd(~0u, (const uint8_t *)(h + 1), h->length) != h->crc) {
    return -1;
  }
  const uint8_t *p = (const uint8_t *)(h + 1), *end = p + h->length;
  const int      count = *p++;
  for (int i = 0; i < count; i++) {
    if (count > TUNES_MAX || !(p = readTune(p, end, w[i]))) {
      return -1;
    }
  }
  return count;
}

bool tunesSave(const uint8_t *d, uint32_t n) {
  OwnTune       w[TUNES_MAX];
  const Header &h = *(const Header *)d;
  if (n < sizeof h || n > TUNES_SIZE || h.length > n - sizeof h || tuneList(&h, w) < 0) {
    return false;
  }
  pagesSave(TUNES_ADDRESS, TUNES_SIZE / 1024, d, n);
  return !memcmp(d, uploaded, n);
}

static void playOwn(const OwnTune &m) {
  title(m.title, TR("wgrana z PC", "uploaded from PC"));
  const uint32_t from = now();
  uint32_t       t = 0, len = 0; // end of the note counted from the start of the tune, so that rounding does not add up
  for (int i = 0; i < m.count; i++) {
    len += m.notes[2 * i + 1];
    const uint32_t end = len * 3750 / m.tempo; // whole note = 4 quarter notes = 240000 ms / tempo
    if (m.notes[2 * i]) {
      sound(noteFrequency(m.notes[2 * i]), (end - t) * 7 / 8, true);
    }
    t = end;
    do {
      frame(1);
      if (k.state) {
        soundOff();
        return;
      }
    } while (now() - from < end);
  }
  soundOff();
}
#endif

static void play(int idx) {
  const auto &u = tunes[idx];
  title(u.title, u.author);
  const int total = u.count * u.repeats;
  uint32_t  t     = now();
  for (int i = 0; i < total; i++) {
    const Note     n  = u.n[i % u.count];
    const uint32_t ms = n.len * (u.ms - (u.ms - u.msEnd) * i / total);
    if (n.tone != P) {
      sound(noteFrequency(u.tone + n.tone), ms - ms / 8, true); // the last 1/8 is silent, so that repeated notes do not merge
    }
    do {
      frame(1);
      if (k.state) {
        soundOff();
        return;
      }
    } while (now() - t < ms);
    t += ms;
  }
  soundOff();
}

void tunesMenu() {
  static int selection;
#ifdef ADDON_OWNTUNES
  OwnTune w[TUNES_MAX];
  int     count = tuneList(uploaded, w);
  if (count < 0) {
    count = 0;
  }
  const char *names[COUNT + TUNES_MAX];
  for (int i = 0; i < count; i++) {
    names[COUNT + i] = w[i].title;
  }
#else
  const int   count = 0;
  const char *names[COUNT];
#endif
  for (int i = 0; i < COUNT; i++) {
    names[i] = tunes[i].title;
  }
  while (listMenu(names, COUNT + count, selection) >= 0) {
#ifdef ADDON_OWNTUNES
    if (selection >= COUNT) {
      playOwn(w[selection - COUNT]);
    } else
#endif
    {
      play(selection);
    }
    lastButtonTime = now();
  }
}
#endif
