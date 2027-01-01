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
#define BOARD_RTC_I2C_BASE 0xFEC80000 // I2C6

#define BOARD_AUDIO_CODEC_HID "ESSX8388"
#define BOARD_CODEC_I2C "\\_SB.I2C7"
#define BOARD_CODEC_I2C_ADDR 0x11
#define BOARD_CODEC_GPIO "\\_SB.GPI4"
#define BOARD_CODEC_GPIO_PIN GPIO_PIN_PA7

// Recovery key (adc-keys-1 of rk3588s-indiedroid-nova.dts: SARADC channel 1,
// keyup 1800000 uV, press 18000 uV). Under Windows it is the power button
// (Generic Desktop System Power Down), as on the TaishanPi 4M: the PMIC's
// PWRON key has no Windows driver on RK3588.
// The driver wants a key down in two polls in a row: at 2000 ms a press under
// 2 s never counts and one of 4 s always does, so a tap does not switch the
// board off.
#define BOARD_SARADC_KEYS_CHANNEL    1
#define BOARD_SARADC_KEYS_KEYUP_UV   1800000
#define BOARD_SARADC_KEYS_PRESS_UV   18000
#define BOARD_SARADC_KEYS_CODE       0x168
#define BOARD_SARADC_KEYS_HID_USAGE  0x00010081
#define BOARD_SARADC_POLL_MS         2000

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
    // include ("Gmac.asl")
    include ("Gpio.asl")
    include ("I2c.asl")
    include ("Uart.asl")
    // include ("Spi.asl")

    include ("I2s.asl")

#if FixedPcdGetBool (PcdHdmiAudioPreset)
    // i2s5_8ch, the HDMI0 audio interface (hdmi0_sound); I2sHdmi0.asl
    include ("I2sHdmi0.asl")
#endif

#if FixedPcdGetBool (PcdDp0AudioSupported)
    // spdif_tx2, the DP0 (USB-C monitor) audio interface (dp0_sound)
    include ("SpdifDp0.asl")
#endif

    // Mali-G610 for wddm-mali's maliwddm (RKCP7410)
    include ("Gpu.asl")

    include ("Usb2Host.asl")
    include ("Usb3Host0.asl")
    include ("Usb3Host2.asl")

    Scope (I2C7) {
      include ("Es8388.asl")
    }

    // Bluetooth: the RTL8821CS module's Bluetooth core on UART9 (H5), with
    // BT_REG_ON and BT_WAKE on GPIO0.  Bluetooth.asl says why there is no
    // separate UART device.
    include ("Bluetooth.asl")

    // I2C6 is the firmware's: the HYM8563 RTC is read there by the EFI time
    // services at runtime.  An OS driver on it (rk3xi2c binds RKCP3001)
    // would take the controller's interrupt and clear the pending bits the
    // firmware's polled transfers wait on.  Hidden, as the RG Vita Pro
    // (edk2-rk3576) keeps its I2C6 from Windows.
    Scope (I2C6) {
      Method (_STA) {
        Return (0x0)
      }
    }

    // The USB-C port controller on that bus, for the novausbcpd driver
    include ("UsbC.asl")

    // The clock chip on it, so that Windows can set it
    include ("Rtc8563.asl")

    include ("Saradc.asl")

    // Wi-Fi: the same module's WLAN function on the RK3588 SDIO controller,
    // for sdbus over the SDIO-capable dwcmshc build.  See Sdio.asl.
    include ("Sdio.asl")

    // Temperature: one thermal zone per TSADC channel; the fan's trip
    // points are in Fan.asl, installed only when the OS controls the fan.
    include ("Thermal.asl")
  }
}
