/** @file
 *
 *  Secondary System Description Table (SSDT): the GPIO pins of the ODROID-M2's
 *  40-pin header (J2) for Windows applications.  The Indiedroid Nova's
 *  HeaderGpio.asl explains how it works.
 *
 *  Pins, levels (all 3.3 V) and pulls: Hardkernel's wiki, "Expansion
 *  Connectors", board revision 1.0.  An application's pin n is the n-th
 *  GpioIo in _CRS; the numbers after the first 21 close up when a pair is a bus.
 *
 *    3, 5            I2C5 (SDA, SCL; M2), and 27, 28 I2C6 (M3)
 *    8, 10           UART7 (TX, RX; M1)
 *    19, 21, 23, 11  SPI0 (MOSI, MISO, SCLK, CS0; M3).  Hardkernel's chip
 *                    select, pin 24, is a GPIO that Linux switches itself.
 *    7, 12, 15, 33   PWM7, PWM3, PWM15, PWM8.  PWM3 is on the fan's
 *                    controller; both count on 24 MHz.
 *
 *  Not offered: the analog inputs (37 and 40) and the 14-pin header (J3).
 *  Not run on a board yet.
 *
 *  Copyright (c) 2026, Jiaxing Hu <gahing@gahingwoo.com>
 *  Copyright (c) 2026, Notime2d8
 *
 *  SPDX-License-Identifier: BSD-2-Clause-Patent
 *
 **/

#include "AcpiTables.h"

#define HDR_I2C_A  "bus-I2C-I2C5"
#define HDR_I2C_B  "bus-I2C-I2C6"
#define HDR_SPI_PROPERTIES(Index) \
  Package (2) { "bus-SPI-SPI0", Package () { Index } }, \
  Package (2) { "SPI0-MinClockInHz", 3100 }, \
  Package (2) { "SPI0-MaxClockInHz", 50000000 }, \
  Package (2) { "SPI0-SupportedDataBitLengths", Package () { 8 } },
#include "HeaderGpioMacros.h"

DefinitionBlock ("HeaderGpio.aml", "SSDT", 2, "RKCP  ", "RKRHPX  ", 1)
{
  External (\_SB.GPI0, DeviceObj)
  External (\_SB.GPI1, DeviceObj)
  External (\_SB.GPI3, DeviceObj)
  External (\_SB.GPI4, DeviceObj)
  External (\_SB.I2C5, DeviceObj)
  External (\_SB.I2C6, DeviceObj)

  Device (\_SB.RHPX) {
    Name (_HID, "MSFT8000")
    Name (_CID, "MSFT8000")
    Name (_UID, 1)

    // Keep them plain Names with a 0 initialiser (AML ZeroOp): AcpiPlatformDxe
    // patches them to 1 as setup says.
    Name (I2CA, 0)
    Name (I2CB, 0)
    Name (SERA, 0)
    Name (SPIA, 0)
    Name (PWMA, 0)

    Name (ABUS, ResourceTemplate () {
      I2CSerialBusV2 (0xFFFF, ControllerInitiated, 0, AddressingMode7Bit, "\\_SB.I2C5", 0, ResourceConsumer, , Exclusive, )
    })
    Name (BBUS, ResourceTemplate () {
      I2CSerialBusV2 (0xFFFF, ControllerInitiated, 0, AddressingMode7Bit, "\\_SB.I2C6", 0, ResourceConsumer, , Exclusive, )
    })
    Name (CBUS, ResourceTemplate () {
      SPISerialBusV2 (0, PolarityLow, FourWireMode, 8, ControllerInitiated, 4000000, ClockPolarityLow, ClockPhaseFirst, "\\_SB.SPI0", 0, ResourceConsumer, , Exclusive, )
    })
    Name (RBUF, ResourceTemplate () {
      HDR_GPIO ("\\_SB.GPI0", GPIO_PIN_PD0, PullDown)     // 0: pin 7
      HDR_GPIO ("\\_SB.GPI3", GPIO_PIN_PC0, PullDown)     // 1: pin 8
      HDR_GPIO ("\\_SB.GPI3", GPIO_PIN_PC1, PullDown)     // 2: pin 10
      HDR_GPIO ("\\_SB.GPI3", GPIO_PIN_PD4, PullDown)     // 3: pin 11
      HDR_GPIO ("\\_SB.GPI3", GPIO_PIN_PB2, PullDown)     // 4: pin 12
      HDR_GPIO ("\\_SB.GPI3", GPIO_PIN_PD5, PullDown)     // 5: pin 13
      HDR_GPIO ("\\_SB.GPI4", GPIO_PIN_PB3, PullUp)       // 6: pin 15
      HDR_GPIO ("\\_SB.GPI1", GPIO_PIN_PB2, PullDown)     // 7: pin 16
      HDR_GPIO ("\\_SB.GPI1", GPIO_PIN_PB3, PullDown)     // 8: pin 18
      HDR_GPIO ("\\_SB.GPI3", GPIO_PIN_PD2, PullDown)     // 9: pin 19
      HDR_GPIO ("\\_SB.GPI3", GPIO_PIN_PD1, PullDown)     // 10: pin 21
      HDR_GPIO ("\\_SB.GPI0", GPIO_PIN_PD4, PullUp)       // 11: pin 22
      HDR_GPIO ("\\_SB.GPI3", GPIO_PIN_PD3, PullDown)     // 12: pin 23
      HDR_GPIO ("\\_SB.GPI0", GPIO_PIN_PD5, PullUp)       // 13: pin 24
      HDR_GPIO ("\\_SB.GPI1", GPIO_PIN_PB4, PullUp)       // 14: pin 26
      HDR_GPIO ("\\_SB.GPI1", GPIO_PIN_PB7, PullUp)       // 15: pin 29
      HDR_GPIO ("\\_SB.GPI1", GPIO_PIN_PB6, PullUp)       // 16: pin 31
      HDR_GPIO ("\\_SB.GPI4", GPIO_PIN_PB4, PullUp)       // 17: pin 32
      HDR_GPIO ("\\_SB.GPI3", GPIO_PIN_PD0, PullUp)       // 18: pin 33
      HDR_GPIO ("\\_SB.GPI3", GPIO_PIN_PC7, PullUp)       // 19: pin 35
      HDR_GPIO ("\\_SB.GPI4", GPIO_PIN_PB5, PullDown)     // 20: pin 36
    })
    Name (ABUF, ResourceTemplate () {
      HDR_GPIO ("\\_SB.GPI4", GPIO_PIN_PA7, PullDown)     // 21: pin 3
      HDR_GPIO ("\\_SB.GPI4", GPIO_PIN_PA6, PullDown)     // 22: pin 5
    })
    Name (BBUF, ResourceTemplate () {
      HDR_GPIO ("\\_SB.GPI4", GPIO_PIN_PB0, PullDown)     // 23: pin 27
      HDR_GPIO ("\\_SB.GPI4", GPIO_PIN_PB1, PullUp)       // 24: pin 28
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
      Return (Local0)
    }

    include ("HeaderBuses.asl")

    Method (_STA) {
      Return (0xF)
    }
  }

  // UART7, header pins 8 (TX) and 10 (RX): GIC SPI 338.
  Device (\_SB.URT7) {
    Name (_HID, "RKCP3006")
    Name (_CID, "PRP0001")
    Name (_UID, 7)
    Name (_CCA, 0)

    Name (_CRS, ResourceTemplate () {
      Memory32Fixed (ReadWrite, 0xfeba0000, 0x1000)
      Interrupt (ResourceConsumer, Level, ActiveHigh, Exclusive) { 370 }
    })

    Name (_DSD, Package () {
      ToUUID ("daffd814-6eba-4d8c-8a91-bc9bbf4aa301"),
      Package () {
        Package (2) { "SerCx-FriendlyName", "UART7" },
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

  // SPI0: GIC SPI 326.
  Device (\_SB.SPI0) {
    Name (_HID, "RKCP3007")
    Name (_UID, 0)
    Name (_CCA, 0)

    Name (_CRS, ResourceTemplate () {
      Memory32Fixed (ReadWrite, 0xfeb00000, 0x1000)
      Interrupt (ResourceConsumer, Level, ActiveHigh, Exclusive) { 358 }
    })

    Method (_STA) {
      If (\_SB.RHPX.SPIA) {
        Return (0xF)
      }
      Return (0)
    }
  }

  // The PWM channels of header pins 7, 12, 15 and 33.
  Device (\_SB.PWM7) {    // pin 7, GPIO0_D0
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

  Device (\_SB.PWM3) {    // pin 12, GPIO3_B2
    HDR_PWM (3, "PWM3", 0xFD8B0030)
    Name (RATE, 24000)
    HDR_PWM_MUX (0xFD5F8068, 0x0F000B00, 0x0F000000)
  }

  Device (\_SB.PW15) {    // pin 15, GPIO4_B3
    HDR_PWM (15, "PWM15", 0xFEBF0030)
    Name (RATE, 24000)
    HDR_PWM_MUX (0xFD5F8088, 0xF000B000, 0xF0000000)
  }

  Device (\_SB.PWM8) {    // pin 33, GPIO3_D0
    HDR_PWM (8, "PWM8", 0xFEBE0000)
    HDR_PWM2_RATE
    HDR_PWM_MUX (0xFD5F8078, 0x000F000B, 0x000F0000)
  }
}
