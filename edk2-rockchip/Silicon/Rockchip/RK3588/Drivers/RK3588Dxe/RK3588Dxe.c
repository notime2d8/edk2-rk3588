/** @file
*
*  Copyright (c) 2021, Rockchip Limited. All rights reserved.
*  Copyright (c) 2023-2024, Mario Bălănică <mariobalanica02@gmail.com>
*
*  SPDX-License-Identifier: BSD-2-Clause-Patent
*
**/

#include <Uefi.h>
#include <Library/ArmLib.h>
#include <Library/CacheMaintenanceLib.h>
#include <Library/DebugLib.h>
#include <Library/DevicePathLib.h>
#include <Library/IoLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/PcdLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/UefiRuntimeServicesTableLib.h>
#include <Library/HiiLib.h>
#include <Library/PrintLib.h>
#include <Library/UefiLib.h>
#include <Library/DxeServicesTableLib.h>
#include <Library/NonDiscoverableDeviceRegistrationLib.h>
#include <Library/CruLib.h>
#include <Library/GpioLib.h>
#include <Library/RK806.h>
#include <Library/Rk3588Pcie.h>
#include <Guid/BootSettingsFormSet.h>
#include <VarStoreData.h>
#include <Soc.h>
#include <RK3588RegsPeri.h>

#include "RK3588Dxe.h"
#include "RK3588DxeFormSetGuid.h"
#include "CpuPerformance.h"
#include "ComboPhy.h"
#include "PciExpress30.h"
#include "ConfigTable.h"
#include "FanControl.h"
#include "HeaderGpio.h"
#include "PowerOffWait.h"
#include "Tsadc.h"
#include "UsbDpPhy.h"
#include "DebugSerialPort.h"
#include "Display.h"
#include "Gpu.h"
#include "HdmiRx.h"
#include "Npu.h"
#include "Vdec.h"
#include "Venc.h"
#include "UsbDebugMonitor.h"

extern UINT8  RK3588DxeHiiBin[];
extern UINT8  RK3588DxeStrings[];

typedef struct {
  VENDOR_DEVICE_PATH          VendorDevicePath;
  EFI_DEVICE_PATH_PROTOCOL    End;
} HII_VENDOR_DEVICE_PATH;

STATIC HII_VENDOR_DEVICE_PATH  mVendorDevicePath = {
  {
    {
      HARDWARE_DEVICE_PATH,
      HW_VENDOR_DP,
      {
        (UINT8)(sizeof (VENDOR_DEVICE_PATH)),
        (UINT8)((sizeof (VENDOR_DEVICE_PATH)) >> 8)
      }
    },
    RK3588DXE_FORMSET_GUID
  },
  {
    END_DEVICE_PATH_TYPE,
    END_ENTIRE_DEVICE_PATH_SUBTYPE,
    {
      (UINT8)(END_DEVICE_PATH_LENGTH),
      (UINT8)((END_DEVICE_PATH_LENGTH) >> 8)
    }
  }
};

#define SATA_CAP         0x0000
#define  SATA_CAP_SSS    BIT27
#define SATA_PI          0x000C
#define SATA_CMD         0x0118
#define  SATA_CMD_FBSCP  BIT22

static UINTN  AhciReg[3] = {
  0xFE210000,
  0xFE220000,
  0xFE230000,
};

STATIC
VOID
InstallSataDevices (
  VOID
  )
{
  UINT32  Index;
  UINT32  PcieSlotIndex;
  UINT32  ComPhyMode[] = {
    PcdGet32 (PcdComboPhy0Mode),
    PcdGet32 (PcdComboPhy1Mode),
    PcdGet32 (PcdComboPhy2Mode)
  };

  for (Index = 0; Index < ARRAY_SIZE (ComPhyMode); Index++) {
    if (ComPhyMode[Index] == COMBO_PHY_MODE_SATA) {
      /* Enable power at the M.2 PCIe/SATA slots */
      switch (Index) {
        case 0:
          PcieSlotIndex = PCIE_SEGMENT_PCIE20L2;
          break;
        case 1:
          PcieSlotIndex = PCIE_SEGMENT_PCIE20L0;
          break;
        case 2:
          PcieSlotIndex = PCIE_SEGMENT_PCIE20L1;
          break;
        default:
          ASSERT (FALSE);
          continue;
      }

      PcieIoInit (PcieSlotIndex);
      PciePowerEn (PcieSlotIndex, TRUE);

      /* Set port implemented flag */
      MmioWrite32 (AhciReg[Index] + SATA_PI, 0x1);

      /* Supports staggered spin-up */
      /* Disable for now, otherwise NetBSD seems to not pick up any drive? */
      MmioAndThenOr32 (AhciReg[Index] + SATA_CAP, ~SATA_CAP_SSS, 0);

      /* Supports FIS-based switching */
      MmioOr32 (AhciReg[Index] + SATA_CMD, SATA_CMD_FBSCP);

      RegisterNonDiscoverableMmioDevice (
        NonDiscoverableDeviceTypeAhci,
        NonDiscoverableDeviceDmaTypeNonCoherent,
        NULL,
        NULL,
        1,
        AhciReg[Index],
        SIZE_4KB
        );
    }
  }
}

/**
  Set the string TargetId, in every language the package has, to Prefix
  followed by the string SourceId of that language.  (As RK3576Dxe does.)
**/
STATIC
VOID
RK3588SetStringPerLanguage (
  IN EFI_HII_HANDLE  HiiHandle,
  IN EFI_STRING_ID   TargetId,
  IN CONST CHAR16    *Prefix,
  IN EFI_STRING_ID   SourceId
  )
{
  CHAR8   *Languages;
  CHAR8   *Lang;
  CHAR8   *Next;
  CHAR16  *Source;
  CHAR16  Text[128];

  Languages = HiiGetSupportedLanguages (HiiHandle);
  if (Languages == NULL) {
    return;
  }

  for (Lang = Languages; *Lang != '\0'; Lang = Next) {
    for (Next = Lang; (*Next != '\0') && (*Next != ';'); Next++) {
    }

    if (*Next == ';') {
      *Next++ = '\0';
    }

    Source = HiiGetString (HiiHandle, SourceId, Lang);
    if (Source == NULL) {
      continue;
    }

    UnicodeSPrint (Text, sizeof (Text), L"%s %s", Prefix, Source);
    HiiSetString (HiiHandle, TargetId, Text, Lang);
    FreePool (Source);
  }

  FreePool (Languages);
}

STATIC
EFI_STATUS
EFIAPI
InstallHiiPages (
  VOID
  )
{
  EFI_STATUS      Status;
  EFI_HII_HANDLE  HiiHandle;
  EFI_HANDLE      DriverHandle;
  CHAR8           *PlatformName;
  CHAR16          Name[64];

  DriverHandle = NULL;
  Status       = gBS->InstallMultipleProtocolInterfaces (
                        &DriverHandle,
                        &gEfiDevicePathProtocolGuid,
                        &mVendorDevicePath,
                        NULL
                        );
  if (EFI_ERROR (Status)) {
    return Status;
  }

  HiiHandle = HiiAddPackages (
                &gRK3588DxeFormSetGuid,
                DriverHandle,
                RK3588DxeStrings,
                RK3588DxeHiiBin,
                NULL
                );

  if (HiiHandle == NULL) {
    gBS->UninstallMultipleProtocolInterfaces (
           DriverHandle,
           &gEfiDevicePathProtocolGuid,
           &mVendorDevicePath,
           NULL
           );
    return EFI_OUT_OF_RESOURCES;
  }

  //
  // Name the form after the board, as RK3576Dxe does: "TaishanPi 4M
  // Platform Configuration" instead of the generic "Rockchip ...", per
  // language.  A failure leaves the static title, so it is not propagated.
  //
  PlatformName = (CHAR8 *)PcdGetPtr (PcdPlatformName);
  if ((PlatformName != NULL) && (PlatformName[0] != '\0')) {
    UnicodeSPrint (Name, sizeof (Name), L"%a", PlatformName);
    RK3588SetStringPerLanguage (
      HiiHandle,
      STRING_TOKEN (STR_FORM_SET_TITLE),
      Name,
      STRING_TOKEN (STR_PLATFORM_CONFIGURATION)
      );
  }

  return EFI_SUCCESS;
}

/**
  The boot settings variables (PlatformBootManagerLib's Boot Settings page):
  DefaultBootOs (DefaultBoot.c, PcdDefaultBootOs): 0 to 5 and 255 mean
  something.  OsPickerTimeout (OsPicker.c, PcdOsPickerTimeout): 0 to 30
  seconds.  BootStyle (BootSettings.c): 0 quick start, 1 normal boot.
  A missing or out of range one is set to its default, as RK3576Dxe does.
**/
STATIC
VOID
SetupDefaultBootOsVariables (
  VOID
  )
{
  EFI_STATUS  Status;
  UINTN       Size;
  UINT8       Var8;

  Size   = sizeof (Var8);
  Status = gRT->GetVariable (L"DefaultBootOs", &gRK3588DxeFormSetGuid, NULL, &Size, &Var8);
  if (EFI_ERROR (Status) || ((Var8 > 5) && (Var8 != 255))) {
    Status = PcdSet8S (PcdDefaultBootOs, FixedPcdGet8 (PcdDefaultBootOsDefault));
    ASSERT_EFI_ERROR (Status);
  }

  Size   = sizeof (Var8);
  Status = gRT->GetVariable (L"OsPickerTimeout", &gRK3588DxeFormSetGuid, NULL, &Size, &Var8);
  if (EFI_ERROR (Status) || (Var8 > 30)) {
    Status = PcdSet8S (PcdOsPickerTimeout, FixedPcdGet8 (PcdOsPickerTimeoutDefault));
    ASSERT_EFI_ERROR (Status);
  }

  Size   = sizeof (Var8);
  Status = gRT->GetVariable (BOOT_STYLE_VARIABLE, &gRK3588DxeFormSetGuid, NULL, &Size, &Var8);
  if (EFI_ERROR (Status) || (Var8 > BOOT_STYLE_NORMAL)) {
    Var8   = BOOT_STYLE_QUICK;
    Status = gRT->SetVariable (
                    BOOT_STYLE_VARIABLE,
                    &gRK3588DxeFormSetGuid,
                    EFI_VARIABLE_NON_VOLATILE | EFI_VARIABLE_BOOTSERVICE_ACCESS | EFI_VARIABLE_RUNTIME_ACCESS,
                    sizeof (Var8),
                    &Var8
                    );
    ASSERT_EFI_ERROR (Status);
  }
}

//
// "Save OS variable changes at reset" (PcdNvStoreFlush): RkFvbDxe
// (RkFvbRt.c) reads it at ExitBootServices. On by default.
//
STATIC
VOID
SetupNvStoreFlushVariables (
  VOID
  )
{
  EFI_STATUS  Status;
  UINTN       Size;
  UINT8       Var8;

  Size   = sizeof (Var8);
  Status = gRT->GetVariable (L"NvStoreFlush", &gRK3588DxeFormSetGuid, NULL, &Size, &Var8);
  if (EFI_ERROR (Status) || (Var8 > 1)) {
    Status = PcdSet8S (PcdNvStoreFlush, 1);
    ASSERT_EFI_ERROR (Status);
  }
}

STATIC
EFI_STATUS
EFIAPI
SetupVariables (
  VOID
  )
{
  SetupCpuPerfVariables ();
  SetupCpuDvfsVariables ();
  SetupSleepVariables ();
  SetupComboPhyVariables ();
  SetupPcie30Variables ();
  SetupConfigTableVariables ();
  SetupCoolingFanVariables ();
  SetupHeaderGpioVariables ();
  SetupUsbDpPhyVariables ();
  SetupDebugSerialPortVariables ();
  SetupDisplayVariables ();
  SetupNpuVariables ();
  SetupVdecVariables ();
  SetupVencVariables ();
  SetupDefaultBootOsVariables ();
  SetupNvStoreFlushVariables ();

  return EFI_SUCCESS;
}

STATIC
VOID
EFIAPI
AfterApplyVariablesInit (
  VOID
  )
{
  InstallSataDevices ();
}

STATIC
VOID
EFIAPI
InstallConfigAppliedProtocol (
  VOID
  )
{
  EFI_HANDLE  Handle = NULL;
  EFI_STATUS  Status;

  Status = gBS->InstallMultipleProtocolInterfaces (
                  &Handle,
                  &gRockchipPlatformConfigAppliedProtocolGuid,
                  NULL,
                  NULL
                  );
  ASSERT_EFI_ERROR (Status);
}

STATIC
VOID
EFIAPI
ApplyVariables (
  VOID
  )
{
  ApplyCpuClockVariables ();
  ApplyComboPhyVariables ();
  ApplyPcie30Variables ();
  ApplyConfigTableVariables ();
  ApplyCoolingFanVariables ();
  ApplyHeaderGpioVariables ();    // after the fan: they share a pin
  ApplyUsbDpPhyVariables ();
  ApplyDebugSerialPortVariables ();
  ApplyDisplayVariables ();

  InstallConfigAppliedProtocol ();

  AfterApplyVariablesInit ();
}

//
// CRU registers of the monitor outputs' sound, high half = write mask.
//
#define DA_CLKSEL(n)      (0xFD7C0300UL + (n) * 4)
#define DA_GATE(n)        (0xFD7C0800UL + (n) * 4)
#define DA_SOFTRST(n)     (0xFD7C0A00UL + (n) * 4)
#define DA_SET(Reg, Mask, Val)  MmioWrite32 ((Reg), ((UINT32)(Mask) << 16) | (UINT32)(Val))

/**
  Sound clocks for DP0 and HDMI0, from AUPLL (786.432 MHz), whatever is
  plugged in now: a monitor plugged in later then has sound too.  Clocks
  only; the OS display driver sets the two controllers up.

  DP0:   spdif_tx2 at 512 fs = 24.576 MHz = AUPLL / 32, no fraction (the
         vendor boards' dp0_sound mclk-fs; the controller samples the SPDIF
         signal with the same clock).  CLKSEL_CON122 [8] source, [7:3]
         divider - 1; CLKSEL_CON124 [1:0] = 0 that clock; GATE_CON57 bits 2
         hclk, 3 source, 5 mclk_spdif2_dp0, 6 mclk_spdif2.  \_SB.SPD2._STA
         and maliwddm (MwR88DpAudClocked) test these values.
  HDMI0: i2s5_8ch at 256 fs = 12.288 MHz = AUPLL / 64 through the fraction,
         the values DwHdmiQpAudio.c writes for a monitor there at power-on.
**/
STATIC
VOID
RK3588SetupDisplayAudio (
  IN VOID
  )
{
  if (!FixedPcdGetBool (PcdDp0AudioSupported)) {
    return;
  }

  DA_SET (DA_CLKSEL (122), 0x1F8, BIT8 | (31 << 3));
  DA_SET (DA_CLKSEL (124), 0x3, 0);
  DA_SET (DA_GATE (57), BIT2 | BIT3 | BIT5 | BIT6, 0);

  if (FixedPcdGetBool (PcdHdmiAudioPreset)) {
    DA_SET (DA_CLKSEL (140), BIT10 | (0x1F << 5), BIT10);
    MmioWrite32 (DA_CLKSEL (141), (1U << 16) | 64);
    DA_SET (DA_CLKSEL (142), 0x3, 1);
    DA_SET (DA_GATE (62), BIT6 | BIT7 | BIT8 | BIT12, 0);
    DA_SET (DA_SOFTRST (62), BIT8 | BIT12, 0);
  }

  DEBUG ((
    DEBUG_INFO,
    "DisplayAudio: AUPLL mode 0x%x, CLKSEL122 0x%x 124 0x%x 140 0x%x 141 0x%x 142 0x%x, GATE57 0x%x 62 0x%x\n",
    (MmioRead32 (0xFD7C0280) >> 6) & 0x3,
    MmioRead32 (DA_CLKSEL (122)),
    MmioRead32 (DA_CLKSEL (124)),
    MmioRead32 (DA_CLKSEL (140)),
    MmioRead32 (DA_CLKSEL (141)),
    MmioRead32 (DA_CLKSEL (142)),
    MmioRead32 (DA_GATE (57)),
    MmioRead32 (DA_GATE (62))
    ));
}

STATIC
VOID
RK3588SetupAudio (
  IN VOID
  )
{
  // Source PLL, ACPI expects this exact rate.
  HAL_CRU_ClkSetFreq (PLL_AUPLL, 786432000);

  RK3588SetupDisplayAudio ();

  // Warning: Only enable I2S if present.
  // E.g. Enabling I2S1 on OPI5+ causes PCIe devices to disappear
  if (FixedPcdGetBool (PcdI2S0Supported)) {
    // Configure I2S0 (e.g. Orange Pi 5 Plus)
    GpioPinSetFunction (1, GPIO_PIN_PD4, 2); // i2s0_sdi0
    GpioPinSetFunction (1, GPIO_PIN_PC7, 1); // i2s0_sdo0

    GpioPinSetFunction (1, GPIO_PIN_PC5, 1); // i2s0_lrck
    GpioPinSetFunction (1, GPIO_PIN_PC3, 1); // i2s0_sclk
    GpioPinSetFunction (1, GPIO_PIN_PC2, 1); // i2s0_mclk

    HAL_CRU_ClkSetMux (CLK_I2S0_8CH_TX_SRC, 0x1); // clk_aupll_mux
    HAL_CRU_ClkSetMux (MCLK_I2S0_8CH_TX, 0x1);    // clk_i2s0_8ch_tx_frac

    // The codec's MCLK pin: i2s0_8ch_mclkout from mclk_i2s0_8ch_tx
    // (CRU_CLKSEL_CON28[3:2]: 0 = TX, 1 = RX, 2 = 12 MHz) and its gate to the
    // pin open (SYS_GRF_SOC_CON6[0] = 0). On 12 MHz the codec converts at
    // 46875 Hz while LRCK runs at 48000, which damages sound both ways.
    MmioWrite32 (0xFD7C0370, 0x000C0000);
    MmioWrite32 (0xFD58C318, 0x00010000);
  }

  if (FixedPcdGetBool (PcdI2S1Supported)) {
    // Configure I2S1 (e.g. Orange Pi 5)
    GpioPinSetFunction (4, GPIO_PIN_PA6, 3); // i2s1m0_sdi1
    GpioPinSetFunction (4, GPIO_PIN_PB4, 3); // i2s1m0_sdo3

    GpioPinSetFunction (4, GPIO_PIN_PA2, 3); // i2s1m0_lrck
    GpioPinSetFunction (4, GPIO_PIN_PA1, 3); // i2s1m0_sclk
    GpioPinSetFunction (4, GPIO_PIN_PA0, 3); // i2s1m0_mclk

    // CLK_I2S1_8CH_TX_SRC fixed parent: PLL_CPLL
    HAL_CRU_ClkSetMux (MCLK_I2S1_8CH_TX, 0x1); // clk_i2s1_8ch_tx_frac
  }
}

/**
  The buses' start clocks, those of Linux (rk3588s.dtsi, assigned-clock-rates
  of the cru node): no OS driver sets them under ACPI.  Source and divider of
  a clock change in one write.  From CPLL (1500 MHz), GPLL (1188 MHz) / 3 and
  their divided clocks.  Clocks with a rate in an ACPI table (I2C, SPI, UART,
  SARADC, I2S) do not come from these.
**/
#define START_CRU_CLKSEL(n)   (0xFD7C0300UL + (n) * 4)
#define START_PMU_CLKSEL(n)   (0xFD7F0300UL + (n) * 4)
#define START_SET(Reg, Mask, Val)  MmioWrite32 ((Reg), ((UINT32)(Mask) << 16) | (UINT32)(Val))

STATIC
VOID
RK3588SetupStartClocks (
  IN VOID
  )
{
  if (HAL_CRU_ClkGetFreq (PLL_CPLL) != 1500000000) {
    DEBUG ((DEBUG_WARN, "StartClocks: CPLL is not at 1500 MHz, bus clocks left alone\n"));
    return;
  }

  // clk_150m_src: [5] CPLL, [4:0] / 10 = 150 MHz.  USB, PCIe and HDMI registers.
  START_SET (START_CRU_CLKSEL (1), 0x3F, BIT5 | (10 - 1));

  // aclk_bus_root: [5] CPLL, [4:0] / 4 = 375 MHz.  Interrupt controller, DMA.
  START_SET (START_CRU_CLKSEL (38), 0x3F, BIT5 | (4 - 1));

  // pclk_center_root: [7:6] clk_100m_src.  DDR monitor, watchdog registers.
  START_SET (START_CRU_CLKSEL (165), 0xC0, 1 << 6);

  // pclk_pmu1_root: [9:8] clk_pmu1_100m_src = 99 MHz.  GPIO0, I2C0 registers.
  // hclk_pmu_cm0_root: [11:10] clk_pmu1_200m_src = 198 MHz.
  START_SET (START_PMU_CLKSEL (1), 0xF00, (0 << 8) | (1 << 10));

  DEBUG ((
    DEBUG_INFO,
    "StartClocks: CLKSEL1 0x%x 38 0x%x 165 0x%x, PMU CLKSEL1 0x%x\n",
    MmioRead32 (START_CRU_CLKSEL (1)),
    MmioRead32 (START_CRU_CLKSEL (38)),
    MmioRead32 (START_CRU_CLKSEL (165)),
    MmioRead32 (START_PMU_CLKSEL (1))
    ));
}

EFI_STATUS
RK3588InitPeripherals (
  IN VOID
  )
{
  DEBUG ((DEBUG_INIT, "RK3588InitPeripherals: Entry\n"));

  RK3588SetupStartClocks ();

  RK3588SetupAudio ();

  Rk806Configure ();

  return EFI_SUCCESS;
}

STATIC VOID
SetFlashAttributeToUncache (
  VOID
  )
{
  EFI_STATUS                       Status;
  EFI_GCD_MEMORY_SPACE_DESCRIPTOR  desp = { 0 };

  Status = gDS->AddMemorySpace (
                  EfiGcdMemoryTypeMemoryMappedIo,
                  PcdGet64 (FspiBaseAddr),
                  SIZE_64KB,
                  EFI_MEMORY_UC | EFI_MEMORY_RUNTIME
                  );
  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "RTC: Failed to add memory space Status = %r\n", Status));
    return;
  }

  Status = gDS->GetMemorySpaceDescriptor (PcdGet64 (FspiBaseAddr), &desp);
  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "%a: GetMemorySpaceDescriptor failed = %x\n", __FUNCTION__, Status));
    return;
  }

  Status = gDS->SetMemorySpaceAttributes (
                  PcdGet64 (FspiBaseAddr),
                  SIZE_64KB,
                  EFI_MEMORY_UC | EFI_MEMORY_RUNTIME
                  );
  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "%a: Failed to set memory attributes Status = %x\n", __FUNCTION__, Status));
  }

  Status = gDS->AddMemorySpace (
                  EfiGcdMemoryTypeMemoryMappedIo,
                  PcdGet64 (CruBaseAddr),
                  SIZE_64KB,
                  EFI_MEMORY_UC | EFI_MEMORY_RUNTIME
                  );
  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "RTC: Failed to add memory space Status = %r\n", Status));
    return;
  }

  Status = gDS->GetMemorySpaceDescriptor (PcdGet64 (CruBaseAddr), &desp);
  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "%a: GetMemorySpaceDescriptor failed = %x\n", __FUNCTION__, Status));
    return;
  }

  Status = gDS->SetMemorySpaceAttributes (
                  PcdGet64 (CruBaseAddr),
                  SIZE_64KB,
                  EFI_MEMORY_UC | EFI_MEMORY_RUNTIME
                  );
  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "%a: Failed to set memory attributes Status = %x\n", __FUNCTION__, Status));
  }
}

STATIC
VOID
EFIAPI
OnEfiVariableWriteArchRegistrationEvent (
  IN  EFI_EVENT  Event,
  IN  VOID       *Context
  )
{
  EFI_STATUS  Status;
  EFI_HANDLE  *HandleBuffer;
  UINTN       NumProtocols;

  Status = gBS->LocateHandleBuffer (
                  ByProtocol,
                  &gEfiVariableWriteArchProtocolGuid,
                  NULL,
                  &NumProtocols,
                  &HandleBuffer
                  );
  if (EFI_ERROR (Status)) {
    if (Status != EFI_NOT_FOUND) {
      DEBUG ((DEBUG_WARN, "Couldn't locate gEfiVariableWriteArchProtocolGuid. Status=%r\n", Status));
    }

    return;
  }

  gBS->CloseEvent (Event);

  Status = SetupVariables ();
  if (Status != EFI_SUCCESS) {
    DEBUG ((DEBUG_ERROR, "Couldn't setup NV vars. Status=%r\n", Status));
  }

  ApplyVariables ();

  PowerOffWaitLog ();

  UsbDebugInit ();

  Status = InstallHiiPages ();
  if (Status != EFI_SUCCESS) {
    DEBUG ((DEBUG_ERROR, "Couldn't install RK3588Dxe HII pages. Status=%r\n", Status));
  }
}

VOID
EFIAPI
RK3588NotifyReadyToBoot (
  IN EFI_EVENT  Event,
  IN VOID       *Context
  )
{
  //
  // We set CPU voltages late on first notification of the ReadyToBoot event because
  // the user should have a chance to dial settings back in case they've set values that are
  // too high and/or the power supply is insufficient. Setting them earlier may prevent this.
  // The default values provide enough performance for the UEFI environment, so there's
  // really no need to set them early.
  //

  DEBUG ((DEBUG_INFO, "%a: called. Configure CPU voltages once.\n", __FUNCTION__));

  ApplyCpuVoltageVariables ();

  if (FixedPcdGetBool (PcdGpuPowerOnAtBoot)) {
    GpuPowerOn ();
  }

  //
  // The HDMI receiver's clocks and resets, for an OS without a clock driver
  // (HdmiRx.c checks PcdHdmiRxSupported).
  //
  HdmiRxPowerOn ();

  //
  // The NPU, only if the board supports it, setup asks for it and the OS
  // gets ACPI (Npu.c checks all three). After the CPU voltages, for the same
  // reason: setup stays reachable if a board cannot take it.
  //
  NpuPowerOn ();

  //
  // The video decoder, under the same three conditions (Vdec.c).
  //
  VdecPowerOn ();

  //
  // The video encoder, likewise (Venc.c).
  //
  VencPowerOn ();

  gBS->CloseEvent (Event);
}

EFI_STATUS
EFIAPI
RK3588EntryPoint (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_STATUS  Status;
  VOID        *EfiVariableArchRegistrationEvent;
  EFI_EVENT   Event;

  //
  // First of all: after a power off, stay dark until a key is pressed.
  //
  PowerOffWait ();

  PlatformEarlyInit ();

  //
  // Thermal shutdown as early as this driver runs, in every config table
  // mode: Linux resets the TSADC at probe and programs its own.
  //
  TsadcInit ();

  //
  // We actually depend on gEfiVariableWriteArchProtocolGuid but don't want to
  // delay the entire driver, so we create a notify event on protocol arrival instead
  // and set up the variables & HII data in the callback.
  //
  EfiCreateProtocolNotifyEvent (
    &gEfiVariableWriteArchProtocolGuid,
    TPL_CALLBACK,
    OnEfiVariableWriteArchRegistrationEvent,
    NULL,
    &EfiVariableArchRegistrationEvent
    );

  Status = EfiCreateEventReadyToBootEx (
             TPL_CALLBACK,
             RK3588NotifyReadyToBoot,
             NULL,
             &Event
             );
  ASSERT_EFI_ERROR (Status);

  Status = RK3588InitPeripherals ();
  if (EFI_ERROR (Status)) {
    return Status;
  }

  SetFlashAttributeToUncache ();

  return Status;
}
