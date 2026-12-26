## @file
#
#  Copyright (c) 2014-2018, Linaro Limited. All rights reserved.
#  Copyright (c) 2023-2024, Mario Bălănică <mariobalanica02@gmail.com>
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
  PLATFORM_NAME                  = IndiedroidNova
  PLATFORM_VENDOR                = Ameridroid
  PLATFORM_GUID                  = 247fa541-ba0c-478e-ba76-4e00450f7f11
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

  # GMAC is not exposed
  DEFINE RK3588_GMAC_ENABLE = FALSE

  # No status LED on this platform.
  DEFINE RK_STATUS_LED_ENABLE = FALSE

  #
  # HYM8563 RTC support
  # I2C location configured by PCDs below.
  #
  DEFINE RK_RTC8563_ENABLE = TRUE

  # TRUE (build.sh --edk2-flags "-D HEADER_APPS_ON=TRUE"): "Header GPIO for
  # Apps" on, pins 3 and 5 I2C and 8 and 10 serial until setup says otherwise, for a board
  # whose setup menu nobody can reach
  DEFINE HEADER_APPS_ON = FALSE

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
  gRockchipTokenSpaceGuid.PcdPlatformName|"Indiedroid Nova"
  gRockchipTokenSpaceGuid.PcdPlatformVendorName|"ameriDroid"
  gRockchipTokenSpaceGuid.PcdFamilyName|"Indiedroid"
  gRockchipTokenSpaceGuid.PcdProductUrl|"https://indiedroid.us"
  gRockchipTokenSpaceGuid.PcdDeviceTreeName|"rk3588s-9tripod-linux"

  # I2C
  #  i2c0 0x42, 0x43: RK8602/RK8603 vdd_cpu_big0/1_s0
  #  i2c2 0x42: RK8602 vdd_npu_s0 (NPU option, RK3588Dxe Npu.c)
  #  i2c6 0x51: HYM8563 RTC; the FUSB302 at 0x22 is UsbcPortLib's
  #  i2c7 0x11: ES8388 codec
  gRockchipTokenSpaceGuid.PcdI2cSlaveAddresses|{ 0x42, 0x43, 0x42, 0x51, 0x11 }
  gRockchipTokenSpaceGuid.PcdI2cSlaveBuses|{ 0x0, 0x0, 0x2, 0x6, 0x7 }
  gRockchipTokenSpaceGuid.PcdI2cSlaveBusesRuntimeSupport|{ FALSE, FALSE, FALSE, TRUE, FALSE }
  # Hardware spinlock 6 of 64, shared with AcpiTables/Clock.asl
  gRockchipTokenSpaceGuid.PcdI2cRuntimeHwLockAddress|0xFE5A0018
  gRockchipTokenSpaceGuid.PcdRk860xRegulatorAddresses|{ 0x42, 0x43, 0x42 }
  gRockchipTokenSpaceGuid.PcdRk860xRegulatorBuses|{ 0x0, 0x0, 0x2 }
  gRockchipTokenSpaceGuid.PcdRk860xRegulatorTags|{ $(SCMI_CLK_CPUB01), $(SCMI_CLK_CPUB23), $(SCMI_CLK_NPU) }
  gPcf8563RealTimeClockLibTokenSpaceGuid.PcdI2cSlaveAddress|0x51
  gRockchipTokenSpaceGuid.PcdRtc8563Bus|0x6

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

  #
  # The USB-C port is run by the firmware (Library/UsbcPortLib: FUSB302 on
  # I2C6, VBUS GPIO4_A5, SBU bias GPIO4_A0/A1): lanes by plug orientation
  # and DisplayPort Alt Mode for DP0, "USB-C DisplayPort" in setup, on by
  # default. Off, PcdDp0LaneMux above applies and VBUS is always on, as
  # upstream. I2C6 also has the RTC the firmware reads for the OS, so the
  # Windows driver (novausbcpd, AcpiTables/UsbC.asl) reaches the FUSB302
  # through Drivers/NovaUsbcRuntimeDxe. An empty port keeps VBUS on for a
  # Windows without that driver.
  #
  gRK3588TokenSpaceGuid.PcdUsbcDpSupported|TRUE
  gRK3588TokenSpaceGuid.PcdUsbcDpDefault|1

  #
  # I2S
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
  # Leave PD_GPU on and the GPU clocked for the OS (ACPI device GPU0,
  # RKCP7410, wddm-mali's maliwddm). vdd_gpu_s0 (RK806 BUCK1) is 750 mV,
  # what that driver's 750 MHz needs.
  #
  gRK3588TokenSpaceGuid.PcdGpuPowerOnAtBoot|TRUE

  #
  # NPU for Windows (woa-rockchip-npu) and video decoder (woa-rockchip
  # vdpu383): setup options, both on by default (their maintainer's default
  # for the video decoder is off).
  # vdd_npu_s0 is the RK8602 at 0x42 on i2c2 (rk3588s-indiedroid-nova.dts).
  #
  gRK3588TokenSpaceGuid.PcdAcpiNpuSupported|TRUE
  gRK3588TokenSpaceGuid.PcdAcpiNpuDefault|1
  gRK3588TokenSpaceGuid.PcdAcpiVdecSupported|TRUE
  gRK3588TokenSpaceGuid.PcdAcpiVdecDefault|1

  #
  # Video encoder for Windows (woa-rockchip rkvenc): "Video encoder
  # (experimental)", off by default. vdd_vdenc_s0 is RK806 BUCK4, 750 mV,
  # shared with the decoder.
  #
  gRK3588TokenSpaceGuid.PcdAcpiVencSupported|TRUE
  gRK3588TokenSpaceGuid.PcdAcpiVencDefault|0

  #
  # CPU frequency scaling for Windows (ACPI CPPC): "CPU Frequency Scaling",
  # on by default (saved as AcpiCpuDvfsOn, so that an
  # "off" saved by older firmware does not count). Same regulators as the TaishanPi 4M:
  # RK8602/RK8603 on I2C0 and RK806 BUCK2.
  #
  gRK3588TokenSpaceGuid.PcdAcpiCpuDvfsSupported|TRUE
  gRK3588TokenSpaceGuid.PcdAcpiCpuDvfsDefault|$(CPU_SCALING)
  gRK3588TokenSpaceGuid.PcdAcpiCpuDvfsDiag|$(CPU_SCALING_DIAG)

  #
  # GPU and NPU speed set from Windows: vdd_gpu_s0 is RK806 BUCK1, 750 mV
  # (RockchipPlatformLib.c), and feeds the GPU's memories too.
  #
  gRK3588TokenSpaceGuid.PcdOsGpuRk806Id|0x000
  gRK3588TokenSpaceGuid.PcdOsGpuMicroVolts|750000

  # The power button in Windows: RK806 PWRON, interrupt on GPIO0_A7
  gRK3588TokenSpaceGuid.PcdAcpiPowerKeySupported|TRUE

  #
  # Modern Standby for Windows: "Modern Standby (sleep)" and "CPU Idle
  # States", both off by default until board-tested.
  #
  gRK3588TokenSpaceGuid.PcdAcpiSleepSupported|TRUE

  #
  # 40-pin header GPIO for Windows apps: "Header GPIO for Apps", off by
  # default. (GPIO bank << 5) | pin, in the order of AcpiTables/HeaderGpio.asl,
  # which has the pin map. Pin 38 (GPIO4_B4) is also the fan's PWM11_IR_M1.
  #
  gRK3588TokenSpaceGuid.PcdAcpiHeaderGpioSupported|TRUE
  gRK3588TokenSpaceGuid.PcdHeaderGpioPins|{ 0x26, 0x83, 0x84, 0x2C, 0x18, 0x2D, 0x74, 0x68, 0x69, 0x6F, 0x70, 0x75, 0x71, 0x1B, 0x73, 0x24, 0x29, 0x86, 0x2A, 0x8D, 0x82, 0x8B, 0x3F, 0x3E, 0x30, 0x31 }
  gRK3588TokenSpaceGuid.PcdHeaderGpioFanPin|0x8C
  gRK3588TokenSpaceGuid.PcdHeaderI2cPairs|{ 0x3F, 0x3E, 0x30, 0x31 }  # pins 3/5 I2C8_M2, 27/28 I2C3_M0
  gRK3588TokenSpaceGuid.PcdHeaderUartPins|{ 0x83, 0x84 }  # pins 8/10 UART0_M2 TX, RX
  gRK3588TokenSpaceGuid.PcdHeaderSpiPins|{ 0x71, 0x70, 0x6F, 0x73 }  # pins 23/21/19/26 SPI1_M1 SCLK, MISO, MOSI, CS1
  gRK3588TokenSpaceGuid.PcdHeaderPwmPins|{ 0x18, 0x68, 0x69, 0x8D, 0x8B }  # pins 12/16/18/36/40 PWM7_M0, PWM9_M0, PWM2_M1, PWM12_M1, PWM15_M1
!if $(HEADER_APPS_ON) == TRUE
  gRK3588TokenSpaceGuid.PcdAcpiHeaderGpioDefault|1
  gRK3588TokenSpaceGuid.PcdAcpiHeaderI2c1Default|1
  gRK3588TokenSpaceGuid.PcdAcpiHeaderUartDefault|1
  gRK3588TokenSpaceGuid.PcdAcpiHeaderSpiDefault|1
  gRK3588TokenSpaceGuid.PcdAcpiHeaderPwmDefault|1
!endif

  #
  # On-Board fan output
  #
  gRK3588TokenSpaceGuid.PcdHasOnBoardFanOutput|TRUE
  # "Fan Mode" in setup: Always on (default, full speed), Off, or Windows
  # switches the fan from the package zone (AcpiTables/Fan.asl)
  gRK3588TokenSpaceGuid.PcdAcpiFanControlSupported|TRUE
  gRK3588TokenSpaceGuid.PcdAcpiFanControlDefault|0

  #
  # Temperature sensors and the hardware thermal reset at 110 C (Tsadc.c)
  #
  gRK3588TokenSpaceGuid.PcdTsadcTshutTemp|110000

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
  $(PLATFORM_DIRECTORY)/DeviceTree/Vendor.inf
  $(PLATFORM_DIRECTORY)/DeviceTree/Mainline.inf

  # Splash screen logo
  $(VENDOR_DIRECTORY)/Drivers/LogoDxe/LogoDxe.inf

  # The FUSB302 on I2C6 for the Windows USB-C driver
  $(PLATFORM_DIRECTORY)/Drivers/NovaUsbcRuntimeDxe/NovaUsbcRuntimeDxe.inf

  # The 256 MB of RAM behind the MMIO at 0xF0000000
  Silicon/Rockchip/RK3588/Drivers/HiddenRamDxe/HiddenRamDxe.inf

