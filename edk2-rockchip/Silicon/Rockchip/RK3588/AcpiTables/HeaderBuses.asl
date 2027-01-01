/** @file
 *
 *  _DSD of \_SB.RHPX, for a board's HeaderGpio.asl, which defines HDR_I2C_A,
 *  HDR_I2C_B and HDR_SPI_PROPERTIES.
 *
 *  Copyright (c) 2026, Jiaxing Hu <gahing@gahingwoo.com>
 *  Copyright (c) 2026, Notime2d8
 *
 *  SPDX-License-Identifier: BSD-2-Clause-Patent
 *
 **/

    // A bus is named by its index in _CRS: the I2C buses first, then the SPI bus.
    Method (_DSD, 0x0, Serialized) {
      If (I2CA && I2CB && SPIA) {
        Return (Package () {
          ToUUID ("daffd814-6eba-4d8c-8a91-bc9bbf4aa301"),
          Package () {
            Package (2) { HDR_I2C_A, Package () { 0 } },
            Package (2) { HDR_I2C_B, Package () { 1 } },
            HDR_SPI_PROPERTIES (2)
            Package (2) { "GPIO-SupportedDriveModes", 0x9 },
          }
        })
      }
      If (I2CA && I2CB) {
        Return (Package () {
          ToUUID ("daffd814-6eba-4d8c-8a91-bc9bbf4aa301"),
          Package () {
            Package (2) { HDR_I2C_A, Package () { 0 } },
            Package (2) { HDR_I2C_B, Package () { 1 } },
            Package (2) { "GPIO-SupportedDriveModes", 0x9 },
          }
        })
      }
      If (I2CA && SPIA) {
        Return (Package () {
          ToUUID ("daffd814-6eba-4d8c-8a91-bc9bbf4aa301"),
          Package () {
            Package (2) { HDR_I2C_A, Package () { 0 } },
            HDR_SPI_PROPERTIES (1)
            Package (2) { "GPIO-SupportedDriveModes", 0x9 },
          }
        })
      }
      If (I2CB && SPIA) {
        Return (Package () {
          ToUUID ("daffd814-6eba-4d8c-8a91-bc9bbf4aa301"),
          Package () {
            Package (2) { HDR_I2C_B, Package () { 0 } },
            HDR_SPI_PROPERTIES (1)
            Package (2) { "GPIO-SupportedDriveModes", 0x9 },
          }
        })
      }
      If (I2CA) {
        Return (Package () {
          ToUUID ("daffd814-6eba-4d8c-8a91-bc9bbf4aa301"),
          Package () {
            Package (2) { HDR_I2C_A, Package () { 0 } },
            Package (2) { "GPIO-SupportedDriveModes", 0x9 },
          }
        })
      }
      If (I2CB) {
        Return (Package () {
          ToUUID ("daffd814-6eba-4d8c-8a91-bc9bbf4aa301"),
          Package () {
            Package (2) { HDR_I2C_B, Package () { 0 } },
            Package (2) { "GPIO-SupportedDriveModes", 0x9 },
          }
        })
      }
      If (SPIA) {
        Return (Package () {
          ToUUID ("daffd814-6eba-4d8c-8a91-bc9bbf4aa301"),
          Package () {
            HDR_SPI_PROPERTIES (0)
            Package (2) { "GPIO-SupportedDriveModes", 0x9 },
          }
        })
      }
      Return (Package () {
        ToUUID ("daffd814-6eba-4d8c-8a91-bc9bbf4aa301"),
        Package () {
          Package (2) { "GPIO-SupportedDriveModes", 0x9 },
        }
      })
    }

