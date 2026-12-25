// Programmer's calculator: 32 bits, HEX / DEC / BIN at once. Two screens: calculation with a strip of keys, and toggling bits.
#include "configuration.h"
#ifdef ADDON_CALCULATOR
#include "addons.hpp"

static uint32_t value; // shared by both screens

static void hex(int x, int y, uint32_t v) {
  char b[9];
  for (int i = 0; i < 8; i++) {
    b[i] = "0123456789ABCDEF"[v >> (28 - 4 * i) & 15];
  }
  b[8] = 0;
  drawText(x, y, b);
}

static void dec(int y, uint32_t v) { // unsigned on the left; signed on the right when the top bit = 1
  char     b[12];
  char    *p = b + 11;
  uint32_t u = v;
  *p         = 0;
  do {
    *--p = '0' + u % 10;
    u /= 10;
  } while (u);
  drawText(0, y, p);
  if (v >> 31) {
    p = b + 11;
    u = 0u - v;
    do {
      *--p = '0' + u % 10;
      u /= 10;
    } while (u);
    *--p = '-';
    textRight(128, y, p);
  }
}

// ================= bits =================
static void bits() {
  int idx = 31;
  release();
  for (;;) {
    clear();
    drawText(0, 0, "HEX");
    hex(24, 0, value);
    number(drawText(86, 0, "bit "), 0, idx);
    dec(8, value);
    for (int i = 0; i < 32; i++) {
      const int b = 31 - i, x = 7 + i % 16 * 6 + i % 16 / 4 * 6, y = 16 + i / 16 * 8;
      drawText(x, y, value >> b & 1 ? "1" : "0");
      if (b == idx) {
        invert(x - 1, y, 7, 8);
      }
    }
    frame(40);
    if (k.done || k.click == BOTH || idleTime() > 300000) {
      return;
    }
    if (k.click == MINUS || k.hold == MINUS) {
      idx = (idx + 31) & 31;
    } else if (k.click == PLUS) {
      value ^= 1u << idx;
    } else if (k.hold == PLUS && k.first) {
      value = 0;
    }
  }
}

// ================= calculation =================
enum { ADD = 16, SUBTRACT, TIMES, DIVIDE, AND, OR, XOR, NOT, SHL, SHR, BACKSPACE, CLEAR, EQUALS, BASE, COUNT };
static const char *const keys[COUNT] = {
    "0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "A", "B", "C", "D", "E", "F", "+", "-", "×", "/", "AND", "OR", "XOR", "NOT", "<<", ">>", "del", TR("zeruj", "clear"), "=", ""};

static bool overflow;

static bool compute(uint32_t a, int op, uint32_t b, uint32_t &w) { // 0 = division by zero
  int64_t asUnsigned = 0, asSigned = 0;                            // unsigned and signed result; overflow when it fits neither
  overflow = false;
  switch (op) {
  case ADD:
    asUnsigned = (int64_t)a + b;
    asSigned   = (int64_t)(int32_t)a + (int32_t)b;
    break;
  case SUBTRACT:
    asUnsigned = (int64_t)a - b;
    asSigned   = (int64_t)(int32_t)a - (int32_t)b;
    break;
  case TIMES: {
    const uint64_t u = (uint64_t)a * b;
    asSigned         = (int64_t)(int32_t)a * (int32_t)b;
    asUnsigned       = u >> 32 ? -1 : (int64_t)u;
    w                = u;
    overflow         = asUnsigned < 0 && asSigned != (int32_t)asSigned;
    return true;
  }
  case DIVIDE:
    if (!b) {
      return false;
    }
    w = a / b;
    return true;
  case AND:
    w = a & b;
    return true;
  case OR:
    w = a | b;
    return true;
  case XOR:
    w = a ^ b;
    return true;
  case SHL:
    w        = b < 32 ? a << b : 0;
    overflow = b < 32 ? (b && a >> (32 - b)) : a != 0;
    return true;
  case SHR:
    w = b < 32 ? a >> b : 0;
    return true;
  default:
    w = b;
    return true;
  }
  w        = asUnsigned;
  overflow = (asUnsigned < 0 || asUnsigned >> 32) && asSigned != (int32_t)asSigned;
  return true;
}

static void calculate() {
  static const uint8_t     bases[] = {16, 10, 2};
  static const char *const names[] = {"HEX", "DEC", "BIN"};
  static uint8_t           sys;
  uint32_t                 a = 0, v = value;
  int                      op = 0, cursor = 1;
  bool                     fresh = true, zero = false; // fresh: the next digit starts a number
  overflow    = false;
  auto fits   = [&](int i) { return i >= 16 || i < bases[sys]; };
  auto text   = [&](int i) { return i == BASE ? names[sys] : keys[i]; };
  auto equals = [&]() {
    if (op) {
      uint32_t w = 0;
      zero       = !compute(a, op, v, w);
      v          = w;
      op         = 0;
    }
    fresh = true;
  };
  release();
  for (;;) {
    value = v;
    clear();
    hex(drawText(0, 0, "0x"), 0, v);
    if (!overflow) {
      drawText(72, 0, names[sys]); // digits are typed in this base
    }
    if (zero) {
      rect(0, 0, 128, 8, false);
      drawText(0, 0, TR("Dzielenie przez zero!", "Division by zero!"));
    } else if (overflow) {
      drawText(78, 0, TR("przepeł.", "overflow"));
    } else if (op) {
      textRight(126, 0, keys[op]);
    }
    dec(8, v);
    for (int i = 0; i < 32; i++) { // BIN: tall bar = 1, dot = 0, gaps every 4 bits
      const int x = 3 + i * 3 + i / 4 * 3;
      if (v >> (31 - i) & 1) {
        rect(x, 17, 2, 5);
      } else {
        rect(x, 21, 2, 1);
      }
    }
    // strip: the selected key is always in the middle
    int mid = 6 * textLength(text(cursor));
    drawText(64 - mid / 2, 24, text(cursor));
    invert(64 - mid / 2 - 2, 24, mid + 3, 8);
    for (int dir = -1; dir < 2; dir += 2) {
      int x = 64 + dir * (mid / 2 + 5), i = cursor;
      while (x > 0 && x < 128) {
        do {
          i = (i + dir + COUNT) % COUNT;
        } while (!fits(i));
        const int w = 6 * textLength(text(i));
        if (dir > 0 ? x + w <= 128 : x - w >= 0) {
          drawText(dir > 0 ? x : x - w, 24, text(i));
        }
        x += dir * (w + 4);
      }
    }
    frame(40);
    if (k.done || k.click == BOTH || idleTime() > 300000) {
      return;
    }
    if (k.click == MINUS || k.hold == MINUS) {
      do {
        cursor = (cursor + 1) % COUNT;
      } while (!fits(cursor));
    }
    if (k.hold == PLUS && k.first) { // holding + is a shortcut for "="
      zero = overflow = false;
      equals();
    }
    if (k.click == PLUS) {
      zero = overflow = false;
      if (cursor < 16) {
        const uint64_t n = fresh ? cursor : (uint64_t)v * bases[sys] + cursor;
        if (n >> 32) {
          beep(2000, 60); // does not fit in 32 bits: the digit is refused
        } else {
          v = n;
        }
        fresh = false;
      } else if (cursor == NOT) {
        v     = ~v;
        fresh = true;
      } else if (cursor == BACKSPACE) {
        v /= bases[sys];
        fresh = false;
      } else if (cursor == CLEAR) {
        a = v = 0;
        op    = 0;
        fresh = true;
      } else if (cursor == EQUALS) {
        equals();
      } else if (cursor == BASE) {
        sys = (sys + 1) % 3;
      } else {
        if (op && !fresh) { // chained calculation: 1 + 2 + 3
          equals();
        }
        if (!zero) {
          a      = v;
          op     = cursor;
          cursor = 1; // back to the digits
        }
        fresh = true;
      }
    }
  }
}

void calculator() {
  static const char *const item[] = {TR("Liczenie", "Calculate"), TR("Bity: klik + zmienia", "Bits: click + flips")};
  static int               selection;
  int                      w;
  while ((w = listMenu(item, 2, selection)) >= 0) {
    w ? bits() : calculate();
  }
}
#endif
