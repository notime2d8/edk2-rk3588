/** @file
 *
 *  The USB-C port controller, FUSB302 at 0x22 on I2C8, for the novausbcpd
 *  driver, which reaches it through NovaUsbcRuntimeDxe.  The Indiedroid
 *  Nova's UsbC.asl explains the device.
 *
 *  INT_N GPIO4_A5; the VBUS switch GPIO0_A0; the SBU1/SBU2 AUX bias GPIO4_A0
 *  and GPIO4_A1.  Keep the three GpioIo in this order.
 *
 *  Copyright (c) 2026, Notime2d8
 *
 *  SPDX-License-Identifier: BSD-2-Clause-Patent
 *
 **/

Device (PDC0) {
  Name (_HID, "RKCP302D")
  Name (_UID, 0)
  Name (_STA, 0xF)
  Name (_CRS, ResourceTemplate () {
    GpioInt (Edge, ActiveLow, Exclusive, PullUp, 0, "\\_SB.GPI4") { GPIO_PIN_PA5 }
    GpioIo (Exclusive, PullNone, 0, 0, IoRestrictionOutputOnly, "\\_SB.GPI0") { GPIO_PIN_PA0 }
    GpioIo (Exclusive, PullNone, 0, 0, IoRestrictionOutputOnly, "\\_SB.GPI4") { GPIO_PIN_PA0 }
    GpioIo (Exclusive, PullNone, 0, 0, IoRestrictionOutputOnly, "\\_SB.GPI4") { GPIO_PIN_PA1 }
  })
}
