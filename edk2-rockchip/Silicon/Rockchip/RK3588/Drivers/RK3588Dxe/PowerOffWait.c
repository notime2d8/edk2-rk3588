/** @file
  Stay dark after a power off on boards whose PMIC cannot stay off.

  The RK806 switches on whenever its VDC pin is above 0.88 V for 2 ms (datasheet
  4.1.2), and no register stops that.  The Indiedroid Nova feeds VDC from its
  5 V supply (R2264 39K, R2265 10K: about 1 V), so with power connected it comes
  straight back on after DEV_OFF, under every OS.  With RK3588_OFF_BY_RESTART=1 TF-A's PSCI SYSTEM_OFF therefore
  leaves a mark in the PMU0 GRF's OS registers and restarts the chip (patch
  0012).  Those registers keep their value over that restart, and lose it with
  the power.  This runs first in the first driver, before anything drives a
  display, USB or a fan: with the mark there, wait until the power key (RK806
  PWRON) or the recovery key (SARADC channel 1) is pressed, then boot on.

  The mark is cleared before waiting, so the reset button or taking the power
  away always starts the board.

  Copyright (c) 2026, Notime2d8
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <Uefi.h>
#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/DebugLib.h>
#include <Library/IoLib.h>
#include <Library/RK806.h>
#include <Library/SaradcLib.h>
#include <Library/TimerLib.h>
#include <Library/UefiRuntimeServicesTableLib.h>

#include "RK3588DxeFormSetGuid.h"
#include "PowerOffWait.h"

//
// PMU0GRF OS_REG9..12; OS_REG8 (0x80) is Rockchip's boot mode.  TF-A writes
// all four, any one that survived counts.  Same values in TF-A's pmu.h.
//
#define POWER_OFF_MARK_REG(n)  (0xFD588084 + (n) * 4)
#define POWER_OFF_MARK_COUNT   4
#define POWER_OFF_MARK         0x4F46464DU    // "OFFM"

#define RECOVERY_KEY_CHANNEL    1
#define RECOVERY_KEY_PRESS_MAX  100

#define RK806_REG_SYS_STS     0x5D
#define RK806_REG_ON_SOURCE   0x74
#define RK806_REG_OFF_SOURCE  0x75
#define SYS_STS_PWRON         BIT7    // 1: the power key is down

#define WAKE_NONE      0
#define WAKE_POWER     1
#define WAKE_RECOVERY  2

//
// Kept as the variables "PowerLog" (this start) and "PowerLogOff" (the last
// start after a power off), so a card read on a PC tells whether the mark
// survived and how the wait ended.
//
#pragma pack(1)
typedef struct {
  UINT8     Version;
  UINT8     Marks;       // bit n: OS register n held the mark
  UINT8     Wake;        // WAKE_*
  UINT8     OnSource;    // the PMIC's own record, at this start
  UINT8     OffSource;
  UINT8     SysSts;
  UINT16    Seconds;     // spent waiting
} POWER_LOG;
#pragma pack()

STATIC POWER_LOG  mLog = { 1 };

/**
  Sleep about 3 ms with the core's clock stopped: WFE, woken by the generic
  timer's event stream, which needs no interrupt controller.
**/
STATIC
VOID
Nap (
  VOID
  )
{
  __asm__ volatile ("wfe" ::: "memory");
}

STATIC
UINT8
WaitForKey (
  VOID
  )
{
  UINT8    SysSts;
  UINT32   Adc;
  UINTN    Power;
  UINTN    Recovery;
  BOOLEAN  PowerUp;
  BOOLEAN  RecoveryUp;
  UINT64   Frequency;
  UINT64   Start;
  UINT64   Next;
  UINT64   Seconds;
  UINT8    Wake;

  Frequency  = GetPerformanceCounterProperties (NULL, NULL);
  Start      = GetPerformanceCounter ();
  Next       = Start;
  Power      = 0;
  Recovery   = 0;
  PowerUp    = FALSE;
  RecoveryUp = FALSE;
  Wake       = WAKE_NONE;

  while (Wake == WAKE_NONE) {
    Nap ();
    if (GetPerformanceCounter () < Next) {
      continue;
    }

    Next = GetPerformanceCounter () + Frequency / 40;   // every 25 ms

    //
    // A key counts once it has been seen up (the one that started the power
    // off may still be down) and then down in two readings in a row.  A
    // failed reading is neither.
    //
    if (!RETURN_ERROR (RK806RegRead (0, RK806_REG_SYS_STS, &SysSts))) {
      if ((SysSts & SYS_STS_PWRON) == 0) {
        PowerUp = TRUE;
        Power   = 0;
      } else if (PowerUp && (++Power >= 2)) {
        Wake = WAKE_POWER;
      }
    }

    if (!RETURN_ERROR (SaradcReadChannel (RECOVERY_KEY_CHANNEL, &Adc))) {
      if (Adc >= RECOVERY_KEY_PRESS_MAX) {
        RecoveryUp = TRUE;
        Recovery   = 0;
      } else if (RecoveryUp && (++Recovery >= 2)) {
        Wake = WAKE_RECOVERY;
      }
    }
  }

  Seconds      = DivU64x64Remainder (GetPerformanceCounter () - Start, Frequency, NULL);
  mLog.Seconds = (UINT16)MIN (Seconds, MAX_UINT16);
  return Wake;
}

VOID
PowerOffWait (
  VOID
  )
{
  UINTN  Index;
  UINTN  Hcntl;

  for (Index = 0; Index < POWER_OFF_MARK_COUNT; Index++) {
    if (MmioRead32 (POWER_OFF_MARK_REG (Index)) == POWER_OFF_MARK) {
      mLog.Marks |= (UINT8)(1U << Index);
      MmioWrite32 (POWER_OFF_MARK_REG (Index), 0);
    }
  }

  RK806Init ();
  RK806RegRead (0, RK806_REG_ON_SOURCE, &mLog.OnSource);
  RK806RegRead (0, RK806_REG_OFF_SOURCE, &mLog.OffSource);
  RK806RegRead (0, RK806_REG_SYS_STS, &mLog.SysSts);

  if (mLog.Marks == 0) {
    return;
  }

  //
  // Event stream: EVNTEN (bit 2), one event each time bit 15 of the 24 MHz
  // counter rises or falls (EVNTI, bits 7:4), 2.7 ms at the most.
  //
  __asm__ volatile ("mrs %0, cnthctl_el2" : "=r" (Hcntl));
  __asm__ volatile ("msr cnthctl_el2, %0; isb" :: "r" ((Hcntl & ~(UINTN)0xF8) | (15U << 4) | BIT2));

  mLog.Wake = WaitForKey ();

  __asm__ volatile ("msr cnthctl_el2, %0; isb" :: "r" (Hcntl));

  DEBUG ((
    DEBUG_ERROR,
    "Power off: started by the %a key after %u s\n",
    mLog.Wake == WAKE_POWER ? "power" : "recovery",
    mLog.Seconds
    ));
}

VOID
PowerOffWaitLog (
  VOID
  )
{
  POWER_LOG   Old;
  CHAR16      *Name;
  UINTN       Size;
  EFI_STATUS  Status;

  Name   = (mLog.Marks != 0) ? L"PowerLogOff" : L"PowerLog";
  Size   = sizeof (Old);
  Status = gRT->GetVariable (Name, &gRK3588DxeFormSetGuid, NULL, &Size, &Old);
  if (!EFI_ERROR (Status) && (Size == sizeof (Old)) && (CompareMem (&Old, &mLog, sizeof (Old)) == 0)) {
    return;
  }

  gRT->SetVariable (
         Name,
         &gRK3588DxeFormSetGuid,
         EFI_VARIABLE_NON_VOLATILE | EFI_VARIABLE_BOOTSERVICE_ACCESS | EFI_VARIABLE_RUNTIME_ACCESS,
         sizeof (mLog),
         &mLog
         );
}
