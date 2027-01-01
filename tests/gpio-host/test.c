/* Which register and which bits GpioLib writes for a pin's pull and drive
 * strength, against the tables of Linux' pinctrl-rockchip.c.
 *
 * SPDX-License-Identifier: BSD-2-Clause-Patent */
#include "../../edk2-rockchip/Silicon/Rockchip/RK3588/Library/GpioLib/GpioLib.c"

int  printf (const char *, ...);

static UINTN   at;
static UINT32  is;
static int     writes, fails;

UINT32 MmioWrite32 (UINTN a, UINT32 v) { at = a; is = v; writes++; return v; }
UINT32 MmioRead32 (UINTN a) { return 0; }
BOOLEAN DebugPrintEnabled (VOID) { return FALSE; }
BOOLEAN DebugPrintLevelEnabled (CONST UINTN l) { return FALSE; }
VOID DebugPrint (UINTN l, CONST CHAR8 *f, ...) { }
BOOLEAN DebugAssertEnabled (VOID) { return FALSE; }
VOID DebugAssert (CONST CHAR8 *f, UINTN l, CONST CHAR8 *d) { }

enum { A0 = 0, A4 = 4, B0 = 8, B4 = 12, B5 = 13, C0 = 16, C2 = 18, C4 = 20, D0 = 24, D4 = 28 };
enum { PMU1 = 0xFD5F0000, PMU2 = 0xFD5F4000, V14 = 0xFD5F9000, V35 = 0xFD5FA000, V2 = 0xFD5FB000, V6 = 0xFD5FC000, EMMC = 0xFD5FD000 };
typedef struct { int bank, pin; UINT32 reg; } ROW;

static const ROW  pull[] = {
  { 0, A0, PMU1 + 0x20 }, { 0, B0, PMU1 + 0x24 }, { 0, B5, PMU2 + 0x28 }, { 0, C0, PMU2 + 0x2C }, { 0, D0, PMU2 + 0x30 },
  { 1, A0, V14 + 0x110 }, { 2, A0, EMMC + 0x120 }, { 2, A4, V35 + 0x120 }, { 2, B0, V35 + 0x124 }, { 2, D0, EMMC + 0x12C },
  { 3, A0, V35 + 0x130 }, { 4, A0, V6 + 0x140 }, { 4, C2, V35 + 0x148 }, { 4, D0, V2 + 0x14C }, { 5 }
};
static const ROW  drive[] = {
  { 0, A0, PMU1 + 0x10 }, { 0, B4, PMU2 + 0x14 }, { 1, A0, V14 + 0x20 }, { 2, A0, EMMC + 0x40 }, { 2, A4, V35 + 0x44 },
  { 2, D0, EMMC + 0x58 }, { 3, A0, V35 + 0x60 }, { 4, A0, V6 + 0x80 }, { 4, C2, V35 + 0x90 }, { 4, C4, V35 + 0x94 },
  { 4, D0, V2 + 0x98 }, { 5 }
};

static void check (const char *what, const ROW *t, int bank, int pin, int perReg, int bits, UINT32 value)
{
  const ROW  *r = t;
  int        i, shift = pin % perReg * bits;
  UINT32     reg;

  for (i = 0; t[i].bank <= bank && t[i].bank < 5; i++) {
    if (t[i].bank == bank && t[i].pin <= pin) r = &t[i];
  }
  reg = r->reg + (pin / perReg - r->pin / perReg) * 4;
  if (writes != 1 || at != reg || is != ((((1U << bits) - 1) << shift << 16) | value << shift)) {
    fails++;
    printf ("FAIL GPIO%d_%c%d %s: %d writes, 0x%lx = 0x%08x, not at 0x%x\n", bank, 'A' + pin / 8, pin % 8, what, writes, (unsigned long)at, is, reg);
  }
  writes = 0;
}

int main (void)
{
  int  bank, pin;

  for (bank = 0; bank < 5; bank++) {
    for (pin = 0; pin < 32; pin++) {
      GpioPinSetPull (bank, pin, GPIO_PIN_PULL_UP);
      check ("pull", pull, bank, pin, 8, 2, 3);
      GpioPinSetDrive (bank, pin, GPIO_PIN_DRIVE_2);
      check ("drive", drive, bank, pin, 4, 4, 2);
    }
  }
  printf ("gpio-host: %d failed\n", fails);
  return fails != 0;
}
