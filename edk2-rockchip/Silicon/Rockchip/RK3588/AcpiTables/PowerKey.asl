/** @file
 *
 *  Secondary System Description Table (SSDT): the RK806's power key as the
 *  OS's power button.
 *
 *  The button is on the PMIC's PWRON pin, and the PMIC pulls GPIO0_A7 low
 *  until its interrupt is cleared.  BL31 owns the PMIC, so the driver
 *  (woa-rockchip rk806pwrkey) reads and clears it with RK_SIP_POWER_KEY
 *  (RK3588PowerKey.h).  AML cannot make that call, so this is not a
 *  PNP0C0C button.
 *
 *  AcpiPlatformDxe installs it only when BL31 has the call and finds the
 *  RK806 (PcdAcpiPowerKeySupported).
 *
 *  Copyright (c) 2026, Notime2d8
 *
 *  SPDX-License-Identifier: BSD-2-Clause-Patent
 *
 **/

DefinitionBlock ("PowerKey.aml", "SSDT", 2, "RKCP  ", "RKPWRKEY", 1)
{
  External (\_SB.GPI0, DeviceObj)

  Scope (\_SB) {
    Device (PWRK) {
      Name (_HID, "RKCP806C")
      Name (_UID, 0)
      Name (_CRS, ResourceTemplate () {
        GpioInt (Level, ActiveLow, Exclusive, PullUp, 0x0000,
                 "\\_SB.GPI0", 0x00, ResourceConsumer, ,) { 7 }
      })
      Method (_STA) { Return (0xF) }
    }
  }
}
