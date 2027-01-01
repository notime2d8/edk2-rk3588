/** @file
 *
 *  [DSDT] Indiedroid Nova SDIO host: the RK3588 SDIO controller (dw_mmc,
 *  mmc@fe2d0000) with the RTL8821CS module's WLAN function on it, for
 *  Windows' sdbus over a dwcmshc build that handles SDIO
 *  (its patched INF matches RKCPFE2D).  The
 *  upstream WoR dwcmshc binds the microSD controller only (RKCPFE2C).
 *
 *  From rk3588-base.dtsi (sdio: mmc@fe2d0000, GIC_SPI 204 level high,
 *  fifo-depth 0x100) and rk3588s-indiedroid-nova.dts (&sdio: bus-width 4,
 *  cap-sd-highspeed, cap-sdio-irq, non-removable, vqmmc vcc_1v8_s3 fixed,
 *  sdio-pwrseq on GPIO0 PC7; wifi@1 host-wake GPIO0 PA0).
 *
 *  Differences from the device tree, and why:
 *    - "clock-frequency" 50 MHz and "max-frequency" 50 MHz: TF-A's SiP
 *      SD/MMC service has no rate control for cclk_src_sdio, so the
 *      firmware fixes it at 100 MHz (RockchipPlatformLib.c,
 *      SdioWifiIoInit) and the driver divides the 50 MHz ciu input.
 *      High speed only; no SDR104 (needs tuning through the SiP phase
 *      calls, which also need the rate).
 *    - "no-1-8-v" and "fixed-io-voltage": the I/O rail is a fixed 1.8 V
 *      supply with no switch, so there is no CMD11 and no regulator call.
 *      "fixed-io-voltage" is read only by the patched dwcmshc.
 *    - "broken-cd": the card is soldered down; CDETECT is not wired.
 *  WL_REG_ON is driven high by the firmware; the HOST_WAKE line is not
 *  used: the WLAN function interrupts in-band (DAT1), which the patched
 *  dwcmshc forwards to sdbus.
 *
 *  Linux is not affected: it boots from the device tree.
 *
 *  Copyright (c) 2026, Notime2d8
 *
 *  SPDX-License-Identifier: BSD-2-Clause-Patent
 *
 **/

Device (SDIO) {
  Name (_HID, "RKCPFE2D")
  Name (_UID, 0x1)
  Name (_CCA, 0x0)
  Name (_DDN, "RK3588 SDIO host (RTL8821CS Wi-Fi)")
  Name (_S1D, 0x1)
  Name (_S2D, 0x1)
  Name (_S3D, 0x1)
  Name (_S4D, 0x1)

  Method (_STA) { Return (0xf) }

  Method (_CRS, 0x0, Serialized) {
    Name (RBUF, ResourceTemplate () {
      Memory32Fixed (ReadWrite, 0xfe2d0000, 0x4000)
      Interrupt (ResourceConsumer, Level, ActiveHigh, Exclusive) { 236 }
    })
    Return (RBUF)
  }

  Name (_DSD, Package () {
    ToUUID ("daffd814-6eba-4d8c-8a91-bc9bbf4aa301"),
    Package () {
      Package () { "compatible", Package () { "rockchip,rk3588-dw-mshc", "rockchip,rk3288-dw-mshc" } },
      Package () { "fifo-depth", 0x100 },
      Package () { "clock-frequency", 50000000 },
      Package () { "max-frequency", 50000000 },
      Package () { "bus-width", 4 },
      Package () { "cap-sd-highspeed", 1 },
      Package () { "cap-sdio-irq", 1 },
      Package () { "non-removable", 1 },
      Package () { "no-1-8-v", 1 },
      Package () { "fixed-io-voltage", 1 },
      Package () { "broken-cd", 1 },
    }
  })

  //
  // The slot, with the soldered-down card.
  //
  Device (SDMM) {
    Name (_ADR, 0x0)
    Method (_RMV) { Return (0) }

    //
    // SDIO function 1: RTL8821CS WLAN (SD\VID_024C&PID_C821).
    //
    Device (WLAN) {
      Name (_ADR, 0x1)
      Name (_DDN, "RTL8821CS WLAN")
      Method (_RMV) { Return (0) }
    }
  }
}
