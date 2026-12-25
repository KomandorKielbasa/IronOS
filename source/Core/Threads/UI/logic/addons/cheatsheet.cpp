// Electronics cheat sheet. A page is a header and three lines of 21 characters; \f separates pages.
// Both languages have to keep to these limits.
#include "configuration.h"
#ifdef ADDON_CHEATSHEET
#include "addons.hpp"
#include <string.h>

// clang-format off
static const char T_RES[] =
  TR("0 czarny   5 zielony\n1 brązowy  6 niebie.\n2 czerwony 7 fiolet\f", "0 black    5 green\n1 brown    6 blue\n2 red      7 violet\f")
  TR("3 pomarań. 8 szary\n4 żółty    9 biały\nzłoty x0,1 srebr x.01\f", "3 orange   8 grey\n4 yellow   9 white\ngold x0.1  silv x.01\f")
  TR("Tolerancja:\nbrąz 1%   czerw 2%\nzłoty 5%  srebrny 10%\f", "Tolerance:\nbrown 1%   red 2%\ngold 5%    silver 10%\f")
  TR("zielony 0,5%\nniebieski 0,25%\nfioletowy 0,1%\f", "green 0.5%\nblue 0.25%\nviolet 0.1%\f")
  TR("4 paski: 2 cyfry,\nmnożnik, tolerancja\n5 pasków: 3 cyfry...\f", "4 bands: 2 digits,\nmultiplier, tolerance\n5 bands: 3 digits...\f")
  "E12: 10 12 15 18 22\n27 33 39 47 56 68 82\n(x10, x100, ...)\f"
  TR("E24 dodaje: 11 13 16\n20 24 30 36 43 51 62\n75 91", "E24 adds: 11 13 16\n20 24 30 36 43 51 62\n75 91");
static const char T_RSMD[] =
  TR("103 = 10 000 = 10kΩ\n472 = 4,7kΩ\n1002 = 10kΩ (1%)\f", "103 = 10 000 = 10kΩ\n472 = 4.7kΩ\n1002 = 10kΩ (1%)\f")
  TR("4R7 = 4,7Ω\nR100 = 0,1Ω\n0 lub 000 = zwora\f", "4R7 = 4.7Ω\nR100 = 0.1Ω\n0 or 000 = jumper\f")
  TR("EIA-96, np. 01C:\n01 = 100, C = x100\nrazem 10kΩ\f", "EIA-96, e.g. 01C:\n01 = 100, C = x100\ntogether 10kΩ\f")
  TR("Litery EIA-96:\nY x.01 X x.1 A x1\nB x10 C x100 D x1000\f", "EIA-96 letters:\nY x.01 X x.1 A x1\nB x10 C x100 D x1000\f")
  TR("Moc: 0402 1/16W\n0603 1/10W 0805 1/8W\n1206 1/4W 2512 1W\f", "Power: 0402 1/16W\n0603 1/10W 0805 1/8W\n1206 1/4W 2512 1W\f")
  TR("Wymiary w mm:\n0402 1,0x0,5\n0603 1,6x0,8\f", "Size in mm:\n0402 1.0x0.5\n0603 1.6x0.8\f")
  TR("0805 2,0x1,25\n1206 3,2x1,6\n2512 6,3x3,2", "0805 2.0x1.25\n1206 3.2x1.6\n2512 6.3x3.2");
static const char T_CAP[] =
  "101 = 100pF\n102 = 1nF\n103 = 10nF\f"
  TR("104 = 100nF = 0,1µF\n105 = 1µF\n474 = 470nF\f", "104 = 100nF = 0.1µF\n105 = 1µF\n474 = 470nF\f")
  TR("Tolerancja:\nJ 5%  K 10%  M 20%\nZ -20/+80%\f", "Tolerance:\nJ 5%  K 10%  M 20%\nZ -20/+80%\f")
  TR("Napięcie, kod:\n0J 6,3V 1A 10V 1C 16V\n1E 25V  1H 50V 2A100V\f", "Voltage code:\n0J 6.3V 1A 10V 1C 16V\n1E 25V  1H 50V 2A100V\f")
  TR("Biegunowość:\nelektrolit: pasek = -\ntantal: pasek = +\f", "Polarity:\naluminium: band = -\ntantalum: band = +\f")
  TR("C0G/NP0: stabilny\nX7R: dobry\nY5V: słaby\f", "C0G/NP0: stable\nX7R: good\nY5V: poor\f")
  TR("X7R/X5R traci poj.\npod napięciem: bierz\n2x większe napięcie\f", "X7R/X5R lose capacity\nunder voltage: take\ntwice the voltage\f")
  "1µF = 1000nF\n1nF = 1000pF";
static const char T_DIODES[] =
  TR("Pasek = katoda (-)\nLED: krótsza noga,\nścięty bok = katoda\f", "Band = cathode (-)\nLED: shorter leg,\nflat side = cathode\f")
  TR("Spadek napięcia:\nkrzem    0,6-0,7V\nSchottky 0,2-0,45V\f", "Forward voltage:\nsilicon  0.6-0.7V\nSchottky 0.2-0.45V\f")
  TR("LED czerw. 1,8-2,2V\nżółta      2,0-2,2V\nzielona    2,0-3,3V\f", "LED red    1.8-2.2V\nyellow     2.0-2.2V\ngreen      2.0-3.3V\f")
  TR("LED niebieska i biała\n2,8-3,4V\nzwykle do 20mA\f", "LED blue and white\n2.8-3.4V\nusually up to 20mA\f")
  TR("Rezystor do LED:\nR = (Uzas-Uled)/I\n5V,czerw,10mA: 330Ω\f", "LED resistor:\nR = (Usup-Uled)/I\n5V, red, 10mA: 330Ω\f")
  "M7 = 1N4007 1A 1000V\nSS14 1A 40V Schottky\nSS34 3A 40V Schottky\f"
  TR("1N4148 sygnałowa\nT4 = 1N4148W SMD\n1N5819 1A 40V Schot.", "1N4148 signal\nT4 = 1N4148W SMD\n1N5819 1A 40V Schot.");
static const char T_TRANS[] =
  TR("TO-92, płaska strona\ndo Ciebie, nogi w dół\nczytaj od lewej\f", "TO-92, flat side to\nyou, legs down,\nread from the left\f")
  "BC547 BC557 : C B E\nBC337 BC327 : C B E\nBC546..BC560: C B E\f"
  "2N3904 2N3906: E B C\nPN2222A      : E B C\nS8050 S8550  : E B C\f"
  TR("Uwaga: P2N2222A ma\nC B E. Sprawdź miern.\n2N7000: S G D\f", "Note: P2N2222A is\nC B E. Check with DMM\n2N7000: S G D\f")
  TR("TO-220, napis do\nCiebie, od lewej:\nIRFZ44N IRLZ44N G D S\f", "TO-220, print facing\nyou, from the left:\nIRFZ44N IRLZ44N G D S\f")
  TR("TIP120 TIP122: B C E\nTIP31  TIP41 : B C E\nblaszka = środkowa\f", "TIP120 TIP122: B C E\nTIP31  TIP41 : B C E\ntab = middle leg\f")
  TR("BD139 BD140 TO-126:\nnapis do Ciebie\nE C B\f", "BD139 BD140 TO-126:\nprint facing you\nE C B\f")
  TR("SOT-23: 1 lewa dolna\n2 prawa dolna\n3 sama u góry\f", "SOT-23: 1 lower left\n2 lower right\n3 alone at the top\f")
  "BC847 MMBT3904:\n1 B  2 E  3 C\n(NPN)\f"
  "AO3400 (N) AO3401 (P)\n2N7002 IRLML6402\n1 G  2 S  3 D\f"
  TR("Kody SOT-23:\n1AM MMBT3904 1F BC847\nJ3Y S8050 2TY S8550\f", "SOT-23 codes:\n1AM MMBT3904 1F BC847\nJ3Y S8050 2TY S8550\f")
  TR("MOSFET N: + na G\nwzględem S włącza.\nLogic: IRLZ44N, 5V", "N MOSFET: + on G vs S\nturns it on.\nLogic: IRLZ44N, 5V");
static const char T_REG[] =
  TR("TO-220, napis do\nCiebie, od lewej:\n78xx: IN GND OUT\f", "TO-220, print facing\nyou, from the left:\n78xx: IN GND OUT\f")
  "79xx:  GND IN OUT\nLM317: ADJ OUT IN\nLM337: ADJ IN OUT\f"
  TR("AMS1117 (SOT-223):\nGND OUT IN\nblaszka = OUT\f", "AMS1117 (SOT-223):\nGND OUT IN\ntab = OUT\f")
  TR("78L05 TO-92, płaska\nstrona do Ciebie:\nOUT GND IN\f", "78L05 TO-92, flat\nside to you:\nOUT GND IN\f")
  TR("LM317:\nU=1,25*(1+R2/R1)\nR1 zwykle 240Ω\f", "LM317:\nU=1.25*(1+R2/R1)\nR1 usually 240Ω\f")
  TR("TL431 TO-92, płaska\nstrona do Ciebie:\nREF A K, Uref 2,5V\f", "TL431 TO-92, flat\nside to you:\nREF A K, Uref 2.5V\f")
  TR("78xx potrzebuje na\nwejściu min. 2V\nwięcej niż na wyjściu\f", "78xx needs at least\n2V more at the input\nthan at the output\f")
  TR("Ciepło: P=(Uwe-Uwy)*I\nbez radiatora TO-220\nok. 1W", "Heat: P=(Uin-Uout)*I\nTO-220, no heatsink:\nabout 1W");
static const char T_CONN[] =
  TR("USB-A, przewody:\nczerwony +5V czarny -\nbiały D-, zielony D+\f", "USB-A wires:\nred +5V    black -\nwhite D-   green D+\f")
  TR("USB-C, tylko 5V:\nCC1 i CC2 przez 5,1kΩ\ndo masy, osobno\f", "USB-C, 5V only:\nCC1 and CC2 each via\nits own 5.1kΩ to GND\f")
  TR("UART: TX do RX,\nRX do TX, masa wspól.\nNie łącz 5V z 3,3V\f", "UART: TX to RX,\nRX to TX, common GND.\nDo not mix 5V and 3V3\f")
  TR("I2C: SDA, SCL\npodciąg 4,7kΩ do Vcc\f", "I2C: SDA, SCL\n4.7kΩ pull-up to Vcc\f")
  TR("DS18B20, płaska str.\ndo Ciebie:\nGND DQ VDD, DQ 4,7kΩ\f", "DS18B20, flat side\nto you:\nGND DQ VDD, DQ 4.7kΩ\f")
  TR("Li-ion: pełna 4,2V\nnominalna 3,6-3,7V\npusta ok. 3,0V\f", "Li-ion: full 4.2V\nnominal 3.6-3.7V\nempty about 3.0V\f")
  TR("LiFePO4: pełna 3,65V\nnominalna 3,2V\npusta 2,5V", "LiFePO4: full 3.65V\nnominal 3.2V\nempty 2.5V");
static const char T_FORMULAS[] =
  "U=I*R  I=U/R  R=U/I\nP=U*I\nP=U*U/R  P=I*I*R\f"
  TR("Dzielnik:\nUwy=Uwe*R2/(R1+R2)\n(R2 do masy)\f", "Divider:\nUout=Uin*R2/(R1+R2)\n(R2 to ground)\f")
  TR("Równolegle:\nR=R1*R2/(R1+R2)\nC=C1+C2\f", "Parallel:\nR=R1*R2/(R1+R2)\nC=C1+C2\f")
  TR("Filtr RC:\nf=1/(2*3,14*R*C)\n10k i 100nF: 159Hz\f", "RC filter:\nf=1/(2*3.14*R*C)\n10k and 100nF: 159Hz\f")
  TR("NE555 astabilny:\nf=1,44/((R1+2*R2)*C)\f", "NE555 astable:\nf=1.44/((R1+2*R2)*C)\f")
  TR("Ładowanie C przez R:\n63% po R*C\n99% po 5*R*C", "Charging C through R:\n63% after R*C\n99% after 5*R*C");
static const char T_SOLDER[] =
  TR("Od czego zacząć:\n1 wyczyść grot\n2 pocynuj grot\f", "Where to start:\n1 clean the tip\n2 tin the tip\f")
  TR("3 grzej pad i nogę\n  razem 1-2 s\n4 dodaj cynę do pola\f", "3 heat pad and leg\n  together for 1-2 s\n4 add solder to pad\f")
  TR("5 zabierz cynę\n6 zabierz grot\n7 nie ruszaj 2 s\f", "5 take solder away\n6 take the tip away\n7 do not move for 2 s\f")
  TR("Dobry lut: błyszczy,\nma kształt stożka.\nKulka = zimny lut\f", "Good joint: shiny,\ncone shaped.\nBall = cold joint\f")
  TR("Cyna Sn60Pb40:\ntopi się 183-190°C\ngrot 300-330°C\f", "Sn60Pb40 solder:\nmelts at 183-190°C\ntip 300-330°C\f")
  TR("Bezołowiowa SAC305:\ntopi się 217-220°C\ngrot 340-370°C\f", "Lead-free SAC305:\nmelts at 217-220°C\ntip 340-370°C\f")
  TR("Duża masa: większy\ngrot, nie wyższa\ntemperatura\f", "Large ground plane:\na bigger tip, not\nmore temperature\f")
  TR("Topnik pomaga prawie\nzawsze. Wietrz pokój,\npo ołowiu myj ręce", "Flux almost always\nhelps. Air the room,\nwash hands after lead");
static const char T_AWG[] =
  TR("AWG = mm2\n18 = 0,82\n20 = 0,52\f", "AWG = mm2\n18 = 0.82\n20 = 0.52\f")
  TR("22 = 0,33\n24 = 0,20\n26 = 0,13\f", "22 = 0.33\n24 = 0.20\n26 = 0.13\f")
  TR("28 = 0,08\n30 = 0,05\n16 = 1,31\f", "28 = 0.08\n30 = 0.05\n16 = 1.31\f")
  TR("Prąd orientacyjnie:\n0,2mm2 2A 0,5mm2 5A\n1mm2 10A", "Approx. current:\n0.2mm2 2A 0.5mm2 5A\n1mm2 10A");

// DIP chips: pins 1, 2, 3...; the dot and pin 1 are at the top left
struct Dip { const char *name; uint8_t n; const char *pins; };
static const Dip dips[] = {
  { "NE555",   8, "GND|TRIG|OUT|RST|CTRL|THR|DIS|VCC" },
  { "LM358",   8, "OUT1|IN1-|IN1+|GND|IN2+|IN2-|OUT2|VCC" },
  { "LM393",   8, "OUT1|IN1-|IN1+|GND|IN2+|IN2-|OUT2|VCC" },
  { "LM386",   8, "GAIN|IN-|IN+|GND|OUT|VCC|BYP|GAIN" },
  { "tiny85",  8, "RST|PB3|PB4|GND|PB0|PB1|PB2|VCC" },
  { "24Cxx",   8, "A0|A1|A2|GND|SDA|SCL|WP|VCC" },
  { "25Qxx",   8, "CS|DO|WP|GND|DI|CLK|HOLD|VCC" },
  { "MAX485",  8, "RO|/RE|DE|DI|GND|A|B|VCC" },
  { "PC817",   4, "A|K|E|C" },
  { "LM324",  14, "OUT1|IN1-|IN1+|VCC|IN2+|IN2-|OUT2|OUT3|IN3-|IN3+|GND|IN4+|IN4-|OUT4" },
  { "74HC00", 14, "1A|1B|1Y|2A|2B|2Y|GND|3Y|3A|3B|4Y|4A|4B|VCC" },
  { "HC595",  16, "Q1|Q2|Q3|Q4|Q5|Q6|Q7|GND|Q7S|/MR|SHCP|STCP|/OE|DS|Q0|VCC" },
  { "ULN2003",16, "IN1|IN2|IN3|IN4|IN5|IN6|IN7|GND|COM|OUT7|OUT6|OUT5|OUT4|OUT3|OUT2|OUT1" },
  { "L293D",  16, "EN12|IN1|OUT1|GND|GND|OUT2|IN2|VMOT|EN34|IN3|OUT3|GND|GND|OUT4|IN4|5V" },
};
static const char *const colours[] = {TR("czarny", "black"),TR("brąz.", "brown"),TR("czerw.", "red"),TR("pomar.", "orange"),TR("żółty", "yellow"),TR("ziel.", "green"),TR("nieb.", "blue"),TR("fiol.", "violet"),TR("szary", "grey"),TR("biały", "white"),TR("złoty", "gold"),TR("srebr.", "silver")};
// clang-format on

static void pin(const Dip &d, int idx, char *b) {
  const char *s = d.pins;
  while (--idx) {
    s = strchr(s, '|') + 1;
  }
  while (*s && *s != '|') {
    *b++ = *s++;
  }
  *b = 0;
}

static bool goBack() { return k.done || k.click == BOTH || idleTime() > 300000; }

static void chips() {
  static int idx, part;
  release();
  for (;;) {
    const Dip &d = dips[idx];
    clear();
    const int pol = d.n / 2;
    rect(43, 0, 1, 32);
    rect(84, 0, 1, 32);
    if (part == 0) {
      rect(43, 0, 42, 1);
      rect(60, 0, 8, 2);
    }
    if ((part + 1) * 4 >= pol) {
      const int down = (pol - part * 4) * 8 - 1;
      rect(43, down, 42, 1);
      rect(43, down + 1, 42, 31 - down, false);
    }
    drawText(64 - 3 * textLength(d.name), pol < 4 ? 4 : 12, d.name);
    for (int i = 0; i < 4 && part * 4 + i < pol; i++) {
      char      b[8];
      const int l = part * 4 + i + 1, p = d.n + 1 - l;
      pin(d, l, b);
      drawText(number(0, i * 8, l) + 3, i * 8, b);
      pin(d, p, b);
      const int x = p > 9 ? 116 : 122;
      number(x, i * 8, p);
      textRight(x - 3, i * 8, b);
    }
    frame(40);
    if (goBack()) {
      return;
    }
    if (k.click == MINUS) {
      if ((part + 1) * 4 < pol) {
        part++;
      } else {
        part = 0;
        idx  = (idx + 1) % (sizeof(dips) / sizeof(*dips));
      }
    }
    if (k.click == PLUS) {
      if (part) {
        part--;
      } else {
        idx  = (idx + sizeof(dips) / sizeof(*dips) - 1) % (sizeof(dips) / sizeof(*dips));
        part = dips[idx].n > 8 ? 1 : 0;
      }
    }
  }
}

// The value m * 10^w with a prefix; base: which prefix stands for 10^0
static int value(int x, int y, uint32_t m, int w, const char *const *prefix, int base, const char *unit) {
  while (m >= 1000 || (m && m % 10 == 0)) {
    m /= 10;
    w++;
  }
  int ndigits  = m > 99 ? 3 : m > 9 ? 2 : 1;
  int exponent = ndigits - 1 + w; // exponent of the first digit
  int g        = exponent >= 0 ? exponent / 3 : -((2 - exponent) / 3);
  int whole    = exponent - 3 * g + 1; // digits before the decimal point
  if (!m) {
    g = 0;
  }
  int c[3] = {(int)m, 0, 0};
  if (ndigits == 2) {
    c[0] = m / 10;
    c[1] = m % 10;
  } else if (ndigits == 3) {
    c[0] = m / 100;
    c[1] = m / 10 % 10;
    c[2] = m % 10;
  }
  if (!m) {
    whole = 1;
  }
  for (int i = 0; i < whole || i < ndigits; i++) {
    if (i == whole) {
      x = drawText(x, y, TR(",", "."));
    }
    x = number(x, y, i < 3 ? c[i] : 0);
  }
  return drawText(drawText(x, y, prefix[base + g]), y, unit);
}
static const char *const PREF_R[] = {"m", "", "k", "M", "G", "T"};
static const char *const PREF_C[] = {"p", "n", "µ", "m", ""};

static void bands() { // calculator for 4 and 5 bands; the last band (tolerance) does not change the value
  static uint8_t p[4] = {1, 0, 2, 0}, count = 3, which;
  release();
  for (;;) {
    clear();
    if (which == 4) {
      drawText(0, 0, count == 3 ? TR("Paski: 4", "Bands: 4") : TR("Paski: 5", "Bands: 5"));
      invert(0, 0, 48, 8);
    }
    for (int i = 0; i < count; i++) {
      const int x = i % 2 * 64, y = i / 2 * 8 + 8;
      drawText(number(x, y, i + 1) + 2, y, colours[p[i]]);
      if (i == which) {
        invert(x, y, 60, 8);
      }
    }
    uint32_t m = 0;
    for (int i = 0; i < count - 1; i++) {
      m = m * 10 + p[i];
    }
    const int mult = p[count - 1];
    value(which == 4 ? 62 : 0, 0, m, mult < 10 ? mult : 9 - mult, PREF_R, 1, "Ω");
    drawText(0, 24, TR("+ kolor  - pasek", "+ colour  - band"));
    frame(40);
    if (goBack()) {
      return;
    }
    if (k.click == MINUS) {
      which = which == 4 ? 0 : which + 1 == count ? 4 : which + 1;
    }
    if (k.click == PLUS || k.hold == PLUS) {
      if (which == 4) {
        if (k.click) {
          if (count == 3) {
            p[3]  = p[2] == 0 ? 11 : p[2] == 11 ? 11 : p[2] == 10 ? 11 : p[2] - 1; // the same value with one more zero
            p[2]  = 0;
            count = 4;
          } else {
            p[2]  = p[3];
            count = 3;
          }
        }
      } else {
        p[which] = (p[which] + 1) % (which == count - 1 ? 12 : 10);
      }
    }
  }
}

static void code3() { // three digit code of SMD resistors and capacitors
  static uint8_t c[3] = {1, 0, 4}, which;
  release();
  for (;;) {
    clear();
    for (int i = 0; i < 3; i++) {
      number(2 + i * 14, 2, c[i], 2);
    }
    box(which * 14, 0, 14, 19);
    const uint32_t m = c[0] * 10 + c[1];
    value(drawText(52, 0, "R = "), 0, m, c[2], PREF_R, 1, "Ω");
    value(drawText(52, 10, "C = "), 10, m, c[2] == 9 ? -1 : c[2] == 8 ? -2 : c[2], PREF_C, 0, "F");
    drawText(0, 24, TR("+ cyfra  - następna", "+ digit  - next"));
    frame(40);
    if (goBack()) {
      return;
    }
    if (k.click == MINUS) {
      which = (which + 1) % 3;
    }
    if (k.click == PLUS || k.hold == PLUS) {
      c[which] = (c[which] + 1) % 10;
    }
  }
}

static void showPages(const char *title, const char *t) {
  int count = 1, idx = 0;
  for (const char *s = t; *s; s++) {
    count += *s == '\f';
  }
  release();
  for (;;) {
    const char *s = t;
    for (int i = 0; i < idx; i++) {
      s = strchr(s, '\f') + 1;
    }
    clear();
    drawText(1, 0, title);
    int x = count > 9 ? 98 : 104;
    x     = idx > 8 ? x - 6 : x;
    number(drawText(number(x, 0, idx + 1), 0, "/"), 0, count);
    invert(0, 0, 128, 8);
    for (int y = 8; y < 32; y += 8) {
      char b[48];
      int  n = 0;
      while (*s && *s != '\n' && *s != '\f' && n < 47) {
        b[n++] = *s++;
      }
      b[n] = 0;
      drawText(1, y, b);
      if (*s != '\n') {
        break;
      }
      s++;
    }
    frame(40);
    if (goBack()) {
      return;
    }
    if (k.click == MINUS || (k.hold == MINUS && k.first)) {
      idx = (idx + 1) % count;
    }
    if (k.click == PLUS) {
      idx = (idx + count - 1) % count;
    }
  }
}

void cheatSheet() {
  static const struct {
    const char *name, *body;
    void (*f)();
  } slot[] = {
      {TR("R: kolory pasków", "R: colour bands"), T_RES, nullptr},
      {TR("R: licz z pasków", "R: bands to value"), nullptr, bands},
      {"R: SMD", T_RSMD, nullptr},
      {TR("R i C: kod 3 cyfry", "R and C: 3 digits"), nullptr, code3},
      {TR("C: kondensatory", "C: capacitors"), T_CAP, nullptr},
      {TR("Diody i LED", "Diodes and LEDs"), T_DIODES, nullptr},
      {TR("Tranzystory", "Transistors"), T_TRANS, nullptr},
      {TR("Stabilizatory", "Regulators"), T_REG, nullptr},
      {TR("Układy, nóżki", "Chips, pinouts"), nullptr, chips},
      {TR("Złącza i ogniwa", "Connectors, cells"), T_CONN, nullptr},
      {TR("Wzory", "Formulas"), T_FORMULAS, nullptr},
      {TR("Lutowanie", "Soldering"), T_SOLDER, nullptr},
      {TR("Przewody AWG", "Wire AWG"), T_AWG, nullptr}
  };
  constexpr int count = sizeof(slot) / sizeof(*slot);
  static int    selection;
  const char   *n[count];
  for (int i = 0; i < count; i++) {
    n[i] = slot[i].name;
  }
  while (listMenu(n, count, selection) >= 0) {
    if (slot[selection].f) {
      slot[selection].f();
    } else {
      showPages(slot[selection].name, slot[selection].body);
    }
  }
}
#endif
