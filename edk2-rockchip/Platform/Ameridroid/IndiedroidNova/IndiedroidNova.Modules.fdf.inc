## @file
#
#  Copyright (c) 2023-2024, Mario Bălănică <mariobalanica02@gmail.com>
#
#  SPDX-License-Identifier: BSD-2-Clause-Patent
#
##

  # ACPI Support
  INF RuleOverride = ACPITABLE $(PLATFORM_DIRECTORY)/AcpiTables/AcpiTables.inf

  # Device Tree Support
  INF RuleOverride = DTB $(PLATFORM_DIRECTORY)/DeviceTree/Vendor.inf
  INF RuleOverride = DTB $(PLATFORM_DIRECTORY)/DeviceTree/Mainline.inf

  # Splash screen logo
  INF $(VENDOR_DIRECTORY)/Drivers/LogoDxe/LogoDxe.inf

  # The FUSB302 on I2C6 for the Windows USB-C driver
  INF $(PLATFORM_DIRECTORY)/Drivers/NovaUsbcRuntimeDxe/NovaUsbcRuntimeDxe.inf

  # The 256 MB of RAM behind the MMIO at 0xF0000000
  INF Silicon/Rockchip/RK3588/Drivers/HiddenRamDxe/HiddenRamDxe.inf

