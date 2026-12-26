/** @file
 *
 *  Differentiated System Definition Table (DSDT)
 *
 *  Copyright (c) 2020, Pete Batard <pete@akeo.ie>
 *  Copyright (c) 2018-2020, Andrey Warkentin <andrey.warkentin@gmail.com>
 *  Copyright (c) Microsoft Corporation. All rights reserved.
 *  Copyright (c) 2021, ARM Limited. All rights reserved.
 *
 *  SPDX-License-Identifier: BSD-2-Clause-Patent
 *
 **/

#include "AcpiTables.h"

#define BOARD_I2S0_TPLG "i2s-jack"
#define BOARD_RTC_I2C_BASE 0xFECA0000 // I2C8

DefinitionBlock ("Dsdt.aml", "DSDT", 2, "RKCP  ", "RK3588  ", 2)
{
  Scope (\_SB_)
  {
    include ("DsdtCommon.asl")

    include ("Cpu.asl")

    include ("Pcie.asl")
    include ("Sata.asl")
    include ("Emmc.asl")
    include ("Sdhc.asl")
    include ("Dma.asl")
    include ("Gmac1.asl")
    include ("Gpio.asl")
    include ("I2c.asl")
    include ("Uart.asl")

    include ("I2s.asl")

#if FixedPcdGetBool (PcdHdmiAudioPreset)
    // i2s5_8ch, the HDMI0 audio interface
    include ("I2sHdmi0.asl")
#endif

#if FixedPcdGetBool (PcdDp0AudioSupported)
    // spdif_tx2, the DP0 (USB-C monitor) audio interface
    include ("SpdifDp0.asl")
#endif

    include ("Gpu.asl")

    include ("Usb2Host.asl")
    include ("Usb3Host0.asl")
    include ("Usb3Host2.asl")

    // The codec of the headphone and microphone pins (14-pin header J3) on
    // I2S0, for the es8316 driver, which does not read the plug pin.
    Scope (I2C7) {
      Device (JACK) {
        Name (_HID, "ESSX8316")
        Name (_UID, 0)
        Name (_CCA, 0)
        Name (_CRS, ResourceTemplate () {
          I2cSerialBusV2 (0x11, ControllerInitiated, 100000, AddressingMode7Bit,
            "\\_SB.I2C7", 0x00, ResourceConsumer, , Exclusive)
        })
      }
    }

    // The firmware's bus: the PCF8563 clock, which the EFI time services read
    // at runtime, and the FUSB302. As on the Indiedroid Nova's I2C6.
    Scope (I2C8) {
      Method (_STA) {
        Return (0x0)
      }
    }

    // The USB-C port controller on that bus, for the novausbcpd driver
    include ("UsbC.asl")

    // The clock chip on it, so that Windows can set it
    include ("Rtc8563.asl")

    include ("Thermal.asl")
  }
}
