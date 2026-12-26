/** @file
 *
 *  [DSDT] Indiedroid Nova Bluetooth: the RTL8821CS module's Bluetooth core
 *  on UART9, Three-wire UART (H5) transport, for the rtkh5bt driver
 *  (ported from the RG Vita Pro, edk2-rk3576), which binds RKCP8821.
 *
 *  Windows has no SerCx2 driver for the RK3588's DesignWare UART, so there
 *  is no UART device with the radio behind a UartSerialBusV2 connection:
 *  the Bluetooth device claims UART9's registers and interrupt and its
 *  driver runs the UART itself.
 *
 *  From rk3588-base.dtsi (uart9: serial@febc0000, GIC_SPI 340, reg-shift 2,
 *  reg-io-width 4) and rk3588s-indiedroid-nova.dts (&uart9 with the
 *  uart9m2 pins, RTS/CTS; bluetooth "realtek,rtl8821cs-bt": enable-gpios
 *  GPIO0 PD4, device-wake-gpios GPIO0 PC6, host-wake-gpios GPIO0 PC5).
 *
 *  Resources, in the order the driver expects them:
 *    0  Memory     UART9 registers
 *    1  Interrupt  UART9, SPI 340 = GSIV 372, level high
 *    2  GpioIo     BT_REG_ON, GPIO0 PD4, output, active high
 *    3  GpioIo     BT_WAKE, GPIO0 PC6, output, active high
 *
 *  HOST_WAKE is not declared: the driver does not let the module sleep.
 *  RockchipPlatformLib.c sets the pins and the 24 MHz UART clock.
 *
 *  Linux is not affected: it boots from the device tree.
 *
 *  Copyright (c) 2026, Notime2d8
 *
 *  SPDX-License-Identifier: BSD-2-Clause-Patent
 *
 **/

Device (BTH0) {
  Name (_HID, "RKCP8821")
  Name (_UID, 0)
  Name (_DDN, "RTL8821CS Bluetooth (H5) on UART9")

  Method (_CRS, 0x0, Serialized) {
    Name (RBUF, ResourceTemplate () {
      Memory32Fixed (ReadWrite, 0xFEBC0000, 0x100)
      Interrupt (ResourceConsumer, Level, ActiveHigh, Exclusive) { 372 }
      GpioIo (Exclusive, PullNone, 0, 0, IoRestrictionOutputOnly,
              "\\_SB.GPI0", 0, ResourceConsumer) { GPIO_PIN_PD4 }
      GpioIo (Exclusive, PullNone, 0, 0, IoRestrictionOutputOnly,
              "\\_SB.GPI0", 0, ResourceConsumer) { GPIO_PIN_PC6 }
    })
    Return (RBUF)
  }

  Name (_DSD, Package () {
    ToUUID ("daffd814-6eba-4d8c-8a91-bc9bbf4aa301"),
    Package () {
      Package () { "clock-frequency", 24000000 },   // sclk_uart9 from xin24m
      Package () { "reg-shift", 2 },
      Package () { "reg-io-width", 4 },
    }
  })

  Method (_STA) { Return (0xf) }
}
