/** @file
 *
 *  Indiedroid Nova USB-C port (USBDP PHY0, DRD0) for UsbDpPhyDxe.
 *
 *  From the mainline device tree (rk3588s-indiedroid-nova.dts, typec-portc@22,
 *  vbus5v0_typec and usbdp_phy0):
 *
 *    FUSB302 at 0x22 on I2C6 (M3: GPIO4_B1 SCL, GPIO4_B0 SDA), next to the
 *      HYM8563 RTC at 0x51; INT_N on GPIO0_C4 (10k pull-up on the board),
 *      polled here, an interrupt for the Windows driver.
 *    VBUS: vbus5v0_typec, enable GPIO4_A5 active high, from vcc5v0_usb.
 *    SBU1/SBU2 to DP0_AUXP/N, biased by GPIO4_A0 (sbu1-dc-gpios) and
 *      GPIO4_A1 (sbu2-dc-gpios).
 *
 *  I2C6 stays with the firmware's runtime RTC; the Windows driver for this
 *  port (novausbcpd) goes through NovaUsbcRuntimeDxe.  Windows may run
 *  without it, so VbusForOs is set: an empty port is handed over with VBUS
 *  on, as this board always did, and a device plugged in later gets power,
 *  in the orientation PcdDp0LaneMux has.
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

#define NOVA_TYPEC_VBUS_BANK  4
#define NOVA_TYPEC_VBUS_PIN   GPIO_PIN_PA5
#define NOVA_CRU_CLKGATE_CON(n)  (0xFD7C0800 + (n) * 4)
#define NOVA_CC_INT_BANK      0
#define NOVA_CC_INT_PIN       GPIO_PIN_PC4
#define NOVA_SBU_BANK         4
#define NOVA_SBU1_DC_PIN      GPIO_PIN_PA0
#define NOVA_SBU2_DC_PIN      GPIO_PIN_PA1
#define NOVA_HDMI_HPD_BANK    1
#define NOVA_HDMI_HPD_PIN     GPIO_PIN_PA5      // hdmim0_tx0_hpd

STATIC
VOID
EFIAPI
NovaUsbcInit (
  VOID
  )
{
  //
  // pclk_i2c6 CLKGATE_CON(10) bit 13, clk_i2c6 CLKGATE_CON(11) bit 5
  // (clk-rk3588.c); this runs before I2cDxe may have opened them.
  //
  MmioWrite32 (NOVA_CRU_CLKGATE_CON (10), BIT13 << 16);
  MmioWrite32 (NOVA_CRU_CLKGATE_CON (11), BIT5 << 16);
  I2cIomux (6);

  GpioPinSetFunction (NOVA_SBU_BANK, NOVA_SBU1_DC_PIN, 0);
  GpioPinSetFunction (NOVA_SBU_BANK, NOVA_SBU2_DC_PIN, 0);
  GpioPinWrite (NOVA_SBU_BANK, NOVA_SBU1_DC_PIN, FALSE);
  GpioPinWrite (NOVA_SBU_BANK, NOVA_SBU2_DC_PIN, FALSE);
  GpioPinSetDirection (NOVA_SBU_BANK, NOVA_SBU1_DC_PIN, GPIO_PIN_OUTPUT);
  GpioPinSetDirection (NOVA_SBU_BANK, NOVA_SBU2_DC_PIN, GPIO_PIN_OUTPUT);

  GpioPinSetFunction (NOVA_TYPEC_VBUS_BANK, NOVA_TYPEC_VBUS_PIN, 0);

  // INT_N, an open-drain output of the FUSB302
  GpioPinSetFunction (NOVA_CC_INT_BANK, NOVA_CC_INT_PIN, 0);
  GpioPinSetDirection (NOVA_CC_INT_BANK, NOVA_CC_INT_PIN, GPIO_PIN_INPUT);
}

STATIC
VOID
EFIAPI
NovaUsbcVbusSet (
  IN BOOLEAN  On
  )
{
  GpioPinWrite (NOVA_TYPEC_VBUS_BANK, NOVA_TYPEC_VBUS_PIN, On);
  GpioPinSetDirection (NOVA_TYPEC_VBUS_BANK, NOVA_TYPEC_VBUS_PIN, GPIO_PIN_OUTPUT);
}

STATIC
BOOLEAN
EFIAPI
NovaUsbcVbusGet (
  VOID
  )
{
  return GpioPinReadActual (NOVA_TYPEC_VBUS_BANK, NOVA_TYPEC_VBUS_PIN);
}

STATIC
VOID
EFIAPI
NovaUsbcSbuSet (
  IN BOOLEAN  Sbu1,
  IN BOOLEAN  Sbu2
  )
{
  GpioPinWrite (NOVA_SBU_BANK, NOVA_SBU1_DC_PIN, Sbu1);
  GpioPinWrite (NOVA_SBU_BANK, NOVA_SBU2_DC_PIN, Sbu2);
}

//
// The pin's level reads the same whether HdmiTxIomux gave it to HDMI yet.
//
STATIC
BOOLEAN
EFIAPI
NovaUsbcOtherDisplay (
  VOID
  )
{
  return GpioPinReadActual (NOVA_HDMI_HPD_BANK, NOVA_HDMI_HPD_PIN);
}

STATIC USBC_PORT  mNovaUsbc = {
  {
    0,                  // I2cBase, I2C_BASE (6), set below
    0,                  // ClkHz: PcdI2cClockFrequency (clk_i2c6)
    0,                  // no CRU mux to switch
    0,
    0,
    "Nova USB-C",
    1500,               // a 5 V 3 A source in the DTS; the switch is not known
    TRUE                // VCONN offered
  },
  NovaUsbcInit,
  NovaUsbcVbusSet,
  NovaUsbcVbusGet,
  NovaUsbcSbuSet,
  TRUE,                 // VbusForOs
  NovaUsbcOtherDisplay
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

  mNovaUsbc.Fusb302.I2cBase = I2C_BASE (6);
  mNovaUsbc.Fusb302.ClkHz   = FixedPcdGet32 (PcdI2cClockFrequency);
  return &mNovaUsbc;
}
