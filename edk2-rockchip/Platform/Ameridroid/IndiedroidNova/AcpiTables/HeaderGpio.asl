/** @file
 *
 *  Secondary System Description Table (SSDT): the GPIO pins of the Indiedroid
 *  Nova's 40-pin header (J32) for Windows applications (Windows.Devices.Gpio, .I2c and .Spi),
 *  through the inbox rhproxy.sys, as Microsoft's "Enable user mode access to
 *  GPIO, I2C, and SPI" describes it.  Model: edk2-rk3576's RhProxy.asl.
 *
 *  Installed only when "Header GPIO for Apps" is on in setup
 *  (PcdAcpiHeaderGpio, off by default); RK3588Dxe then gives the pins their
 *  GPIO function (PcdHeaderGpioPins, the same list in the same order) and
 *  leaves direction, level and pull alone.
 *
 *  An application's pin n is the n-th GpioIo in _CRS (the pins sit on four
 *  controllers, so the chip's own numbers cannot be used).  The first 22 are
 *  always the same; the numbers after them close up when a pair is a bus:
 *
 *   App  Header  Chip      Level   Pull at power-on
 *     0    7   GPIO1_A6   1.8 V   down
 *     1    8   GPIO4_A3   3.3 V   down
 *     2   10   GPIO4_A4   3.3 V   down
 *     3   11   GPIO1_B4   1.8 V   up
 *     4   12   GPIO0_D0   1.8 V   down
 *     5   13   GPIO1_B5   1.8 V   up
 *     6   15   GPIO3_C4   1.8 V   up
 *     7   16   GPIO3_B0   1.8 V   up
 *     8   18   GPIO3_B1   1.8 V   down
 *     9   19   GPIO3_B7   1.8 V   down
 *    10   21   GPIO3_C0   1.8 V   down
 *    11   22   GPIO3_C5   1.8 V   up
 *    12   23   GPIO3_C1   1.8 V   down
 *    13   24   GPIO0_D3   1.8 V   up
 *    14   26   GPIO3_C3   1.8 V   down
 *    15   29   GPIO1_A4   1.8 V   down
 *    16   31   GPIO1_B1   1.8 V   down
 *    17   32   GPIO4_A6   3.3 V   down
 *    18   33   GPIO1_B2   1.8 V   down
 *    19   36   GPIO4_B5   3.3 V   down
 *    20   37   GPIO4_A2   3.3 V   down
 *    21   40   GPIO4_B3   3.3 V   up
 *    22    3   GPIO1_D7   3.3 V   up
 *    23    5   GPIO1_D6   3.3 V   up
 *    24   27   GPIO1_C0   3.3 V   none
 *    25   28   GPIO1_C1   3.3 V   none
 *    26   38   GPIO4_B4   3.3 V   up
 *
 *  Source: the board's schematic (Indiedroid RK3588S_Tablet_REF V10, sheets
 *  "GPIO" and the RK3588S symbol, whose ball names carry the power-on pull).
 *  Each of these nets goes to the header and nowhere else.  Two differences
 *  from other sources:
 *
 *    - Pin 27 is GPIO1_C0 (net I2C3_SDA_M0).  rk3588s-indiedroid-nova.dts and
 *      the wiki's table say GPIO1_A0, which is not connected on this board.
 *    - Pin 35 (GPIO4_A7) also goes only to the header, but the DSDT's ES8388
 *      claims it as an exclusive jack-detect interrupt and its driver takes
 *      it, so it is not offered here.
 *
 *  Pins 3, 5, 27 and 28 have level shifters to 3.3 V with a 2.2 k pull-up at
 *  the header: as inputs they read high when open, as outputs they are
 *  strong low and weak high.
 *  On the board (2026-12-22) that holds for 3 and 5 only: 27 and 28 float, so
 *  their parts are probably not fitted, and pin 27 still needs a wire test.
 *
 *  They are also the header's I2C buses: 3 and 5 I2C8 (SDA, SCL; M2), 27 and
 *  28 I2C3 (M0).  I2CA and I2CB, patched to 1 by AcpiPlatformDxe as setup
 *  says, turn a pair into the bus "I2C8" or "I2C3" for Windows.Devices.I2c.
 *  The buses come first in _CRS: _DSD names them by their index there.
 *
 *  Pins 8 and 10 are also UART0 (TX, RX; M2).  SERA, patched to 1 by
 *  AcpiPlatformDxe as setup says, turns on \_SB.URT0 for the woa-rk3576
 *  driver rk3xuart; RK3588Dxe then gives the pins that function, a pull-up
 *  each, and the UART 24 MHz.  They stay in _CRS, so the other pins keep their
 *  numbers: rk3xgpio never changes a pin's function, so as GPIOs they can
 *  then be read but not driven.  The console is UART2, not on this header.
 *
 *  Pins 23, 21, 19 and 26 are also SPI1 (SCLK, MISO, MOSI, CS1; M1).  SPIA,
 *  patched to 1 by AcpiPlatformDxe as setup says, turns on \_SB.SPI1 for the
 *  woa-rk3576 driver rk3xspi and the bus "SPI1" for Windows.Devices.Spi;
 *  RK3588Dxe then gives the pins that function and SPI1 200 MHz.  They stay
 *  in _CRS as the serial pins do.  CS0 is not on this header.  Without its
 *  driver SPI1 never starts, and rhproxy then waits for it with every pin.
 *  RKCP3003, the driver's own ID, is this SoC's I2S: hence RKCP3007.
 *
 *  Pins 12, 16, 18, 36 and 40 also have a PWM channel each: PWM7, PWM9 and
 *  PWM2 (1.8 V), PWM12 and PWM15 (3.3 V).  PWMA, patched to 1 by
 *  AcpiPlatformDxe as setup says, turns on one device per channel for the
 *  driver rk3xpwm (Windows.Devices.Pwm).  RK3588Dxe sets their clocks only:
 *  a pin is a GPIO until the driver calls PMUX (1), when a program starts
 *  the PWM, and again after PMUX (0).  The function registers take their
 *  write mask in the upper half, so nothing is read back and no other pin
 *  is touched.  Not here: PWM14 and PWM15 on pins 5, 3 and 26 (I2C8 and
 *  SPI1, and PWM15 is one channel) and PWM11 on pin 38 (the fan).
 *
 *  Pin 38 is the fan's PWM output (PWM11_IR_M1).  It is in _CRS only when
 *  FPIN is 1: AcpiPlatformDxe patches it when "Fan Mode" is Off.  It comes
 *  last, so it does not renumber the others.
 *
 *  Each pin is a GpioIo and a GpioInt (rk3xgpio has GpioClx emulate both
 *  edges).  GPIO-SupportedDriveModes 0x9 is input and push-pull output:
 *  rk3xgpio does not change pulls, a pin keeps the one above.
 *
 *  Keep IoRestrictionNoneAndPreserve: without it rk3xgpio makes a pin an
 *  output driven low when an application closes it (its DisconnectIoPins),
 *  against whatever the user has wired there.  With it msgpioclx passes
 *  PreserveConfiguration and the pin stays as the application left it.
 *
 *  Copyright (c) 2026, Jiaxing Hu <gahing@gahingwoo.com>
 *  Copyright (c) 2026, Notime2d8
 *
 *  SPDX-License-Identifier: BSD-2-Clause-Patent
 *
 **/

#include "AcpiTables.h"

#define HDR_I2C_A  "bus-I2C-I2C8"
#define HDR_I2C_B  "bus-I2C-I2C3"
#define HDR_SPI_PROPERTIES(Index) \
  Package (2) { "bus-SPI-SPI1", Package () { Index } }, \
  Package (2) { "SPI1-MinClockInHz", 3100 }, \
  Package (2) { "SPI1-MaxClockInHz", 50000000 }, \
  Package (2) { "SPI1-SupportedDataBitLengths", Package () { 8 } },
#include "HeaderGpioMacros.h"

DefinitionBlock ("HeaderGpio.aml", "SSDT", 2, "RKCP  ", "RKRHPX  ", 1)
{
  External (\_SB.GPI0, DeviceObj)
  External (\_SB.GPI1, DeviceObj)
  External (\_SB.GPI3, DeviceObj)
  External (\_SB.GPI4, DeviceObj)
  External (\_SB.I2C3, DeviceObj)
  External (\_SB.I2C8, DeviceObj)

  Device (\_SB.RHPX) {
    Name (_HID, "MSFT8000")
    Name (_CID, "MSFT8000")
    Name (_UID, 1)

    // Keep them plain Names with a 0 initialiser (AML ZeroOp): patched to 1.
    Name (FPIN, 0)
    Name (I2CA, 0)
    Name (I2CB, 0)
    Name (SERA, 0)
    Name (SPIA, 0)
    Name (PWMA, 0)

    Name (ABUS, ResourceTemplate () {
      I2CSerialBusV2 (0xFFFF, ControllerInitiated, 0, AddressingMode7Bit, "\\_SB.I2C8", 0, ResourceConsumer, , Exclusive, )
    })
    Name (BBUS, ResourceTemplate () {
      I2CSerialBusV2 (0xFFFF, ControllerInitiated, 0, AddressingMode7Bit, "\\_SB.I2C3", 0, ResourceConsumer, , Exclusive, )
    })
    Name (CBUS, ResourceTemplate () {
      SPISerialBusV2 (1, PolarityLow, FourWireMode, 8, ControllerInitiated, 4000000, ClockPolarityLow, ClockPhaseFirst, "\\_SB.SPI1", 0, ResourceConsumer, , Exclusive, )
    })
    Name (RBUF, ResourceTemplate () {
      HDR_GPIO ("\\_SB.GPI1", GPIO_PIN_PA6, PullDown)      // 0: pin 7
      HDR_GPIO ("\\_SB.GPI4", GPIO_PIN_PA3, PullDown)      // 1: pin 8
      HDR_GPIO ("\\_SB.GPI4", GPIO_PIN_PA4, PullDown)      // 2: pin 10
      HDR_GPIO ("\\_SB.GPI1", GPIO_PIN_PB4, PullUp)        // 3: pin 11
      HDR_GPIO ("\\_SB.GPI0", GPIO_PIN_PD0, PullDown)      // 4: pin 12
      HDR_GPIO ("\\_SB.GPI1", GPIO_PIN_PB5, PullUp)        // 5: pin 13
      HDR_GPIO ("\\_SB.GPI3", GPIO_PIN_PC4, PullUp)        // 6: pin 15
      HDR_GPIO ("\\_SB.GPI3", GPIO_PIN_PB0, PullUp)        // 7: pin 16
      HDR_GPIO ("\\_SB.GPI3", GPIO_PIN_PB1, PullDown)      // 8: pin 18
      HDR_GPIO ("\\_SB.GPI3", GPIO_PIN_PB7, PullDown)      // 9: pin 19
      HDR_GPIO ("\\_SB.GPI3", GPIO_PIN_PC0, PullDown)      // 10: pin 21
      HDR_GPIO ("\\_SB.GPI3", GPIO_PIN_PC5, PullUp)        // 11: pin 22
      HDR_GPIO ("\\_SB.GPI3", GPIO_PIN_PC1, PullDown)      // 12: pin 23
      HDR_GPIO ("\\_SB.GPI0", GPIO_PIN_PD3, PullUp)        // 13: pin 24
      HDR_GPIO ("\\_SB.GPI3", GPIO_PIN_PC3, PullDown)      // 14: pin 26
      HDR_GPIO ("\\_SB.GPI1", GPIO_PIN_PA4, PullDown)      // 15: pin 29
      HDR_GPIO ("\\_SB.GPI1", GPIO_PIN_PB1, PullDown)      // 16: pin 31
      HDR_GPIO ("\\_SB.GPI4", GPIO_PIN_PA6, PullDown)      // 17: pin 32
      HDR_GPIO ("\\_SB.GPI1", GPIO_PIN_PB2, PullDown)      // 18: pin 33
      HDR_GPIO ("\\_SB.GPI4", GPIO_PIN_PB5, PullDown)      // 19: pin 36
      HDR_GPIO ("\\_SB.GPI4", GPIO_PIN_PA2, PullDown)      // 20: pin 37
      HDR_GPIO ("\\_SB.GPI4", GPIO_PIN_PB3, PullUp)        // 21: pin 40
    })
    Name (ABUF, ResourceTemplate () {
      HDR_GPIO ("\\_SB.GPI1", GPIO_PIN_PD7, PullUp)        // 22: pin 3
      HDR_GPIO ("\\_SB.GPI1", GPIO_PIN_PD6, PullUp)        // 23: pin 5
    })
    Name (BBUF, ResourceTemplate () {
      HDR_GPIO ("\\_SB.GPI1", GPIO_PIN_PC0, PullNone)      // 24: pin 27
      HDR_GPIO ("\\_SB.GPI1", GPIO_PIN_PC1, PullNone)      // 25: pin 28
    })
    Name (FBUF, ResourceTemplate () {
      HDR_GPIO ("\\_SB.GPI4", GPIO_PIN_PB4, PullUp)        // 26: pin 38
    })

    Method (_CRS, 0x0, Serialized) {
      Local0 = ResourceTemplate () { }
      If (I2CA) {
        Local0 = ConcatenateResTemplate (Local0, ABUS)
      }
      If (I2CB) {
        Local0 = ConcatenateResTemplate (Local0, BBUS)
      }
      If (SPIA) {
        Local0 = ConcatenateResTemplate (Local0, CBUS)
      }
      Local0 = ConcatenateResTemplate (Local0, RBUF)
      If (!I2CA) {
        Local0 = ConcatenateResTemplate (Local0, ABUF)
      }
      If (!I2CB) {
        Local0 = ConcatenateResTemplate (Local0, BBUF)
      }
      If (FPIN) {
        Local0 = ConcatenateResTemplate (Local0, FBUF)
      }
      Return (Local0)
    }

    include ("HeaderBuses.asl")

    Method (_STA) {
      Return (0xF)
    }
  }

  // UART0, header pins 8 (TX) and 10 (RX): rk3588-base.dtsi serial@fd890000,
  // GIC SPI 331.  "SerCx-FriendlyName" makes SerCx2 publish it as a COM port.
  Device (\_SB.URT0) {
    Name (_HID, "RKCP3006")
    Name (_CID, "PRP0001")
    Name (_UID, 0)
    Name (_CCA, 0)

    Name (_CRS, ResourceTemplate () {
      Memory32Fixed (ReadWrite, 0xfd890000, 0x1000)
      Interrupt (ResourceConsumer, Level, ActiveHigh, Exclusive) { 363 }
    })

    Name (_DSD, Package () {
      ToUUID ("daffd814-6eba-4d8c-8a91-bc9bbf4aa301"),
      Package () {
        Package (2) { "SerCx-FriendlyName", "UART0" },
        Package (2) { "compatible", Package () { "rockchip,rk3588-uart", "snps,dw-apb-uart" } },
        Package (2) { "reg-shift", 2 },
        Package (2) { "reg-io-width", 4 },
        Package (2) { "clock-frequency", 24000000 },
      }
    })

    Method (_STA) {
      If (\_SB.RHPX.SERA) {
        Return (0xF)
      }
      Return (0)
    }
  }

  // SPI1: rk3588-base.dtsi spi@feb10000, GIC SPI 327.
  Device (\_SB.SPI1) {
    Name (_HID, "RKCP3007")
    Name (_UID, 1)
    Name (_CCA, 0)

    Name (_CRS, ResourceTemplate () {
      Memory32Fixed (ReadWrite, 0xfeb10000, 0x1000)
      Interrupt (ResourceConsumer, Level, ActiveHigh, Exclusive) { 359 }
    })

    Method (_STA) {
      If (\_SB.RHPX.SPIA) {
        Return (0xF)
      }
      Return (0)
    }
  }

  // The PWM channels of header pins 12, 16, 18, 36 and 40.
  Device (\_SB.PWM7) {    // pin 12, GPIO0_D0
    HDR_PWM (7, "PWM7", 0xFEBD0030)
    Name (RATE, 24000)
    // GPIO0_D0: PMU2_IOC picks BUS_IOC (8), which has the function.
    OperationRegion (MUXR, SystemMemory, 0xFD5F8018, 4)
    Field (MUXR, DWordAcc, NoLock, WriteAsZeros) { MUXV, 32 }
    OperationRegion (MUXP, SystemMemory, 0xFD5F400C, 4)
    Field (MUXP, DWordAcc, NoLock, WriteAsZeros) { MUXW, 32 }
    Method (PMUX, 1, Serialized) {
      If (Arg0) {
        MUXV = 0x000F000B
        MUXW = 0x000F0008
      } Else {
        MUXW = 0x000F0000
        MUXV = 0x000F0000
      }
    }
  }

  Device (\_SB.PWM9) {    // pin 16, GPIO3_B0
    HDR_PWM (9, "PWM9", 0xFEBE0010)
    HDR_PWM2_RATE
    HDR_PWM_MUX (0xFD5F8068, 0x000F000B, 0x000F0000)
  }

  Device (\_SB.PWM2) {    // pin 18, GPIO3_B1
    HDR_PWM (2, "PWM2", 0xFD8B0020)
    Name (RATE, 24000)
    HDR_PWM_MUX (0xFD5F8068, 0x00F000B0, 0x00F00000)
  }

  Device (\_SB.PW12) {    // pin 36, GPIO4_B5
    HDR_PWM (12, "PWM12", 0xFEBF0000)
    Name (RATE, 24000)
    HDR_PWM_MUX (0xFD5F808C, 0x00F000B0, 0x00F00000)
  }

  Device (\_SB.PW15) {    // pin 40, GPIO4_B3
    HDR_PWM (15, "PWM15", 0xFEBF0030)
    Name (RATE, 24000)
    HDR_PWM_MUX (0xFD5F8088, 0xF000B000, 0xF0000000)
  }
}
