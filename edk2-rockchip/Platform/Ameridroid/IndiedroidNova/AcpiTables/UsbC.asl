/** @file
 *
 *  The USB-C port controller, FUSB302BMPX U2602 at 0x22 on I2C6, for the
 *  novausbcpd driver (woa-rockchip's rkusbcpd for this board): PD,
 *  DisplayPort Alt Mode, plug orientation and hot-plug under Windows.
 *
 *  Not a child of I2C6 and no I2cSerialBus: that bus is the firmware's
 *  (hidden in Dsdt.asl) because of the clock chip.  The driver reaches the
 *  chip through NovaUsbcRuntimeDxe.  Not RKCP0302, which rkusbcpd binds and
 *  would want the bus.
 *
 *  INT_N (CC_INT0_L) GPIO0_C4; the VBUS switch TYPEC5V_PWREN_H GPIO4_A5;
 *  the SBU1/SBU2 AUX bias GPIO4_A0 and GPIO4_A1.  Keep the three GpioIo in
 *  this order: the driver takes them as VBUS, SBU1, SBU2.
 *
 *  The USBDP PHY, its GRFs and the CRU are not listed as memory: they are
 *  shared with the display driver, whose device does not list them either,
 *  and claiming them could only make a resource conflict.  Their addresses
 *  are fixed for the RK3588 and the driver has them.
 *
 *  There only with "USB-C DisplayPort" Enabled in setup; AcpiPlatformDxe
 *  sets _STA to 0 otherwise.  Keep _STA a plain Name.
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
    GpioInt (Edge, ActiveLow, Exclusive, PullUp, 0, "\\_SB.GPI0") { GPIO_PIN_PC4 }
    GpioIo (Exclusive, PullNone, 0, 0, IoRestrictionOutputOnly, "\\_SB.GPI4") { GPIO_PIN_PA5 }
    GpioIo (Exclusive, PullNone, 0, 0, IoRestrictionOutputOnly, "\\_SB.GPI4") { GPIO_PIN_PA0 }
    GpioIo (Exclusive, PullNone, 0, 0, IoRestrictionOutputOnly, "\\_SB.GPI4") { GPIO_PIN_PA1 }
  })
}
