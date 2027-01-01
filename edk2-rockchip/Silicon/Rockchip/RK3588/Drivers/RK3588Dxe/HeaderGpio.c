/** @file
 *
 *  "Header GPIO for Apps": gives the pins of the board's expansion header
 *  their GPIO function, for an ACPI OS whose applications use them (Windows,
 *  rhproxy.sys).  Runs only when the board has the option
 *  (PcdAcpiHeaderGpioSupported), it is on in setup (PcdAcpiHeaderGpio) and
 *  the OS gets ACPI; AcpiPlatformDxe installs the matching SSDT under the
 *  same option.  Otherwise no pin is touched.
 *
 *  The header's two I2C pairs (PcdHeaderI2cPairs) are GPIOs or buses, as
 *  setup says (PcdAcpiHeaderI2c1 and 2), and so is the UART
 *  (PcdHeaderUartPins, PcdAcpiHeaderUart) and the SPI (PcdHeaderSpiPins,
 *  PcdAcpiHeaderSpi).  The PWM pins (PcdHeaderPwmPins, PcdAcpiHeaderPwm)
 *  stay GPIOs here: only the channels' clocks are set, and the OS driver
 *  switches a pin when a program starts its PWM.
 *
 *  Only the function changes.  Direction (input after reset), level and
 *  pull stay as they are: only the user knows what is wired to a pin.  The
 *  serial pins get their pull-ups: an open RX has to read idle.
 *
 *  Copyright (c) 2026, Notime2d8
 *
 *  SPDX-License-Identifier: BSD-2-Clause-Patent
 *
 **/

#include <Library/DebugLib.h>
#include <Library/GpioLib.h>
#include <Library/IoLib.h>
#include <Library/PcdLib.h>
#include <Library/UefiRuntimeServicesTableLib.h>
#include <VarStoreData.h>

#include "RK3588DxeFormSetGuid.h"
#include "HeaderGpio.h"

#define HEADER_GPIO_NONE       0xFF
#define HEADER_I2C_FUNCTION    9
#define HEADER_UART_FUNCTION  10
#define HEADER_SPI_FUNCTION   8

//
// UART0's clocks are in the PMU1 CRU (Linux clk-rk3588.c, rst-rk3588.c):
//   CLKSEL_CON5 [1:0]   clk_uart0: 2 = xin24m
//   CLKGATE_CON2 5, 6   sclk_uart0, pclk_uart0
//   SOFTRST_CON2 5, 6   SRST_S_UART0, SRST_P_UART0
// UART7's are in the CRU: CLKSEL_CON55 [1:0] clk_uart7: 2 = xin24m, bit 8 of
// CLKGATE_CON12 and SOFTRST_CON12 pclk_uart7, bit 15 of 13 sclk_uart7.
// The upper half of each register is the write mask.
//
#define PMU1_CRU_BASE            0xFD7F0000
#define PMU1_CRU_CLKSEL_CON(n)   (PMU1_CRU_BASE + 0x0300 + (n) * 4)
#define PMU1_CRU_CLKGATE_CON(n)  (PMU1_CRU_BASE + 0x0800 + (n) * 4)
#define PMU1_CRU_SOFTRST_CON(n)  (PMU1_CRU_BASE + 0x0A00 + (n) * 4)

//
// SPI1's clocks are in the CRU (same sources):
//   CLKSEL_CON59 [5:4]   clk_spi1: 0 = clk_200m_src
//   CLKGATE_CON14 7, 12  pclk_spi1, clk_spi1
//   SOFTRST_CON14 7, 12  SRST_P_SPI1, SRST_SPI1
// SPI0 has the bits just below: [3:2], and 6 and 11.
//
#define HEADER_CRU_BASE            0xFD7C0000
#define HEADER_CRU_CLKSEL_CON(n)   (HEADER_CRU_BASE + 0x0300 + (n) * 4)
#define HEADER_CRU_CLKGATE_CON(n)  (HEADER_CRU_BASE + 0x0800 + (n) * 4)
#define HEADER_CRU_SOFTRST_CON(n)  (HEADER_CRU_BASE + 0x0A00 + (n) * 4)

//
// The PWM controllers' clocks (same sources), 24 MHz so that periods are exact:
//   CLKSEL_CON59 [13:12]  clk_pwm1: 2 = xin24m
//   CLKSEL_CON60 [1:0]    clk_pwm3: 2 = xin24m
//   CLKGATE_CON15, SOFTRST_CON15 3, 4 PWM1, 6, 7 PWM2, 9, 10 PWM3
//   PMU1 CRU: CLKSEL_CON2 [10:9] clk_pmu1pwm: 2 = xin24m
//             CLKGATE_CON1, SOFTRST_CON1 12, 13
// clk_pwm2 (CLKSEL_CON59 [15:14]) stays as it is: the fan is on that
// controller too.  HeaderGpio.asl reads its rate back.
//
#define HEADER_PWM_CRU_BITS   (BIT3 | BIT4 | BIT6 | BIT7 | BIT9 | BIT10)
#define HEADER_PWM_PMU1_BITS  (BIT12 | BIT13)

#define HEADER_GPIO_BANK(Id)   ((UINT8)((Id) >> 5))
#define HEADER_GPIO_PIN(Id)    ((UINT8)((Id) & 0x1F))

VOID
EFIAPI
SetupHeaderGpioVariables (
  VOID
  )
{
  EFI_STATUS  Status;
  UINTN       Size;
  UINT8       Var8;

  if (!FixedPcdGetBool (PcdAcpiHeaderGpioSupported)) {
    return;
  }

  Size   = sizeof (Var8);
  Status = gRT->GetVariable (L"AcpiHeaderGpio", &gRK3588DxeFormSetGuid, NULL, &Size, &Var8);
  if (EFI_ERROR (Status) || (Var8 > 1)) {
    Status = PcdSet8S (PcdAcpiHeaderGpio, FixedPcdGet8 (PcdAcpiHeaderGpioDefault));
    ASSERT_EFI_ERROR (Status);
  }

  Size   = sizeof (Var8);
  Status = gRT->GetVariable (L"AcpiHeaderI2c1", &gRK3588DxeFormSetGuid, NULL, &Size, &Var8);
  if (EFI_ERROR (Status) || (Var8 > 1)) {
    Status = PcdSet8S (PcdAcpiHeaderI2c1, FixedPcdGet8 (PcdAcpiHeaderI2c1Default));
    ASSERT_EFI_ERROR (Status);
  }

  Size   = sizeof (Var8);
  Status = gRT->GetVariable (L"AcpiHeaderI2c2", &gRK3588DxeFormSetGuid, NULL, &Size, &Var8);
  if (EFI_ERROR (Status) || (Var8 > 1)) {
    Status = PcdSet8S (PcdAcpiHeaderI2c2, FixedPcdGet8 (PcdAcpiHeaderI2c2Default));
    ASSERT_EFI_ERROR (Status);
  }

  Size   = sizeof (Var8);
  Status = gRT->GetVariable (L"AcpiHeaderUart", &gRK3588DxeFormSetGuid, NULL, &Size, &Var8);
  if (EFI_ERROR (Status) || (Var8 > 1)) {
    Status = PcdSet8S (PcdAcpiHeaderUart, FixedPcdGet8 (PcdAcpiHeaderUartDefault));
    ASSERT_EFI_ERROR (Status);
  }

  Size   = sizeof (Var8);
  Status = gRT->GetVariable (L"AcpiHeaderSpi", &gRK3588DxeFormSetGuid, NULL, &Size, &Var8);
  if (EFI_ERROR (Status) || (Var8 > 1)) {
    Status = PcdSet8S (PcdAcpiHeaderSpi, FixedPcdGet8 (PcdAcpiHeaderSpiDefault));
    ASSERT_EFI_ERROR (Status);
  }

  Size   = sizeof (Var8);
  Status = gRT->GetVariable (L"AcpiHeaderPwm", &gRK3588DxeFormSetGuid, NULL, &Size, &Var8);
  if (EFI_ERROR (Status) || (Var8 > 1)) {
    Status = PcdSet8S (PcdAcpiHeaderPwm, FixedPcdGet8 (PcdAcpiHeaderPwmDefault));
    ASSERT_EFI_ERROR (Status);
  }
}

STATIC
VOID
HeaderPwm (
  VOID
  )
{
  CONST UINT8  *Pins;

  Pins = (CONST UINT8 *)PcdGetPtr (PcdHeaderPwmPins);
  if (Pins[0] == HEADER_GPIO_NONE) {
    return;
  }

  MmioWrite32 (HEADER_CRU_CLKSEL_CON (59), (0x3U << 28) | (0x2U << 12));
  MmioWrite32 (HEADER_CRU_CLKSEL_CON (60), (0x3U << 16) | 0x2U);
  MmioWrite32 (PMU1_CRU_CLKSEL_CON (2), (0x3U << 25) | (0x2U << 9));
  MmioWrite32 (HEADER_CRU_CLKGATE_CON (15), HEADER_PWM_CRU_BITS << 16);
  MmioWrite32 (HEADER_CRU_SOFTRST_CON (15), HEADER_PWM_CRU_BITS << 16);
  MmioWrite32 (PMU1_CRU_CLKGATE_CON (1), HEADER_PWM_PMU1_BITS << 16);
  MmioWrite32 (PMU1_CRU_SOFTRST_CON (1), HEADER_PWM_PMU1_BITS << 16);
}

STATIC
VOID
HeaderSpi (
  VOID
  )
{
  CONST UINT8  *Pins;
  UINTN        Index;

  Pins = (CONST UINT8 *)PcdGetPtr (PcdHeaderSpiPins);
  for (Index = 0; Index < 4; Index++) {
    if (Pins[Index] == HEADER_GPIO_NONE) {
      return;
    }
  }

  if (FixedPcdGet8 (PcdHeaderSpi) == 0) {
    MmioWrite32 (HEADER_CRU_CLKSEL_CON (59), (BIT2 | BIT3) << 16);
    MmioWrite32 (HEADER_CRU_CLKGATE_CON (14), (BIT6 | BIT11) << 16);
    MmioWrite32 (HEADER_CRU_SOFTRST_CON (14), (BIT6 | BIT11) << 16);
  } else {
    MmioWrite32 (HEADER_CRU_CLKSEL_CON (59), (BIT4 | BIT5) << 16);
    MmioWrite32 (HEADER_CRU_CLKGATE_CON (14), (BIT7 | BIT12) << 16);
    MmioWrite32 (HEADER_CRU_SOFTRST_CON (14), (BIT7 | BIT12) << 16);
  }

  for (Index = 0; Index < 4; Index++) {
    GpioPinSetFunction (HEADER_GPIO_BANK (Pins[Index]), HEADER_GPIO_PIN (Pins[Index]), HEADER_SPI_FUNCTION);
  }
}

STATIC
VOID
HeaderUart (
  VOID
  )
{
  CONST UINT8  *Pins;
  UINTN        Index;

  Pins = (CONST UINT8 *)PcdGetPtr (PcdHeaderUartPins);
  if ((Pins[0] == HEADER_GPIO_NONE) || (Pins[1] == HEADER_GPIO_NONE)) {
    return;
  }

  if (FixedPcdGet8 (PcdHeaderUart) == 7) {
    MmioWrite32 (HEADER_CRU_CLKSEL_CON (55), (0x3U << 16) | 0x2U);
    MmioWrite32 (HEADER_CRU_CLKGATE_CON (12), (UINT32)BIT8 << 16);
    MmioWrite32 (HEADER_CRU_CLKGATE_CON (13), (UINT32)BIT15 << 16);
    MmioWrite32 (HEADER_CRU_SOFTRST_CON (12), (UINT32)BIT8 << 16);
    MmioWrite32 (HEADER_CRU_SOFTRST_CON (13), (UINT32)BIT15 << 16);
  } else {
    MmioWrite32 (PMU1_CRU_CLKSEL_CON (5), (0x3U << 16) | 0x2U);
    MmioWrite32 (PMU1_CRU_CLKGATE_CON (2), (BIT5 | BIT6) << 16);
    MmioWrite32 (PMU1_CRU_SOFTRST_CON (2), (BIT5 | BIT6) << 16);
  }

  for (Index = 0; Index < 2; Index++) {
    GpioPinSetPull (HEADER_GPIO_BANK (Pins[Index]), HEADER_GPIO_PIN (Pins[Index]), GPIO_PIN_PULL_UP);
    GpioPinSetFunction (HEADER_GPIO_BANK (Pins[Index]), HEADER_GPIO_PIN (Pins[Index]), HEADER_UART_FUNCTION);
  }
}

STATIC
VOID
HeaderI2cPair (
  IN CONST UINT8  *Pair
  )
{
  UINTN  Index;

  for (Index = 0; Index < 2; Index++) {
    if (Pair[Index] != HEADER_GPIO_NONE) {
      GpioPinSetFunction (HEADER_GPIO_BANK (Pair[Index]), HEADER_GPIO_PIN (Pair[Index]), HEADER_I2C_FUNCTION);
    }
  }
}

VOID
EFIAPI
ApplyHeaderGpioVariables (
  VOID
  )
{
  CONST UINT8  *Pins;
  UINTN        Count;
  UINTN        Index;
  UINT8        FanPin;

  if (!FixedPcdGetBool (PcdAcpiHeaderGpioSupported) || (PcdGet8 (PcdAcpiHeaderGpio) != 1) ||
      ((PcdGet32 (PcdConfigTableMode) & CONFIG_TABLE_MODE_ACPI) == 0))
  {
    return;
  }

  Pins  = (CONST UINT8 *)PcdGetPtr (PcdHeaderGpioPins);
  Count = PcdGetSize (PcdHeaderGpioPins);
  for (Index = 0; Index < Count; Index++) {
    if (Pins[Index] != HEADER_GPIO_NONE) {
      GpioPinSetFunction (HEADER_GPIO_BANK (Pins[Index]), HEADER_GPIO_PIN (Pins[Index]), 0);
    }
  }

  Pins = (CONST UINT8 *)PcdGetPtr (PcdHeaderI2cPairs);
  if (PcdGet8 (PcdAcpiHeaderI2c1) == 1) {
    HeaderI2cPair (&Pins[0]);
  }

  if (PcdGet8 (PcdAcpiHeaderI2c2) == 1) {
    HeaderI2cPair (&Pins[2]);
  }

  if (PcdGet8 (PcdAcpiHeaderUart) == 1) {
    HeaderUart ();
  }

  if (PcdGet8 (PcdAcpiHeaderSpi) == 1) {
    HeaderSpi ();
  }

  if (PcdGet8 (PcdAcpiHeaderPwm) == 1) {
    HeaderPwm ();
  }

  //
  // The fan's PWM output, once the user has given up the fan.
  //
  FanPin = FixedPcdGet8 (PcdHeaderGpioFanPin);
  if ((FanPin != HEADER_GPIO_NONE) && (PcdGet8 (PcdAcpiFanControl) == ACPI_FAN_MODE_OFF)) {
    GpioPinSetFunction (HEADER_GPIO_BANK (FanPin), HEADER_GPIO_PIN (FanPin), 0);
  }

  DEBUG ((DEBUG_INFO, "RK3588Dxe: %u header pins for the OS, I2C pairs %u %u, UART %u, SPI %u, PWM %u\n", (UINT32)Count, PcdGet8 (PcdAcpiHeaderI2c1), PcdGet8 (PcdAcpiHeaderI2c2), PcdGet8 (PcdAcpiHeaderUart), PcdGet8 (PcdAcpiHeaderSpi), PcdGet8 (PcdAcpiHeaderPwm)));
}
