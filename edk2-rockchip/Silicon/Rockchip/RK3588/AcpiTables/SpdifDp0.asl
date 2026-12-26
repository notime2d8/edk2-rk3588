/** @file
 *
 *  spdif_tx2, the SPDIF transmitter that feeds the DP0 controller (sound of
 *  a USB-C DisplayPort monitor).  The RK3588 twin of the RK3576's
 *  spdif_tx3 (edk2-rk3576 Spdif.asl), heard there on the RG Vita Pro.
 *
 *  Driver: rk3xi2sbus and csaudiork3x of the woa-rk3576 fork.
 *  "rockchip,spdif" = 1 makes csaudiork3x program an SPDIF transmitter
 *  instead of an I2S block, "rockchip,tplg" = "dp" publishes one render
 *  endpoint ("USB-C monitor", 48 kHz, 2 channels), unplugged until the
 *  display driver (maliwddm, DpAudio) reports a DisplayPort monitor with
 *  sound.
 *
 *  From the vendor kernel's rk3588s.dtsi and rk3588-evb.dtsi:
 *
 *    spdif_tx2: spdif-tx@fddb0000 {
 *      reg = <0x0 0xfddb0000 0x0 0x1000>;
 *      interrupts = <GIC_SPI 195 IRQ_TYPE_LEVEL_HIGH>;     GSIV 227
 *      dmas = <&dmac1 6>;
 *      clocks = <&cru MCLK_SPDIF2>, <&cru HCLK_SPDIF2_DP0>;
 *      power-domains = <&power RK3588_PD_VO0>;
 *    };
 *    dp0_sound: rockchip,mclk-fs = <512>, cpu = <&spdif_tx2>, codec = <&dp0 1>.
 *
 *  The clocks are the firmware's (RK3588Dxe.c RK3588SetupDisplayAudio), set
 *  whatever is plugged in, so a monitor plugged in later has sound too.
 *  _STA wants those values and PD_VO0 on (PMU1 repair status bit 17): a
 *  register access with the domain off aborts.
 *
 *  SPDX-License-Identifier: BSD-2-Clause-Patent
 *
 **/

#include "AcpiTables.h"

Device (SPD2) {
  Name (_HID, "RKCP3003")
  Name (_UID, 12)
  Name (_CCA, 0)

  Method (_STA, 0, Serialized) {
    OperationRegion (PMUS, SystemMemory, 0xFD8D8290, 0x4)
    Field (PMUS, DWordAcc, NoLock, Preserve) {
      RPST, 32
    }
    OperationRegion (CRUS, SystemMemory, 0xFD7C04E8, 0xC)
    Field (CRUS, DWordAcc, NoLock, Preserve) {
      C122, 32,
      C123, 32,
      C124, 32
    }
    OperationRegion (CRUG, SystemMemory, 0xFD7C08E4, 0x4)
    Field (CRUG, DWordAcc, NoLock, Preserve) {
      G57, 32
    }

    If ((RPST & 0x20000) == 0) {
      Return (0x0)
    }
    If (((C122 & 0x1F8) != 0x1F8) || ((C124 & 0x3) != 0)) {
      Return (0x0)
    }
    If ((G57 & 0x6C) != 0) {
      Return (0x0)
    }
    Return (0xF)
  }

  Method (_CRS, 0x0, Serialized) {
    Name (RBUF, ResourceTemplate () {
      Memory32Fixed (ReadWrite, 0xFDDB0000, 0x1000)
      Interrupt (ResourceConsumer, Level, ActiveHigh, Exclusive) { 227 }
    })
    Return (RBUF)
  }

  Name (_DSD, Package () {
    ToUUID ("daffd814-6eba-4d8c-8a91-bc9bbf4aa301"),
    Package () {
      Package (2) { "rockchip,dma", "DMA1" },
      Package (2) { "rockchip,tx", 6 },
      Package (2) { "rockchip,tplg", "dp" },
      Package (2) { "rockchip,spdif", 1 },
      Package (2) { "rockchip,mclk-fs", 512 },
    }
  })

  Name (_DEP, Package () { \_SB.DMA1 })
}
