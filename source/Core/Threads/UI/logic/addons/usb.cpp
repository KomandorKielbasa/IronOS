// USB mode: the iron shows up on the PC as a serial port (CDC ACM). The PC page reads the memory live through it,
// uploads the timetable and sends the date. The system keeps running, so the variables are live. The heater is cut off in hardware.
// USB needs 48 MHz, which can not be made from the 64 MHz of IronOS, so the clock of the whole chip changes for this mode. Leaving it = restart.
//
// Protocol, 32-bit words, lowest byte first. One command = one packet:
//   PC: { A5, command, nr, 0 } address length [key data]
//       I information, R read, W write to RAM, T time (the address field holds the seconds of local time),
//       P save the timetable: the PC has written it to the buffer given by I, the address field holds the number of bytes, then the key
//       S settings and tips of a backup, L counters, M own tunes, the same way as P. Format and checks: backup.cpp, counters.cpp, tunes.cpp
//   S99: { 5A, command, nr, status } address length  data...  CRC32 of the data, number of words that could not be read (sent as 0)
//   Address and length of a read are multiples of 4. W writes only to RAM, up to 48 B, with the key. In flash this code saves only the timetable, settings, tips, counters and tunes.
#include "configuration.h"
#ifdef ADDON_USB
#include "BSP.h"
#include "Settings.h"
#include "addons.hpp"
#include "cmsis_os.h"
#include "stm32f1xx_hal.h"
#include <string.h>
typedef uint8_t  u8;
typedef uint16_t u16;
typedef uint32_t u32;
#define REG32(a) (*(volatile u32 *)(a))

// clang-format off
#define EPR(n)      REG32(0x40005C00 + 4 * (n))
#define USB_CNTR_   REG32(0x40005C40)
#define USB_ISTR_   REG32(0x40005C44)
#define USB_DADDR_  REG32(0x40005C4C)
#define USB_BTABLE_ REG32(0x40005C50)
#define PMA(a)      REG32(0x40006000 + 2 * (a))  // a: address on the USB side, even; 16 bits of each word count
#define KEY       0x5A415053u                  // "SPAZ": writes only with this word

enum { NAK = 2, VALID = 3, STALL = 1 };
enum { P0T = 0x40, P0R = 0x80, P1T = 0xC0, P1R = 0x100, P2T = 0x140 };       // buffers in the USB memory

static const u8 descDevice[18] = { 18, 1, 0x00, 2, 2, 0, 0, 64, 0x09, 0x12, 0x01, 0x00, 0x00, 1, 1, 2, 0, 1 };   // 1209:0001, a number for tests
static const u8 descConfig[67] = {
  9, 2, 67, 0, 2, 1, 0, 0x80, 50,
  9, 4, 0, 0, 1, 2, 2, 1, 0,                     // interface 0: CDC ACM control
  5, 0x24, 0, 0x10, 1,  5, 0x24, 1, 0, 1,  4, 0x24, 2, 2,  5, 0x24, 6, 0, 1,
  7, 5, 0x82, 3, 8, 0, 255,
  9, 4, 1, 0, 2, 10, 0, 0, 0,                    // interface 1: data
  7, 5, 0x01, 2, 64, 0, 0,  7, 5, 0x81, 2, 64, 0, 0 };
static const u8 descLang[4] = { 4, 3, 9, 4 };
static const u8 descName[] = { 22, 3, 'S',0,'9',0,'9',0,' ',0,'m',0,'e',0,'m',0,'o',0,'r',0,'y',0 };

static u8 enabled, usbAddress, configured, lineCoding[7], lineCodingDue;
static const u8 *ep0; static u16 ep0count; static u8 ep0status;
static volatile u16 resetCount, setupCount, errorCount;   // diagnostics for the screen, until the PC finishes the configuration

static struct { volatile u32 pos, words; u32 header[3], crc, badWords; volatile u8 busy, zero; } sending;   // the reply being sent
volatile u32 usbBytes;                           // counter for the screen
static u32 info[9];                              // "S99U", kind (2 = IronOS), build date, clock, timetable buffer, its size, state of the save, time: bit 0 set, 1 stored in the DS3231, 2 storing failed; features: bit 0 backup, 1 tip page, 2 counters, 3 own tunes, from 8 number of settings
static volatile u32 newTime, newLength;   // newLength: bytes waiting in the buffer, their kind in newKind
static volatile u8 newKind;

static void state(int n, u32 mask, u32 wants) {   // STAT_RX (0x3000) or STAT_TX (0x30): writing 1 toggles the bits
  u32 v = EPR(n); EPR(n) = (v & 0x070F) | 0x8080 | ((v ^ wants) & mask);
}
static void tx(int n, int s) { state(n, 0x0030, s << 4); }
static void rx(int n, int s) { state(n, 0x3000, s << 12); }

static void toPMA(u32 a, const u8 *p, u32 n) { for (u32 i = 0; i < n; i += 2) PMA(a + i) = p[i] | (i + 1 < n ? p[i + 1] << 8 : 0); }
static void fromPMA(u8 *p, u32 a, u32 n) { for (u32 i = 0; i < n; i++) p[i] = PMA(a + (i & ~1u)) >> (i & 1 ? 8 : 0); }

static void ep0send(void) {
  u32 n = ep0count > 64 ? 64 : ep0count;
  toPMA(P0T, ep0, n); PMA(2) = n; ep0 += n; ep0count -= n;
  if (n < 64) ep0status = 0;
  tx(0, VALID);
}

// A word of memory; 0 = can not be read. The bus error is caught here
#define SCB_CCR_ REG32(0xE000ED14)
#define SCB_CFSR_ REG32(0xE000ED28)
#define SYNCH() __asm__ volatile("dsb\n isb" ::: "memory")
static int readWord(u32 a, u32 *v) {
  *v = 0;
  int ok = (a - 0x08000000 < 0x20000) || (a - 0x20000000 < 0x5000) || (a - 0x1FFFF000 < 0x810) || a == 0xE0042000
        || (a - 0x40000000 < 0x23400 && a != 0x4001244C);        // not ADC1_DR: reading it would clear a measurement in progress
  if (!ok) return 0;
  u32 ccr = SCB_CCR_;
  __asm__ volatile("cpsid f");
  SCB_CCR_ = ccr | 1u << 8; SCB_CFSR_ = 0xFF00; SYNCH();
  u32 w = REG32(a); SYNCH();
  ok = !(SCB_CFSR_ & 0xFF00);
  SCB_CFSR_ = 0xFF00; SCB_CCR_ = ccr; SYNCH();
  __asm__ volatile("cpsie f");
  if (ok) *v = w;
  return ok;
}

static void sendPacket(void) {
  u32 n = 0, lastWord = sending.words + 5;
  for (; n < 64 && sending.pos < lastWord; n += 4, sending.pos++) {
    u32 i = sending.pos, w;
    if (i < 3) w = sending.header[i];
    else if (i < sending.words + 3) { if (!readWord(sending.header[1] + (i - 3) * 4, &w)) sending.badWords++; sending.crc = crcAdd(sending.crc, (u8 *)&w, 4); }
    else w = i == sending.words + 3 ? ~sending.crc : sending.badWords;
    PMA(P1T + n) = w & 0xFFFF; PMA(P1T + n + 2) = w >> 16;
  }
  if (!n && !sending.zero) { sending.busy = 0; return; }
  sending.zero = n == 64;                            // a full packet is always followed by another one, even an empty one
  sending.busy = 1; usbBytes += n;
  PMA(8 + 2) = n; tx(1, VALID);
}

static bool canSave(u32 what) {                        // the saves from the buffer that this build has
#ifdef ADDON_TIMETABLE
  if (what == 'P') return true;
#endif
#ifdef ADDON_BACKUP
  if (what == 'S') return true;
#ifdef ADDON_COUNTERS
  if (what == 'L') return true;
#endif
#endif
#ifdef ADDON_OWNTUNES
  if (what == 'M') return true;
#endif
  return false;
}

static const char *saveNew(u32 what, u32 n, bool &ok) { // in the GUI thread; each save checks the data itself before it erases a page
  switch (what) {
#ifdef ADDON_TIMETABLE
  case 'P': ok = timetableSave(scratch, n); return ok ? TR("Plan lekcji zapisany", "Timetable saved") : TR("Błąd zapisu planu", "Timetable not saved");
#endif
#ifdef ADDON_BACKUP
  case 'S': ok = backupRestore(scratch, n); return ok ? TR("Kopia przywrócona", "Backup restored") : TR("Kopia odrzucona", "Backup rejected");
#ifdef ADDON_COUNTERS
  case 'L': ok = countersRestore(scratch, n); return ok ? TR("Liczniki przywrócone", "Counters restored") : TR("Liczniki odrzucone", "Counters rejected");
#endif
#endif
#ifdef ADDON_OWNTUNES
  case 'M': ok = tunesSave(scratch, n); return ok ? TR("Melodie zapisane", "Tunes saved") : TR("Melodie odrzucone", "Tunes rejected");
#endif
  default: ok = false; return nullptr;
  }
}

static void command(u32 n) {
  u32 b[16];
  if (n > 64) n = 64;
  fromPMA((u8 *)b, P1R, n);
  if (n < 12 || (b[0] & 0xFF) != 0xA5) return;
  u32 cmd = b[0] >> 8 & 0xFF, a = b[1], d = b[2], st = 0, count = 0;
#ifdef ADDON_TIMETABLE
  if (cmd == 'T') newTime = a;
  else
#endif
  if (canSave(cmd)) { if (n == 16 && b[3] == KEY && a && a <= sizeof scratch && info[6] != 1) { info[6] = 1; newKind = cmd; newLength = a; } else st = 2; }
  else
  if (cmd == 'I') { a = (u32)info; count = sizeof info; }
  else if ((a | d) & 3) st = 1;
  else if (cmd == 'R') { if (d && d <= 0x20000) count = d; else st = 1; }
  else if (cmd == 'W') {
    if (!d || d > 48 || n != 16 + d || b[3] != KEY || a < 0x20000000 || a > 0x20005000 - d) st = 2;
    else { for (u32 i = 0; i < d / 4; i++) REG32(a + 4 * i) = b[4 + i]; count = d; }        // reply: read back what was written
  }
  else st = 3;
  sending.header[0] = 0x5A | (b[0] & 0xFFFF00) | st << 24; sending.header[1] = a; sending.header[2] = count;
  sending.pos = 0; sending.words = count / 4; sending.crc = ~0u; sending.badWords = 0; sending.zero = 0;
  if (!sending.busy) sendPacket();                // if something is still being sent, the new reply starts after the current packet
}

static void setup(void) {
  setupCount++;
  u8 s[8]; fromPMA(s, P0R, 8);
  u32 typ = s[0], what = s[1], val = s[2] | s[3] << 8, len = s[6] | s[7] << 8;
  static u8 reply[2];
  const u8 *p = 0; u32 n = 0; int ok = 1;
  lineCodingDue = 0;
  if (typ == 0x80 && what == 6) {                  // GET_DESCRIPTOR
    if (val == 0x100)      { p = descDevice; n = sizeof descDevice; }
    else if (val == 0x200) { p = descConfig; n = sizeof descConfig; }
    else if (val == 0x300) { p = descLang; n = sizeof descLang; }
    else if (val == 0x301 || val == 0x302) { p = descName; n = sizeof descName; }
    else ok = 0;
  }
  else if (typ == 0x00 && what == 5) usbAddress = val & 127;
  else if (typ == 0x00 && what == 9) {             // SET_CONFIGURATION: data endpoints from scratch, DATA0
    configured = val; sending.busy = 0; sending.pos = sending.words + 5; sending.zero = 0;
    for (int e = 1; e < 3; e++) { u32 v = EPR(e); EPR(e) = (v & 0x070F) | 0x8080 | (v & 0x4040); }
    rx(1, configured ? VALID : 0); tx(1, configured ? NAK : 0); tx(2, configured ? NAK : 0);
  }
  else if (typ == 0x80 && what == 8) { reply[0] = configured; p = reply; n = 1; }
  else if ((typ & 0xFC) == 0x80 && what == 0) { reply[0] = 0; p = reply; n = 2; }        // GET_STATUS
  else if (typ == 0x02 && what == 1) {             // CLEAR_FEATURE(HALT): DATA0
    int e = s[4] & 15; u32 v = EPR(e);
    if (e == 1 || e == 2) EPR(e) = (v & 0x070F) | 0x8080 | (v & (s[4] & 0x80 ? 0x40 : 0x4000));
  }
  else if (typ == 0x01 && what == 11) {}           // SET_INTERFACE
  else if (typ == 0xA1 && what == 0x21) { p = lineCoding; n = 7; }
  else if (typ == 0x21 && what == 0x20) { lineCodingDue = 1; rx(0, VALID); return; }    // SET_LINE_CODING: data first
  else if (typ == 0x21 && what == 0x22) {}         // SET_CONTROL_LINE_STATE
  else ok = 0;
  if (!ok) { tx(0, STALL); rx(0, STALL); return; }
  ep0 = p; ep0count = n > len ? len : n; ep0status = n < len;
  ep0send();
  rx(0, VALID);
}

void usbInterrupt(void) {                        // from USB_LP_CAN1_RX0_IRQHandler
  u32 is;
  while ((is = USB_ISTR_) & 0x8000) {             // transfer finished
    int e = is & 15; u32 v = EPR(e);
    if (v & 0x8000) {
      EPR(e) = (v & 0x070F) | 0x0080;
      if (e == 0) {
        if (v & 0x0800) setup();
        else {
          if (lineCodingDue) { fromPMA(lineCoding, P0R, 7); lineCodingDue = 0; ep0count = 0; ep0status = 0; ep0send(); }
          rx(0, VALID);
        }
      } else { command(PMA(8 + 6) & 0x3FF); rx(1, VALID); }
    }
    if (v & 0x0080) {
      EPR(e) = (EPR(e) & 0x070F) | 0x8000;
      if (e == 0) {
        if (usbAddress && !(ep0count || ep0status)) { USB_DADDR_ = 0x80 | usbAddress; usbAddress = 0; }
        if (ep0count || ep0status) ep0send();
      } else if (e == 1) sendPacket();
    }
  }
  if (is & 0x2000) { USB_ISTR_ = ~0x2000u & 0xFFFF; errorCount++; }
  if (is & 0x0400) {                             // RESET from the PC
    resetCount++;
    USB_ISTR_ = ~0x0400u & 0xFFFF;
    USB_BTABLE_ = 0; configured = usbAddress = lineCodingDue = 0; ep0count = ep0status = 0;
    sending.busy = 0; sending.pos = sending.words + 5; sending.zero = 0;
    PMA(0) = P0T; PMA(2) = 0; PMA(4) = P0R; PMA(6) = 0x8400;         // 0x8400: room for 64 B
    PMA(8) = P1T; PMA(10) = 0; PMA(12) = P1R; PMA(14) = 0x8400;
    PMA(16) = P2T; PMA(18) = 0; PMA(20) = P2T; PMA(22) = 0;
    EPR(0) = 0x0200; EPR(1) = 0x0001; EPR(2) = 0x0602;               // after a reset the registers are zero
    tx(0, NAK); rx(0, VALID);
    USB_DADDR_ = 0x80;
  }
  USB_ISTR_ = 0x2400;                             // the rest (suspend) does not matter; a RESET or error that came just now stays
}

static void clock48(void) {                       // HSI/2 = 4 MHz, x12. All prescalers so that SysTick, TIM1 and TIM2 keep their timing
  taskENTER_CRITICAL();
  RCC->CFGR &= ~3u; while (RCC->CFGR & 12) {}
  RCC->CR &= ~RCC_CR_PLLON; while (RCC->CR & RCC_CR_PLLRDY) {}
  u32 c = RCC->CFGR & ~(RCC_CFGR_PLLMULL | RCC_CFGR_USBPRE | RCC_CFGR_PPRE1);
  RCC->CFGR = c | RCC_CFGR_PLLMULL12 | RCC_CFGR_USBPRE | RCC_CFGR_PPRE1_DIV2;      // USB needs APB1 of at least 8 MHz
  RCC->CR |= RCC_CR_PLLON; while (!(RCC->CR & RCC_CR_PLLRDY)) {}
  RCC->CFGR |= 2; while ((RCC->CFGR & 12) != 8) {}
  SystemCoreClock = 48000000;
  SysTick->LOAD = 48000 - 1; SysTick->VAL = 0;
  TIM1->PSC = (TIM1->PSC + 1) * 48 / 64 - 1;     // on APB2
  TIM2->PSC = (TIM2->PSC + 1) * 6 - 1;           // timer clocks on APB1: were 8 MHz, now 48 MHz
  taskEXIT_CRITICAL();
}

// PA8 = 1 connects the data lines of the socket to the MCU (checked on an iron 2026-12-24). IronOS keeps it at 0.
static void usbLines(bool enable) { GPIOA->BSRR = enable ? 1u << 8 : 1u << 24; }

static void dplus(bool attach) {                 // PA13 as in the bootloader: input with pull-up = connected, zero = disconnected
  GPIOA->BSRR = attach ? 1u << 13 : 1u << 29;
  GPIOA->CRH = (GPIOA->CRH & ~(15u << 20)) | (attach ? 8u : 3u) << 20;
}

static void start(void) {
  TIM4->CCR3 = 0;
  TIM4->CCER &= ~TIM_CCER_CC3E;                   // take the PWM off the heater pin, not just duty 0
  memset(scratch, 0, sizeof scratch);
  info[0] = 0x55393953; info[1] = 2; info[2] = ADDONS_DATE_NR; info[3] = 48000000;
  info[4] = (u32)scratch; info[5] = TIMETABLE_SIZE; info[6] = 0; info[7] = 0;
  info[8] = SettingsOptions::SettingsOptionsLength << 8;
#ifdef ADDON_BACKUP
  info[8] |= 1;
#endif
#ifdef ADDONS_TIPS
  info[8] |= 2;
#endif
#ifdef ADDON_COUNTERS
  info[8] |= 4;
#endif
#ifdef ADDON_OWNTUNES
  info[8] |= 8;
#endif
  usbBytes = 0; configured = 0; resetCount = setupCount = errorCount = 0; newTime = newLength = 0;
  clock48();
  __HAL_RCC_AFIO_CLK_ENABLE();
  __HAL_AFIO_REMAP_SWJ_DISABLE();                // PA13 as an ordinary pin (the bootloader does the same)
  dplus(false); usbLines(true); osDelay(150);
  __HAL_RCC_USB_CLK_ENABLE();
  USB_CNTR_ = 1; osDelay(2);                      // transceiver power, still in reset
  USB_CNTR_ = 0; USB_ISTR_ = 0; USB_BTABLE_ = 0;
  USB_CNTR_ = 0xA400;                             // interrupts: transfer, error and reset
  NVIC_SetPriority(USB_LP_CAN1_RX0_IRQn, 6);
  NVIC_EnableIRQ(USB_LP_CAN1_RX0_IRQn);
  dplus(true);
}

void usbMode() {
  if (!gameInfo(TR("TRYB USB", "USB MODE"), TR("Podłącz do PC, klik.", "Connect to PC, click."), "Program: S99_memory", TR("Wyjście = restart", "Exit = restart"))) return;
  const char *desc = nullptr;
  start();
  release();
  do {
    if (newTime) {
      const u32 c = newTime; newTime = 0;
      timeSet(c); info[7] = rtcWrite(c) ? 3 : rtcFound() ? 5 : 1;
    }
    if (newLength) { const u32 n = newLength; newLength = 0; bool ok; desc = saveNew(newKind, n, ok); info[6] = ok ? 2 : 3; }
    clear();
    textCentred(0, TR("TRYB USB, bez grzania", "USB MODE, heater off")); invert(0, 0, 128, 8);
    drawText(0, 8, configured ? TR("Połączono z PC", "Connected to the PC") : TR("Czekam na PC...", "Waiting for the PC..."));
    if (configured && desc) drawText(0, 16, desc);
    else if (configured) drawText(number(drawText(0, 16, TR("Wysłano: ", "Sent: ")), 16, usbBytes / 1024), 16, " KB");
    else {                                       // RESET, SETUP, errors: shows how far the enumeration got
      int x = number(drawText(0, 16, "R"), 16, resetCount);
      x = number(drawText(x + 6, 16, "S"), 16, setupCount);
      number(drawText(x + 6, 16, "E"), 16, errorCount);
    }
    drawText(0, 24, TR("trzymaj oba: koniec", "hold both: quit"));
    frame(50);
  } while (!k.done && (configured || idleTime() < 300000));
  NVIC_DisableIRQ(USB_LP_CAN1_RX0_IRQn);
  dplus(false); usbLines(false);
  USB_CNTR_ = 3;
  restart();
}
#endif
