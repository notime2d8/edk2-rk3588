/** @file
 *
 *  ODROID-M2 USB-C port (USBDP PHY0, DRD0) for UsbDpPhyDxe: the Indiedroid
 *  Nova's UsbcPortLib with this board's pins (rk3588s-odroid-m2.dts):
 *
 *    FUSB302 at 0x22 on I2C8 (M2: GPIO1_D6 SCL, GPIO1_D7 SDA), next to the
 *      PCF8563 RTC at 0x51; INT_N on GPIO4_A5.
 *    VBUS: vcc5v0_usb3_typec, enable GPIO0_A0 active high.
 *    SBU1/SBU2 biased by GPIO4_A0 and GPIO4_A1.
 *
 *  Copyright (c) 2026, Notime2d8
 *  Based on the TaishanPi 4M's UsbcPortLib,
 *  Copyright (c) 2026, Ga Hing Woo <gahing@gahingwoo.com>
 *
 *  SPDX-License-Identifier: BSD-2-Clause-Patent
 *
 **/

#include <Base.h>
#include <Library/GpioLib.h>
#include <Library/IoLib.h>
#include <Library/PcdLib.h>
#include <Library/RockchipPlatformLib.h>
#include <Library/UsbcPortLib.h>
#include <Soc.h>

#define M2_TYPEC_VBUS_BANK  0
#define M2_TYPEC_VBUS_PIN   GPIO_PIN_PA0
#define M2_CRU_CLKGATE_CON(n)  (0xFD7C0800 + (n) * 4)
#define M2_CC_INT_BANK      4
#define M2_CC_INT_PIN       GPIO_PIN_PA5
#define M2_SBU_BANK         4
#define M2_SBU1_DC_PIN      GPIO_PIN_PA0
#define M2_SBU2_DC_PIN      GPIO_PIN_PA1
#define M2_HDMI_HPD_BANK    1
#define M2_HDMI_HPD_PIN     GPIO_PIN_PA5      // hdmim0_tx0_hpd

STATIC
VOID
EFIAPI
M2UsbcInit (
  VOID
  )
{
  //
  // pclk_i2c8 CLKGATE_CON(10) bit 15, clk_i2c8 CLKGATE_CON(11) bit 7
  // (clk-rk3588.c); this runs before I2cDxe may have opened them.
  //
  MmioWrite32 (M2_CRU_CLKGATE_CON (10), BIT15 << 16);
  MmioWrite32 (M2_CRU_CLKGATE_CON (11), BIT7 << 16);
  I2cIomux (8);

  GpioPinSetFunction (M2_SBU_BANK, M2_SBU1_DC_PIN, 0);
  GpioPinSetFunction (M2_SBU_BANK, M2_SBU2_DC_PIN, 0);
  GpioPinWrite (M2_SBU_BANK, M2_SBU1_DC_PIN, FALSE);
  GpioPinWrite (M2_SBU_BANK, M2_SBU2_DC_PIN, FALSE);
  GpioPinSetDirection (M2_SBU_BANK, M2_SBU1_DC_PIN, GPIO_PIN_OUTPUT);
  GpioPinSetDirection (M2_SBU_BANK, M2_SBU2_DC_PIN, GPIO_PIN_OUTPUT);

  GpioPinSetFunction (M2_TYPEC_VBUS_BANK, M2_TYPEC_VBUS_PIN, 0);

  // INT_N, an open-drain output of the FUSB302
  GpioPinSetFunction (M2_CC_INT_BANK, M2_CC_INT_PIN, 0);
  GpioPinSetDirection (M2_CC_INT_BANK, M2_CC_INT_PIN, GPIO_PIN_INPUT);
}

STATIC
VOID
EFIAPI
M2UsbcVbusSet (
  IN BOOLEAN  On
  )
{
  GpioPinWrite (M2_TYPEC_VBUS_BANK, M2_TYPEC_VBUS_PIN, On);
  GpioPinSetDirection (M2_TYPEC_VBUS_BANK, M2_TYPEC_VBUS_PIN, GPIO_PIN_OUTPUT);
}

STATIC
BOOLEAN
EFIAPI
M2UsbcVbusGet (
  VOID
  )
{
  return GpioPinReadActual (M2_TYPEC_VBUS_BANK, M2_TYPEC_VBUS_PIN);
}

STATIC
VOID
EFIAPI
M2UsbcSbuSet (
  IN BOOLEAN  Sbu1,
  IN BOOLEAN  Sbu2
  )
{
  GpioPinWrite (M2_SBU_BANK, M2_SBU1_DC_PIN, Sbu1);
  GpioPinWrite (M2_SBU_BANK, M2_SBU2_DC_PIN, Sbu2);
}

//
// The pin's level reads the same whether HdmiTxIomux gave it to HDMI yet.
//
STATIC
BOOLEAN
EFIAPI
M2UsbcOtherDisplay (
  VOID
  )
{
  return GpioPinReadActual (M2_HDMI_HPD_BANK, M2_HDMI_HPD_PIN);
}

STATIC USBC_PORT  mM2Usbc = {
  {
    0,                  // I2cBase, I2C_BASE (8), set below
    0,                  // ClkHz: PcdI2cClockFrequency (clk_i2c8)
    0,                  // no CRU mux to switch
    0,
    0,
    "ODROID-M2 USB-C",
    1500,               // a 5 V 3 A source in the DTS; the switch is not known
    TRUE                // VCONN offered
  },
  M2UsbcInit,
  M2UsbcVbusSet,
  M2UsbcVbusGet,
  M2UsbcSbuSet,
  TRUE,                 // VbusForOs
  M2UsbcOtherDisplay
};

CONST USBC_PORT *
EFIAPI
UsbcPortGet (
  IN UINT32  UsbDpPhyId
  )
{
  if (UsbDpPhyId != 0) {
    return NULL;
  }

  mM2Usbc.Fusb302.I2cBase = I2C_BASE (8);
  mM2Usbc.Fusb302.ClkHz   = FixedPcdGet32 (PcdI2cClockFrequency);
  return &mM2Usbc;
}
