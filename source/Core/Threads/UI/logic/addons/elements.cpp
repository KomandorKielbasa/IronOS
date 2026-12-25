// Periodic table: a map with the selected element marked, and pages with data.
// Based on Periodic Table 1.40 of the NokiX project: (c) 2005-2006 druidbartek, (c) 2010 NuukiaWorld, GPLv3.
// Taken over: the idea (map, pages with three fields) and the data; the code for two buttons and a 128 x 32 screen is new.
#include "configuration.h"
#ifdef ADDON_ELEMENTS
#include "addons.hpp"
#include "elements_data.h"

#define COUNT 118

// Place on the map: column 0..17, row 0..6, lanthanides and actinides in rows 7 and 8
static void place(int z, int &col, int &row) {
  static const uint8_t isGas[] = {0, 2, 10, 18, 36, 54, 86, 118};
  int                  period  = 1;
  while (z > isGas[period]) {
    period++;
  }
  const int n = z - isGas[period - 1] - 1, len = isGas[period] - isGas[period - 1]; // n: position in the period, from 0
  row = period - 1;
  if (len == 32 && n >= 2 && n < 17) { // La-Lu, Ac-Lr, on the map from column 3, as in NokiX
    row = period + 1;
    col = n + 1;
  } else {
    const int fromEnd = len - n; // the last element of a period is in group 18
    col               = n < (period == 1 ? 1 : 2) ? n : 18 - fromEnd;
  }
}

static const char *skipString(const char *s) {
  while (*s++) {
  }
  return s;
}

enum { SYMBOL, NAME, LATIN, MASS, MELTING, BOILING, DENSITY, YEAR, CONFIG, IONISATION, VALENCE, ELECTRONEG, FIELDS };

static const char *data(int z, int field) {
  const char *s = elements;
  for (int i = (z - 1) * FIELDS + field; i; i--) {
    s = skipString(s);
  }
  return s;
}

static void map(int z, int col, int row, bool visible) {
  for (int i = 1; i <= COUNT; i++) {
    int c, r;
    place(i, c, r);
    rect(75 + c * 3, r * 3 + (r > 6 ? 3 : 0) + 1, 1, 1);
  }
  const int x = 74 + col * 3, y = row * 3 + (row > 6 ? 3 : 0);
  if (visible) {
    box(x - 1, y - 1, 5, 5);
  }
  rect(x, y, 3, 3);
}

// The data has decimal commas. The valence is not a number: commas separate its values
static const char *decimals(const char *s) {
#ifdef ADDONS_PL
  return s;
#else
  static char b[12];
  int         i = 0;
  for (; s[i] && i < 11; i++) {
    b[i] = s[i] == ',' ? '.' : s[i];
  }
  b[i] = 0;
  return b;
#endif
}

static void field(int y, const char *name, const char *value, const char *unitText) {
  const bool missing = *value == '-' && !value[1];
  drawText(drawText(drawText(0, y, name), y, missing ? TR("brak", "none") : value), y, missing ? "" : unitText);
}

static bool isGas(int z) { return z < 3 || (z > 6 && z < 11) || z == 17 || z == 18 || z == 36 || z == 54 || z == 86; }

static void details(int z, int page, int row, int col) {
  int x = number(1, 0, z);
  x     = drawText(x + 4, 0, data(z, SYMBOL));
  drawText(x + 4, 0, data(z, NAME));
  char idx[] = "1/4";
  idx[0] += page;
  textRight(128, 0, idx);
  invert(0, 0, 128, 8);
  switch (page) {
  case 0:
    field(8, TR("Masa ", "Mass "), decimals(data(z, MASS)), *data(z, MASS) == '[' ? "" : " u");
    field(16, TR("Topnienie ", "Melting "), decimals(data(z, MELTING)), " K");
    field(24, TR("Wrzenie ", "Boiling "), decimals(data(z, BOILING)), " K");
    break;
  case 1: {
    field(8, TR("Gęstość ", "Density "), decimals(data(z, DENSITY)), isGas(z) ? " g/l" : " g/cm3");
    field(16, *data(z, YEAR) > '9' ? TR("Znany ", "Known ") : TR("Odkryty ", "Found "), data(z, YEAR), "");
    x                            = 0;
    static const uint8_t cores[] = {86, 54, 36, 18, 10, 2};
    for (int g : cores) { // previous noble gas
      if (z > g) {
        x = drawText(drawText(drawText(0, 24, "["), 24, data(g, SYMBOL)), 24, "]");
        break;
      }
    }
    drawText(x, 24, data(z, CONFIG));
    break;
  }
  case 2:
    field(8, TR("Jonizacja ", "Ionisation "), decimals(data(z, IONISATION)), " eV");
    field(16, TR("Wart. ", "Val. "), data(z, VALENCE), "");
    field(24, TR("Elektrouj. ", "Electroneg. "), decimals(data(z, ELECTRONEG)), "");
    break;
  default:
    field(8, z > 116 ? TR("Ang. ", "Eng. ") : TR("Łac. ", "Lat. "), data(z, LATIN), "");
    if (row > 6) {
      drawText(0, 16, row == 7 ? TR("Lantanowiec", "Lanthanide") : TR("Aktynowiec", "Actinide"));
    } else {
      number(drawText(0, 16, TR("Grupa ", "Group ")), 16, col + 1);
    }
    number(drawText(0, 24, TR("Okres ", "Period ")), 24, row > 6 ? row - 1 : row + 1);
  }
}

void periodicTable() {
  static int z      = 1;
  uint32_t   frames = 0;
  int        page = -1, heldFor = 0; // -1 = map
  release();
  for (;;) {
    int col, row;
    place(z, col, row);
    clear();
    if (page < 0) {
      drawText(0, 0, data(z, SYMBOL), 2);
      number(drawText(28, 0, TR("Nr ", "No ")), 0, z);
      if (row > 6) {
        drawText(28, 8, row == 7 ? TR("lantan.", "lanth.") : TR("aktyn.", "actin."));
      } else {
        number(drawText(28, 8, "gr. "), 8, col + 1);
      }
      drawText(0, 16, data(z, NAME));
      const char *m = data(z, MASS);
      drawText(drawText(0, 24, decimals(m)), 24, *m == '[' ? "" : " u");
      map(z, col, row, (frames & 8) || k.state);
    } else {
      details(z, page, row, col);
    }
    frame(40);
    frames++;
    if (k.done || idleTime() > 300000) {
      return;
    }
    if (k.click == BOTH) { // from the data to the map, from the map to the menu
      if (page < 0) {
        return;
      }
      page = -1;
    } else if (k.click == PLUS) {
      page = (page + 1) % 4;
    }
    if (!k.state) {
      heldFor = 0;
    }
    if (k.click == MINUS || k.hold) { // button held: - forward, + backward, faster after a second
      const int o = k.hold && ++heldFor > 12 ? 3 : 1;
      z           = (z - 1 + (k.hold == PLUS ? COUNT - o : o)) % COUNT + 1;
    }
  }
}
#endif
