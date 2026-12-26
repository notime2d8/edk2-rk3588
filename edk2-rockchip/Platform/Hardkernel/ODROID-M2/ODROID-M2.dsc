## @file
#
#  Copyright (c) 2014-2018, Linaro Limited. All rights reserved.
#  Copyright (c) 2023, Molly Sophia <mollysophia379@gmail.com>
#  Copyright (c) 2023-2024, Mario Bălănică <mariobalanica02@gmail.com>
#  Copyright (c) 2025, Dongjin Kim <tobetter@gmail.com>
#
#  SPDX-License-Identifier: BSD-2-Clause-Patent
#
##

################################################################################
#
# Defines Section - statements that will be processed to create a Makefile.
#
################################################################################
[Defines]
  PLATFORM_NAME                  = ODROID-M2
  PLATFORM_VENDOR                = Hardkernel
  PLATFORM_GUID                  = 5687d083-f9c6-485b-a075-7b397ac3fa04
  PLATFORM_VERSION               = 0.2
  DSC_SPECIFICATION              = 0x00010019
  OUTPUT_DIRECTORY               = Build/$(PLATFORM_NAME)
  VENDOR_DIRECTORY               = Platform/$(PLATFORM_VENDOR)
  PLATFORM_DIRECTORY             = $(VENDOR_DIRECTORY)/$(PLATFORM_NAME)
  SUPPORTED_ARCHITECTURES        = AARCH64
  BUILD_TARGETS                  = DEBUG|RELEASE
  SKUID_IDENTIFIER               = DEFAULT
  FLASH_DEFINITION               = Silicon/Rockchip/RK3588/RK3588.fdf
  RK_PLATFORM_FVMAIN_MODULES     = $(PLATFORM_DIRECTORY)/$(PLATFORM_NAME).Modules.fdf.inc

  # PCF8563 RTC, on the bus the PCDs below name
  DEFINE RK_RTC8563_ENABLE = TRUE

  # "CPU Frequency Scaling" default; --edk2-flags "-D CPU_SCALING=0" turns it off.
  # CPU_SCALING_DIAG=TRUE: its counters as extra thermal zones (Cppc.asl).
  DEFINE CPU_SCALING = 1
  DEFINE CPU_SCALING_DIAG = FALSE

  #
  # RK3588S-based platform
  #
!include Silicon/Rockchip/RK3588/RK3588SPlatform.dsc.inc

################################################################################
#
# Library Class section - list of all Library Classes needed by this Platform.
#
################################################################################

[LibraryClasses.common]
  RockchipPlatformLib|$(PLATFORM_DIRECTORY)/Library/RockchipPlatformLib/RockchipPlatformLib.inf
  UsbcPortLib|$(PLATFORM_DIRECTORY)/Library/UsbcPortLib/UsbcPortLib.inf

################################################################################
#
# Pcd Section - list of all EDK II PCD Entries defined by this Platform.
#
################################################################################

[PcdsFixedAtBuild.common]
  # SMBIOS platform config
  gRockchipTokenSpaceGuid.PcdPlatformName|"ODROID-M2"
  gRockchipTokenSpaceGuid.PcdPlatformVendorName|"Hardkernel"
  gRockchipTokenSpaceGuid.PcdFamilyName|"ODROID"
  gRockchipTokenSpaceGuid.PcdProductUrl|"https://wiki.odroid.com/odroid-m2/odroid-m2"
  gRockchipTokenSpaceGuid.PcdDeviceTreeName|"rk3588s-odroid-m2.dtb"

  # I2C
  #  i2c0 0x42, 0x43: RK8602/RK8603 vdd_cpu_big0/1_s0
  #  i2c2 0x42: RK8602 vdd_npu_s0
  #  i2c8 0x51: PCF8563 RTC; the FUSB302 at 0x22 is UsbcPortLib's
  gRockchipTokenSpaceGuid.PcdI2cSlaveAddresses|{ 0x42, 0x43, 0x42, 0x51 }
  gRockchipTokenSpaceGuid.PcdI2cSlaveBuses|{ 0x0, 0x0, 0x2, 0x8 }
  gRockchipTokenSpaceGuid.PcdI2cSlaveBusesRuntimeSupport|{ FALSE, FALSE, FALSE, TRUE }
  # Hardware spinlock 6 of 64, shared with AcpiTables/Rtc8563.asl
  gRockchipTokenSpaceGuid.PcdI2cRuntimeHwLockAddress|0xFE5A0018
  gRockchipTokenSpaceGuid.PcdRk860xRegulatorAddresses|{ 0x42, 0x43, 0x42 }
  gRockchipTokenSpaceGuid.PcdRk860xRegulatorBuses|{ 0x0, 0x0, 0x2 }
  gRockchipTokenSpaceGuid.PcdRk860xRegulatorTags|{ $(SCMI_CLK_CPUB01), $(SCMI_CLK_CPUB23), $(SCMI_CLK_NPU) }
  gPcf8563RealTimeClockLibTokenSpaceGuid.PcdI2cSlaveAddress|0x51
  gRockchipTokenSpaceGuid.PcdRtc8563Bus|0x8

  #
  # PCIe/SATA/USB Combo PIPE PHY support flags and default values
  #
  gRK3588TokenSpaceGuid.PcdComboPhy0ModeDefault|$(COMBO_PHY_MODE_PCIE)
  gRK3588TokenSpaceGuid.PcdComboPhy2ModeDefault|$(COMBO_PHY_MODE_USB3)

  #
  # USB/DP Combo PHY support flags and default values
  #
  gRK3588TokenSpaceGuid.PcdUsbDpPhy0Supported|TRUE
  gRK3588TokenSpaceGuid.PcdDp0LaneMux|{ 0x2, 0x3 }
  # The port run by the firmware, then by novausbcpd, as on the Indiedroid Nova
  gRK3588TokenSpaceGuid.PcdUsbcDpSupported|TRUE
  gRK3588TokenSpaceGuid.PcdUsbcDpDefault|1

  #
  # GMAC
  #
  gRK3588TokenSpaceGuid.PcdGmac1Supported|TRUE
  # Hardkernel's own values: the PHY makes the receive delay
  gRK3588TokenSpaceGuid.PcdGmac1TxDelay|0x44

  #
  # 40-pin header for Windows apps (AcpiTables/HeaderGpio.asl), on: every pin
  # is 3.3 V and nothing on the board uses one
  #
  gRK3588TokenSpaceGuid.PcdAcpiHeaderGpioSupported|TRUE
  gRK3588TokenSpaceGuid.PcdHeaderGpioPins|{ 0x18, 0x70, 0x71, 0x7C, 0x6A, 0x7D, 0x8B, 0x2A, 0x2B, 0x7A, 0x79, 0x1C, 0x7B, 0x1D, 0x2C, 0x2F, 0x2E, 0x8C, 0x78, 0x77, 0x8D, 0x87, 0x86, 0x88, 0x89 }
  gRK3588TokenSpaceGuid.PcdHeaderI2cPairs|{ 0x87, 0x86, 0x88, 0x89 }  # I2C5_M2, I2C6_M3
  gRK3588TokenSpaceGuid.PcdHeaderUart|7
  gRK3588TokenSpaceGuid.PcdHeaderUartPins|{ 0x70, 0x71 }  # UART7_M1
  gRK3588TokenSpaceGuid.PcdHeaderSpi|0
  gRK3588TokenSpaceGuid.PcdHeaderSpiPins|{ 0x7B, 0x79, 0x7A, 0x7C }  # SPI0_M3, CS0
  gRK3588TokenSpaceGuid.PcdHeaderPwmPins|{ 0x18, 0x6A, 0x8B, 0x78 }  # PWM7_M0, PWM3_M1, PWM15_M1, PWM8_M2
  gRK3588TokenSpaceGuid.PcdAcpiHeaderGpioDefault|1
  gRK3588TokenSpaceGuid.PcdAcpiHeaderI2c1Default|1
  gRK3588TokenSpaceGuid.PcdAcpiHeaderUartDefault|1
  gRK3588TokenSpaceGuid.PcdAcpiHeaderSpiDefault|1
  gRK3588TokenSpaceGuid.PcdAcpiHeaderPwmDefault|1

  #
  # I2S0: the ES8316 codec
  #
  gRK3588TokenSpaceGuid.PcdI2S0Supported|TRUE

  #
  # HDMI audio on HDMI0 (i2s5_8ch, I2sHdmi0.asl), 16-bit for csaudiork3x
  #
  gRK3588TokenSpaceGuid.PcdHdmiAudioPreset|TRUE
  gRK3588TokenSpaceGuid.PcdHdmiAudioWordLength|16

  #
  # Sound of a USB-C monitor (spdif_tx2, SpdifDp0.asl), and both monitor
  # outputs' sound clocks on every start, also for one plugged in later
  #
  gRK3588TokenSpaceGuid.PcdDp0AudioSupported|TRUE

  #
  # For Windows, as on the Indiedroid Nova (its .dsc explains each); the same
  # regulators: vdd_gpu_s0 RK806 BUCK1, vdd_npu_s0 RK8602 on I2C2, vdd_vdenc_s0
  # BUCK4, the CPUs' RK8602/RK8603 on I2C0 and BUCK2.
  #
  gRK3588TokenSpaceGuid.PcdGpuPowerOnAtBoot|TRUE
  gRK3588TokenSpaceGuid.PcdAcpiNpuSupported|TRUE
  gRK3588TokenSpaceGuid.PcdAcpiNpuDefault|1
  gRK3588TokenSpaceGuid.PcdAcpiVdecSupported|TRUE
  gRK3588TokenSpaceGuid.PcdAcpiVdecDefault|1
  gRK3588TokenSpaceGuid.PcdAcpiVencSupported|TRUE
  gRK3588TokenSpaceGuid.PcdAcpiVencDefault|0
  gRK3588TokenSpaceGuid.PcdAcpiCpuDvfsSupported|TRUE
  gRK3588TokenSpaceGuid.PcdAcpiCpuDvfsDefault|$(CPU_SCALING)
  gRK3588TokenSpaceGuid.PcdAcpiCpuDvfsDiag|$(CPU_SCALING_DIAG)
  gRK3588TokenSpaceGuid.PcdOsGpuRk806Id|0x000
  gRK3588TokenSpaceGuid.PcdOsGpuMicroVolts|750000

  # The power button in Windows: RK806 PWRON, interrupt on GPIO0_A7
  gRK3588TokenSpaceGuid.PcdAcpiPowerKeySupported|TRUE
  gRK3588TokenSpaceGuid.PcdAcpiSleepSupported|TRUE
  gRK3588TokenSpaceGuid.PcdTsadcTshutTemp|110000

  #
  # On-Board fan output
  #
  gRK3588TokenSpaceGuid.PcdHasOnBoardFanOutput|TRUE
  # "Fan Mode" in setup, which RK3588 Control can change in Windows
  # (AcpiTables/Fan.asl): Balanced
  gRK3588TokenSpaceGuid.PcdAcpiFanControlSupported|TRUE
  gRK3588TokenSpaceGuid.PcdAcpiFanControlDefault|1

  #
  # Display support flags and default values
  #
  gRK3588TokenSpaceGuid.PcdDisplayConnectors|{CODE({
    VOP_OUTPUT_IF_HDMI0,
    VOP_OUTPUT_IF_DP0
  })}

################################################################################
#
# Components Section - list of all EDK II Modules needed by this Platform.
#
################################################################################
[Components.common]
  # ACPI Support
  $(PLATFORM_DIRECTORY)/AcpiTables/AcpiTables.inf

  # Device Tree Support
  $(PLATFORM_DIRECTORY)/DeviceTree/Mainline.inf

  # Splash screen logo
  $(VENDOR_DIRECTORY)/Drivers/LogoDxe/LogoDxe.inf

  # The FUSB302 on I2C8 for the Windows USB-C driver
  Platform/Ameridroid/IndiedroidNova/Drivers/NovaUsbcRuntimeDxe/NovaUsbcRuntimeDxe.inf {
    <BuildOptions>
      GCC:*_*_*_CC_FLAGS = -DNOVA_USBC_I2C_BUS=8
  }

  # The 256 MB of RAM behind the MMIO at 0xF0000000
  Silicon/Rockchip/RK3588/Drivers/HiddenRamDxe/HiddenRamDxe.inf
