/** @file
*
*  Copyright (c) 2021, Rockchip Limited. All rights reserved.
*  Copyright (c) 2023-2024, Mario Bălănică <mariobalanica02@gmail.com>
*
*  SPDX-License-Identifier: BSD-2-Clause-Patent
*
**/

#include <Base.h>
#include <Library/DebugLib.h>
#include <Library/IoLib.h>
#include <Library/GpioLib.h>
#include <Library/RK806.h>
#include <Library/Rk3588Pcie.h>
#include <Library/PWMLib.h>
#include <Library/CruLib.h>
#include <Library/TimerLib.h>
#include <Soc.h>
#include <VarStoreData.h>

static struct regulator_init_data  rk806_init_data[] = {
  /* Master PMIC */
  RK8XX_VOLTAGE_INIT (MASTER_BUCK1,  750000),
  RK8XX_VOLTAGE_INIT (MASTER_BUCK3,  750000),
  RK8XX_VOLTAGE_INIT (MASTER_BUCK4,  750000),
  RK8XX_VOLTAGE_INIT (MASTER_BUCK5,  850000),
  // RK8XX_VOLTAGE_INIT(MASTER_BUCK6, 750000),
  RK8XX_VOLTAGE_INIT (MASTER_BUCK7,  2000000),
  RK8XX_VOLTAGE_INIT (MASTER_BUCK8,  3300000),
  RK8XX_VOLTAGE_INIT (MASTER_BUCK10, 1800000),

  RK8XX_VOLTAGE_INIT (MASTER_NLDO1,  750000),
  RK8XX_VOLTAGE_INIT (MASTER_NLDO2,  850000),
  RK8XX_VOLTAGE_INIT (MASTER_NLDO3,  750000),
  RK8XX_VOLTAGE_INIT (MASTER_NLDO4,  850000),
  RK8XX_VOLTAGE_INIT (MASTER_NLDO5,  750000),

  RK8XX_VOLTAGE_INIT (MASTER_PLDO1,  1800000),
  RK8XX_VOLTAGE_INIT (MASTER_PLDO2,  1800000),
  RK8XX_VOLTAGE_INIT (MASTER_PLDO3,  1200000),
  RK8XX_VOLTAGE_INIT (MASTER_PLDO4,  3300000),
  RK8XX_VOLTAGE_INIT (MASTER_PLDO5,  3300000),
  RK8XX_VOLTAGE_INIT (MASTER_PLDO6,  1800000),

  /* No dual PMICs on this platform */
};

VOID
EFIAPI
SdmmcIoMux (
  VOID
  )
{
  /* sdmmc0 iomux (microSD socket) */
  BUS_IOC->GPIO4D_IOMUX_SEL_L  = (0xFFFFUL << 16) | (0x1111); // SDMMC_D0,SDMMC_D1,SDMMC_D2,SDMMC_D3
  BUS_IOC->GPIO4D_IOMUX_SEL_H  = (0x00FFUL << 16) | (0x0011); // SDMMC_CLK,SDMMC_CMD
  PMU1_IOC->GPIO0A_IOMUX_SEL_H = (0x000FUL << 16) | (0x0001); // SDMMC_DET
}

VOID
EFIAPI
SdhciEmmcIoMux (
  VOID
  )
{
  /* sdmmc0 iomux */
  /* Do not override, set by earlier boot stages. */
}

#define NS_CRU_BASE       0xFD7C0000
#define CRU_CLKSEL_CON59  0x03EC
#define CRU_CLKSEL_CON78  0x0438

VOID
EFIAPI
Rk806SpiIomux (
  VOID
  )
{
  /* io mux */
  // BUS_IOC->GPIO1A_IOMUX_SEL_H = (0xFFFFUL << 16) | 0x8888;
  // BUS_IOC->GPIO1B_IOMUX_SEL_L = (0x000FUL << 16) | 0x0008;
  PMU1_IOC->GPIO0A_IOMUX_SEL_H = (0x0FF0UL << 16) | 0x0110;
  PMU1_IOC->GPIO0B_IOMUX_SEL_L = (0xF0FFUL << 16) | 0x1011;
  MmioWrite32 (NS_CRU_BASE + CRU_CLKSEL_CON59, (0x00C0UL << 16) | 0x0080);
}

//
// RK806 registers logged at boot (Rockchip's rk806 driver register map):
// SYS_STS 0x5D, SLEEP_CONFIG0 0x62 (PWRCTRL1 function in [2:0], 2 = power
// down), SYS_CFG3 0x72 (DEV_OFF in bit 0), ON_SOURCE 0x74 and OFF_SOURCE 0x75
// (why the PMIC last switched on and off), PWRON_KEY 0x76.  U-Boot prints the
// same two source registers as "PMIC: RK806 (on=0x.., off=0x..)".  Read
// only; nothing here clears them.
//
STATIC
VOID
Rk806LogPowerState (
  VOID
  )
{
  UINT8  SysSts;
  UINT8  SleepCfg0;
  UINT8  SysCfg3;
  UINT8  OnSource;
  UINT8  OffSource;
  UINT8  PwronKey;

  RK806RegRead (0, 0x5D, &SysSts);
  RK806RegRead (0, 0x62, &SleepCfg0);
  RK806RegRead (0, 0x72, &SysCfg3);
  RK806RegRead (0, 0x74, &OnSource);
  RK806RegRead (0, 0x75, &OffSource);
  RK806RegRead (0, 0x76, &PwronKey);

  DEBUG ((
    DEBUG_ERROR,
    "Nova RK806: on=0x%02x off=0x%02x SYS_STS 0x%02x SLEEP_CONFIG0 0x%02x SYS_CFG3 0x%02x PWRON_KEY 0x%02x\n",
    OnSource,
    OffSource,
    SysSts,
    SleepCfg0,
    SysCfg3,
    PwronKey
    ));
}

VOID
EFIAPI
Rk806Configure (
  VOID
  )
{
  UINTN  RegCfgIndex;

  RK806Init ();

  Rk806LogPowerState ();

  //
  // pmic_sleep (GPIO0_A2) to PWRCTRL1 "power down", as on every RK3588 board.
  // On the Nova TF-A's PSCI SYSTEM_OFF does not raise it: the PMIC would come
  // straight back on.  See RK3588_OFF_BY_RESTART (TF-A patch 0012) and
  // RK3588Dxe's PowerOffWait.c.
  //
  RK806PinSetFunction (MASTER, 1, 2); // rk806_dvs1_pwrdn

  for (RegCfgIndex = 0; RegCfgIndex < ARRAY_SIZE (rk806_init_data); RegCfgIndex++) {
    RK806RegulatorInit (rk806_init_data[RegCfgIndex]);
  }
}

VOID
EFIAPI
SetCPULittleVoltage (
  IN UINT32  Microvolts
  )
{
  struct regulator_init_data  Rk806CpuLittleSupply =
    RK8XX_VOLTAGE_INIT (MASTER_BUCK2, Microvolts);

  RK806RegulatorInit (Rk806CpuLittleSupply);
}

VOID
EFIAPI
NorFspiIomux (
  VOID
  )
{
  /* io mux */
  /* Do not override, set by earlier boot stages. */
}

VOID
EFIAPI
GmacIomux (
  IN UINT32  Id
  )
{
  /* No GMAC here */
}

VOID
EFIAPI
NorFspiEnableClock (
  UINT32  *CruBase
  )
{
  UINTN  BaseAddr = (UINTN)CruBase;

  MmioWrite32 (BaseAddr + 0x087C, 0x0E000000);
}

VOID
EFIAPI
I2cIomux (
  UINT32  id
  )
{
  switch (id) {
    case 0:
      GpioPinSetFunction (0, GPIO_PIN_PD1, 3); // i2c0_scl_m2
      GpioPinSetFunction (0, GPIO_PIN_PD2, 3); // i2c0_sda_m2
      break;
    case 1:
      break;
    case 2:
      GpioPinSetFunction (0, GPIO_PIN_PB7, 9); // i2c2_scl_m0
      GpioPinSetFunction (0, GPIO_PIN_PC0, 9); // i2c2_sda_m0
      break;
    case 3:
      break;
    case 4:
      GpioPinSetFunction (1, GPIO_PIN_PA3, 9); // i2c4_scl_m3
      GpioPinSetFunction (1, GPIO_PIN_PA2, 9); // i2c4_sda_m3
      break;
    case 5:
      GpioPinSetFunction (3, GPIO_PIN_PC7, 9); // i2c5_scl_m0
      GpioPinSetFunction (3, GPIO_PIN_PD0, 9); // i2c5_sda_m0
      break;
    case 6:
      GpioPinSetFunction (4, GPIO_PIN_PB1, 9); // i2c6_scl_m3
      GpioPinSetFunction (4, GPIO_PIN_PB0, 9); // i2c6_sda_m3
      break;
    case 7:
      GpioPinSetFunction (1, GPIO_PIN_PD0, 9); // i2c7_scl_m0
      GpioPinSetFunction (1, GPIO_PIN_PD1, 9); // i2c7_sda_m0
      break;
    default:
      break;
  }
}

VOID
EFIAPI
UsbPortPowerEnable (
  VOID
  )
{
  DEBUG ((DEBUG_INFO, "UsbPortPowerEnable called\n"));

  /*
   * USB-C VBUS (GPIO4_A5) is switched by UsbDpPhyDxe's UsbcDp.c through
   * UsbcPortLib: by what the FUSB302 measures, never against a source, and
   * always on when "USB-C DisplayPort" is off or the chip does not answer.
   */
}

VOID
EFIAPI
Usb2PhyResume (
  VOID
  )
{
  MmioWrite32 (0xfd5d0008, 0x20000000);
  MmioWrite32 (0xfd5d4008, 0x20000000);
  MmioWrite32 (0xfd5d8008, 0x20000000);
  MmioWrite32 (0xfd5dc008, 0x20000000);
  MmioWrite32 (0xfd7f0a10, 0x07000700);
  MmioWrite32 (0xfd7f0a10, 0x07000000);
}

VOID
EFIAPI
PcieIoInit (
  UINT32  Segment
  )
{
  /* Set reset to gpio output mode */
  if (Segment == PCIE_SEGMENT_PCIE20L2) {
    // RTL8111
    GpioPinSetDirection (3, GPIO_PIN_PD1, GPIO_PIN_OUTPUT);
  }
}

VOID
EFIAPI
PciePowerEn (
  UINT32   Segment,
  BOOLEAN  Enable
  )
{
  /* nothing to power on */
}

VOID
EFIAPI
PciePeReset (
  UINT32   Segment,
  BOOLEAN  Enable
  )
{
  if (Segment == PCIE_SEGMENT_PCIE20L2) {
    GpioPinWrite (3, GPIO_PIN_PD1, !Enable);
  }
}

VOID
EFIAPI
HdmiTxIomux (
  IN UINT32  Id
  )
{
  switch (Id) {
    case 0:
      GpioPinSetFunction (4, GPIO_PIN_PC1, 5); // hdmim0_tx0_cec
      GpioPinSetPull (4, GPIO_PIN_PC1, GPIO_PIN_PULL_NONE);
      GpioPinSetFunction (1, GPIO_PIN_PA5, 5); // hdmim0_tx0_hpd
      GpioPinSetPull (1, GPIO_PIN_PA5, GPIO_PIN_PULL_NONE);
      GpioPinSetFunction (4, GPIO_PIN_PB7, 5); // hdmim0_tx0_scl
      GpioPinSetPull (4, GPIO_PIN_PB7, GPIO_PIN_PULL_NONE);
      GpioPinSetFunction (4, GPIO_PIN_PC0, 5); // hdmim0_tx0_sda
      GpioPinSetPull (4, GPIO_PIN_PC0, GPIO_PIN_PULL_NONE);
      break;
  }
}

PWM_DATA  pwm_data = {
  .ControllerID = PWM_CONTROLLER2,
  .ChannelID    = PWM_CHANNEL3,
  .PeriodNs     = 4000000,
  .DutyNs       = 4000000,
  .Polarity     = FALSE,
}; // PWM2_CH3

VOID
EFIAPI
PwmFanIoSetup (
  VOID
  )
{
  GpioPinSetFunction (4, GPIO_PIN_PB4, 0xB); // PWM11_IR_M1
  RkPwmSetConfig (&pwm_data);
  RkPwmEnable (&pwm_data);
}

VOID
EFIAPI
PwmFanSetSpeed (
  IN UINT32  Percentage
  )
{
  pwm_data.DutyNs = pwm_data.PeriodNs * Percentage / 100;
  RkPwmSetConfig (&pwm_data);
}

VOID
EFIAPI
PlatformInitLeds (
  VOID
  )
{
  // No controllable LEDs on this platform
}

VOID
EFIAPI
PlatformSetStatusLed (
  IN BOOLEAN  Enable
  )
{
  // No controllable LEDs on this platform
}

CONST EFI_GUID *
EFIAPI
PlatformGetDtbFileGuid (
  IN UINT32  CompatMode
  )
{
  STATIC CONST EFI_GUID  VendorDtbFileGuid = {
    // DeviceTree/Vendor.inf
    0xd58b4028, 0x43d8, 0x4e97, { 0x87, 0xd4, 0x4e, 0x37, 0x16, 0x13, 0x65, 0x80 }
  };
  STATIC CONST EFI_GUID  MainlineDtbFileGuid = {
    // DeviceTree/Mainline.inf
    0x84492e97, 0xa10f, 0x49a7, { 0x85, 0xe9, 0x02, 0x5d, 0x19, 0x66, 0xb3, 0x43 }
  };

  switch (CompatMode) {
    case FDT_COMPAT_MODE_VENDOR:
      return &VendorDtbFileGuid;
    case FDT_COMPAT_MODE_MAINLINE:
      return &MainlineDtbFileGuid;
  }

  return NULL;
}

/*
 * Bluetooth UART (UART9 M2) and the RTL8821CS control lines, for the
 * Windows rtkh5bt driver (AcpiTables/Bluetooth.asl).  From
 * rk3588s-indiedroid-nova.dts and rk3588-base-pinctrl.dtsi: uart9m2 RX
 * GPIO3 PD4, TX PD5, CTS PD3, RTS PD2 (function 10); BT_REG_ON GPIO0 PD4,
 * BT_WAKE GPIO0 PC6, HOST_WAKE GPIO0 PC5 (pull-down).
 *
 * clk_uart9 from xin24m: 24 MHz gives 115200 with divisor 13 (0.16 % off,
 * the controller's boot speed) and 1500000 with divisor 1 (what Realtek's
 * rtl8821cs_config asks for).  clk-rk3588.c, rk3588-cru.h:
 *
 *   CLKSEL_CON59  [1:0]  clk_uart9 mux = 2 (xin24m)
 *   GATE_CON12    bit 10 pclk_uart9      GATE_CON14    bit 5  sclk_uart9
 *   SOFTRST_CON12 bit 10 SRST_P_UART9    SOFTRST_CON14 bit 5  SRST_S_UART9
 *
 * The radio is left off (both lines low); the driver power-cycles it.
 * Linux reprograms all of this from the device tree.
 */
#define NOVA_CRU_CLKSEL_CON(n)   (NS_CRU_BASE + 0x0300 + (n) * 4)
#define NOVA_CRU_CLKGATE_CON(n)  (NS_CRU_BASE + 0x0800 + (n) * 4)
#define NOVA_CRU_SOFTRST_CON(n)  (NS_CRU_BASE + 0x0A00 + (n) * 4)

STATIC
VOID
BluetoothIoInit (
  VOID
  )
{
  MmioWrite32 (NOVA_CRU_CLKSEL_CON (59), (0x3U << 16) | 0x2U);
  MmioWrite32 (NOVA_CRU_CLKGATE_CON (12), BIT10 << 16);
  MmioWrite32 (NOVA_CRU_CLKGATE_CON (14), BIT5 << 16);
  MmioWrite32 (NOVA_CRU_SOFTRST_CON (12), BIT10 << 16);
  MmioWrite32 (NOVA_CRU_SOFTRST_CON (14), BIT5 << 16);

  GpioPinSetFunction (3, GPIO_PIN_PD4, 10); // uart9_rx_m2
  GpioPinSetFunction (3, GPIO_PIN_PD5, 10); // uart9_tx_m2
  GpioPinSetFunction (3, GPIO_PIN_PD3, 10); // uart9m2_ctsn
  GpioPinSetFunction (3, GPIO_PIN_PD2, 10); // uart9m2_rtsn
  GpioPinSetPull (3, GPIO_PIN_PD4, GPIO_PIN_PULL_UP);
  GpioPinSetPull (3, GPIO_PIN_PD5, GPIO_PIN_PULL_UP);
  GpioPinSetPull (3, GPIO_PIN_PD3, GPIO_PIN_PULL_NONE);
  GpioPinSetPull (3, GPIO_PIN_PD2, GPIO_PIN_PULL_NONE);

  GpioPinWrite (0, GPIO_PIN_PD4, FALSE);    // BT_REG_ON
  GpioPinSetDirection (0, GPIO_PIN_PD4, GPIO_PIN_OUTPUT);
  GpioPinSetFunction (0, GPIO_PIN_PD4, 0);
  GpioPinSetPull (0, GPIO_PIN_PD4, GPIO_PIN_PULL_NONE);
  GpioPinWrite (0, GPIO_PIN_PC6, FALSE);    // BT_WAKE
  GpioPinSetDirection (0, GPIO_PIN_PC6, GPIO_PIN_OUTPUT);
  GpioPinSetFunction (0, GPIO_PIN_PC6, 0);
  GpioPinSetPull (0, GPIO_PIN_PC6, GPIO_PIN_PULL_NONE);

  GpioPinSetFunction (0, GPIO_PIN_PC5, 0);  // HOST_WAKE, unused by the driver
  GpioPinSetDirection (0, GPIO_PIN_PC5, GPIO_PIN_INPUT);
  GpioPinSetPull (0, GPIO_PIN_PC5, GPIO_PIN_PULL_DOWN);
}

/*
 * Wi-Fi: the RTL8821CS WLAN function on the RK3588 SDIO controller
 * (dw_mmc, mmc@fe2d0000), for Windows' sdbus over a dwcmshc build that
 * handles SDIO (AcpiTables/Sdio.asl).
 * From rk3588-base.dtsi, rk3588-base-pinctrl.dtsi and
 * rk3588s-indiedroid-nova.dts:
 *
 *   &sdio: sdiom1 pins, bus-width 4, cap-sd-highspeed, cap-sdio-irq,
 *          non-removable, vmmc vcc_3v3_s3, vqmmc vcc_1v8_s3 (fixed),
 *          power domain RK3588_PD_SDIO
 *   sdio-pwrseq: reset-gpios GPIO0 PC7 active low (WL_REG_ON),
 *          post-power-on-delay 200 ms, ext_clock = HYM8563 CLKOUT
 *   wifi@1: host-wake GPIO0 PA0, level low, pull-down
 *
 * Pins (function 2): GPIO3 PA5 clk (no pull), PA4 cmd, PA0-PA3 d0-d3
 * (pull-up).  Power domain (TF-A plat/rockchip/rk3588/drivers/pmu):
 * PD_SDIO is bit 10 of PMU2_PWR_GATE_SFTCON(1), status repair bit 24 of
 * PMU2_BISR_STATUS(4) (1 = on); bus BUS_ID_SDIO is bit 3 of
 * PMU2_BUS_IDLE_SFTCON(1), idle status bit 19 of PMU2_BUS_IDLE_ST(0).
 * Clocks (clk-rk3588.c, rst-rk3588.c):
 *
 *   CLKSEL_CON172 [1:0] hclk_sdio_root mux (0 = 200 MHz)
 *                 [7:2] cclk_src_sdio div, [9:8] mux (gpll, cpll, xin24m)
 *   GATE_CON75    bit 0 hclk_sdio_root, 1 hclk_sdio_pre, 2 hclk_sdio,
 *                 3 cclk_src_sdio
 *   SOFTRST_CON75 bit 1 H_SDIO_BIU, 2 H_SDIO, 3 SDIO
 *   SDIO_CON0/1   drive and sample phase (CRU 0x0C24, 0x0C28)
 *
 * TF-A's SiP SD/MMC service knows this controller's phase registers but
 * has no rate control for cclk_src_sdio, so the Windows driver cannot set
 * the card clock through it.  The firmware fixes cclk_src_sdio at
 * 100 MHz instead (ciu input 50 MHz after the controller's fixed /2,
 * Sdio.asl "clock-frequency") and the controller's own divider makes
 * 400 kHz, 25 MHz and 50 MHz from it.  Drive phase 90 and sample phase 0
 * are what Linux dw_mmc-rockchip uses below 100 MHz.
 *
 * WL_REG_ON is pulsed low and left high, so the module is powered and out
 * of reset long before Windows enumerates the bus.  The 32.768 kHz sleep
 * clock comes from the HYM8563's CLKOUT, which is on from power-on reset;
 * the firmware does not touch the RTC.  Linux reprograms all of this from
 * the device tree.
 */
#define NOVA_SDIO_CRU_SDIO_CON0    (NS_CRU_BASE + 0x0C24)
#define NOVA_SDIO_CRU_SDIO_CON1    (NS_CRU_BASE + 0x0C28)
#define NOVA_SDIO_PMU2(off)        (SYS_PMU_BASE + (off))
#define NOVA_SDIO_PWR_GATE_SFTCON1 NOVA_SDIO_PMU2 (0x150)
#define NOVA_SDIO_BUS_IDLE_SFTCON1 NOVA_SDIO_PMU2 (0x110)
#define NOVA_SDIO_BUS_IDLE_ST0     NOVA_SDIO_PMU2 (0x120)
#define NOVA_SDIO_BISR_STATUS4     NOVA_SDIO_PMU2 (0x290)
#define NOVA_SDIO_CCLK_HZ          100000000U

STATIC
VOID
SdioWifiIoInit (
  VOID
  )
{
  UINT32  Loop;
  UINT32  Rate;

  /* Power domain, normally on already. */
  if ((MmioRead32 (NOVA_SDIO_BISR_STATUS4) & BIT24) == 0) {
    MmioWrite32 (NOVA_SDIO_PWR_GATE_SFTCON1, BIT10 << 16);
    for (Loop = 0; Loop < 1000 && (MmioRead32 (NOVA_SDIO_BISR_STATUS4) & BIT24) == 0; Loop++) {
      MicroSecondDelay (1);
    }

    DEBUG ((DEBUG_INFO, "Nova SDIO: PD_SDIO was off, now %a\n",
            (MmioRead32 (NOVA_SDIO_BISR_STATUS4) & BIT24) ? "on" : "still off"));
  }

  if ((MmioRead32 (NOVA_SDIO_BUS_IDLE_ST0) & BIT19) != 0) {
    MmioWrite32 (NOVA_SDIO_BUS_IDLE_SFTCON1, BIT3 << 16);
    for (Loop = 0; Loop < 1000 && (MmioRead32 (NOVA_SDIO_BUS_IDLE_ST0) & BIT19) != 0; Loop++) {
      MicroSecondDelay (1);
    }
  }

  /* Clocks: ungate, 200 MHz hclk root, 100 MHz cclk_src_sdio. */
  MmioWrite32 (NOVA_CRU_CLKGATE_CON (75), (BIT0 | BIT1 | BIT2 | BIT3) << 16);
  MmioWrite32 (NOVA_CRU_CLKSEL_CON (172), (0x3U << 16) | 0x0U);
  HAL_CRU_ClkSetFreq (CCLK_SRC_SDIO, NOVA_SDIO_CCLK_HZ);
  MmioWrite32 (NOVA_SDIO_CRU_SDIO_CON0, (0x0FFFU << 16) | (1U << 1)); // drive 90
  MmioWrite32 (NOVA_SDIO_CRU_SDIO_CON1, (0x0FFFU << 16) | 0U);        // sample 0

  /* Controller reset pulse. */
  MmioWrite32 (NOVA_CRU_SOFTRST_CON (75), ((BIT1 | BIT2 | BIT3) << 16) | (BIT1 | BIT2 | BIT3));
  MicroSecondDelay (10);
  MmioWrite32 (NOVA_CRU_SOFTRST_CON (75), (BIT1 | BIT2 | BIT3) << 16);

  /* sdiom1 pins. */
  GpioPinSetFunction (3, GPIO_PIN_PA5, 2);  // sdio_clk_m1
  GpioPinSetFunction (3, GPIO_PIN_PA4, 2);  // sdio_cmd_m1
  GpioPinSetFunction (3, GPIO_PIN_PA0, 2);  // sdio_d0_m1
  GpioPinSetFunction (3, GPIO_PIN_PA1, 2);  // sdio_d1_m1
  GpioPinSetFunction (3, GPIO_PIN_PA2, 2);  // sdio_d2_m1
  GpioPinSetFunction (3, GPIO_PIN_PA3, 2);  // sdio_d3_m1
  GpioPinSetPull (3, GPIO_PIN_PA5, GPIO_PIN_PULL_NONE);
  GpioPinSetPull (3, GPIO_PIN_PA4, GPIO_PIN_PULL_UP);
  GpioPinSetPull (3, GPIO_PIN_PA0, GPIO_PIN_PULL_UP);
  GpioPinSetPull (3, GPIO_PIN_PA1, GPIO_PIN_PULL_UP);
  GpioPinSetPull (3, GPIO_PIN_PA2, GPIO_PIN_PULL_UP);
  GpioPinSetPull (3, GPIO_PIN_PA3, GPIO_PIN_PULL_UP);

  /* WIFI_HOST_WAKE: declared for later use, the driver uses the in-band interrupt. */
  GpioPinSetFunction (0, GPIO_PIN_PA0, 0);
  GpioPinSetDirection (0, GPIO_PIN_PA0, GPIO_PIN_INPUT);
  GpioPinSetPull (0, GPIO_PIN_PA0, GPIO_PIN_PULL_DOWN);

  /* WL_REG_ON (mmc-pwrseq reset, active low): reset pulse, then run. */
  GpioPinWrite (0, GPIO_PIN_PC7, FALSE);
  GpioPinSetDirection (0, GPIO_PIN_PC7, GPIO_PIN_OUTPUT);
  GpioPinSetFunction (0, GPIO_PIN_PC7, 0);
  GpioPinSetPull (0, GPIO_PIN_PC7, GPIO_PIN_PULL_NONE);
  MicroSecondDelay (10000);
  GpioPinWrite (0, GPIO_PIN_PC7, TRUE);

  Rate = HAL_CRU_ClkGetFreq (CCLK_SRC_SDIO);
  DEBUG ((DEBUG_INFO, "Nova SDIO: cclk_src_sdio %u Hz%a, PD %a, WL_REG_ON high\n",
          Rate, Rate == NOVA_SDIO_CCLK_HZ ? "" : " (Sdio.asl assumes 100000000)",
          (MmioRead32 (NOVA_SDIO_BISR_STATUS4) & BIT24) ? "on" : "OFF"));
}

VOID
EFIAPI
PlatformEarlyInit (
  VOID
  )
{
  // Configure various things specific to this platform
  GpioPinSetFunction (4, GPIO_PIN_PA7, 0); // jdet

  BluetoothIoInit ();

  SdioWifiIoInit ();
}
