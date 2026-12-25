// On-screen memory viewer, read only. Two views: bits (256 B per screen, for photos and video) and hex with ASCII (32 B, for reading).
// Layout of the bit view on the 128x32 screen, meant to be decoded from a photo or video:
//   y 0      full width line (corners for the decoder)
//   y 2-6    address, CRC32, screen number / number of screens
//   y 8-15   bytes 0..127:   16 bytes per line, highest bit on the left
//   y 17-18  address and CRC32 as bits, 2x2 pixels each, highest on the left
//   y 20-27  bytes 128..255
//   y 31     full width line
// The CRC32 (as in zip) covers the address (4 bytes, lowest first) and the bytes shown.
#include "configuration.h"
#ifdef ADDON_MEMVIEW
#include "addons.hpp"

struct Region {
  uint32_t from, upTo;
};
static const Region regions[] = {
    {0x08000000, 0x08004C00},
    {0x08004C00, 0x0801D800},
    {0x0801D800, 0x08020000},
    {0x20000000, 0x20005000}
};
static const char *const names[] = {"Bootloader", "Program", TR("Ustawienia, plan", "Settings, timetable"), "RAM"};

// clang-format off
// 3x5 font: rows from the top, highest bit of a row on the left
#define Z(a,b,c,d,e) (a << 12 | b << 9 | c << 6 | d << 3 | e)
static const uint16_t digits[16] = { Z(7,5,5,5,7), Z(2,6,2,2,7), Z(7,1,7,4,7), Z(7,1,3,1,7), Z(5,5,7,1,1), Z(7,4,7,1,7), Z(7,4,7,5,7), Z(7,1,1,2,2),
                                    Z(7,5,7,5,7), Z(7,5,7,1,7), Z(2,5,7,5,5), Z(6,5,6,5,6), Z(3,4,4,4,3), Z(6,5,5,5,6), Z(7,4,6,4,7), Z(7,4,6,4,4) };
static const uint16_t letters[20] = { Z(3,4,5,5,3),   // G..Z
  Z(5,5,7,5,5), Z(7,2,2,2,7), Z(1,1,1,5,2), Z(5,5,6,5,5), Z(4,4,4,4,7), Z(5,7,7,5,5), Z(6,5,5,5,5), Z(2,5,5,5,2), Z(6,5,6,4,4),
  Z(2,5,5,7,3), Z(6,5,6,5,5), Z(3,4,2,1,6), Z(7,2,2,2,2), Z(5,5,5,5,7), Z(5,5,5,5,2), Z(5,5,7,7,5), Z(5,5,2,5,5), Z(5,5,2,2,2), Z(7,1,2,4,7) };
// clang-format on

static int drawChar(int x, int y, uint8_t c) {
  uint16_t g = 2; // a dot for characters missing from the font
  if (c >= 'a' && c <= 'z') {
    c -= 32;
  }
  if (c >= '0' && c <= '9') {
    g = digits[c - '0'];
  } else if (c >= 'A' && c <= 'F') {
    g = digits[c - 'A' + 10];
  } else if (c >= 'G' && c <= 'Z') {
    g = letters[c - 'G'];
  } else if (c == '/') {
    g = Z(1, 1, 2, 4, 4);
  } else if (c == ' ') {
    g = 0;
  }
  for (int i = 0; i < 15; i++) {
    if (g >> (14 - i) & 1) {
      pix(x + i % 3, y + i / 3);
    }
  }
  return x + 4;
}
static int hex(int x, int y, uint32_t v, int n) {
  while (n--) {
    x = drawChar(x, y, "0123456789ABCDEF"[v >> (4 * n) & 15]);
  }
  return x;
}
static int decimal(int x, int y, uint32_t v) {
  for (uint32_t d = 1000; d; d /= 10) {
    x = drawChar(x, y, '0' + v / d % 10);
  }
  return x;
}

static void viewer(const Region &o) {
  static bool hexView;
  uint32_t    address = o.from, last = 0;
  release();
  for (;;) {
    const uint32_t n = hexView ? 32 : 256;
    uint8_t       *b = scratch;
    for (uint32_t i = 0; i < n; i++) {
      b[i] = ((const volatile uint8_t *)address)[i]; // the RAM is live: checksum and picture come from the same copy
    }
    const uint32_t crc = ~crcAdd(crcAdd(~0u, (const uint8_t *)&address, 4), b, n);
    clear();
    int y = hexView ? 0 : 2, x = hex(0, y, address, 8);
    x = hex(x + 4, y, crc, 8);
    x = decimal(x + 4, y, (address - o.from) / n + 1);
    decimal(drawChar(x, y, '/'), y, (o.upTo - o.from) / n);
    if (hexView) {
      for (uint32_t i = 0; i < n; i++) {
        hex(i % 8 * 12, 7 + i / 8 * 6, b[i], 2);
        drawChar(97 + i % 8 * 4, 7 + i / 8 * 6, b[i]);
      }
    } else {
      rect(0, 0, 128, 1);
      rect(0, 31, 128, 1);
      for (uint32_t i = 0; i < n * 8; i++) {
        if (b[i / 8] >> (7 - i % 8) & 1) {
          pix(i % 128, (i < 1024 ? 8 : 12) + i / 128);
        }
      }
      for (int i = 0; i < 128; i++) {
        if ((i < 64 ? address : crc) >> (31 - i / 2 % 32) & 1) {
          rect(i, 17, 1, 2);
        }
      }
    }
    frame(40);
    if (k.done || idleTime() > 240000) {
      return;
    }
    if (k.click == BOTH) {
      hexView = !hexView;
      if (!hexView) {
        address -= (address - o.from) % 256;
      }
      continue;
    }
    // holding scrolls every 400 ms: about 12 video frames per screen
    uint8_t moved = k.click;
    if (k.hold && now() - last >= 400) {
      moved = k.hold;
      last  = now();
    }
    if (moved == PLUS && address + n < o.upTo) {
      address += n;
    }
    if (moved == MINUS && address > o.from) {
      address -= n;
    }
  }
}

void memoryViewer() {
  static int w;
  while (listMenu(names, 4, w) >= 0) {
    viewer(regions[w]);
  }
}
#endif
