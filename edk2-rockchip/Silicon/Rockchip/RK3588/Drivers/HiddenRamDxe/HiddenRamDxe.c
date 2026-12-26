/** @file
 *
 *  The 256 MB of RAM that 0xF0000000 - 0xFFFFFFFF holds back from the CPU.
 *
 *  The RK3588 has its MMIO there, in front of the RAM with the same
 *  addresses. Rockchip's DDR init (v1.09 and later, res_space_remap_all=1)
 *  makes that RAM reachable above the end of the rest and lists it as a bank
 *  of its own in the DDR_MEM tag: 0x2F0000000 with 8 GB. This driver looks
 *  for such a bank, checks that it is RAM, that it is no second address of
 *  RAM already in use, and that it holds what is written to it, and only
 *  then adds it. Nothing is touched when the tag has no such bank.
 *
 *  Only when the OS asked for it, for one start: the variable RamTry
 *  (gRockchipTokenSpaceGuid; UINT8, bit 1). It is deleted at EndOfDxe, and
 *  nothing is touched before the store without it is on the disk: should this
 *  start hang, the next one is a normal one.
 *
 *  At every start it gives the OS the 16 MB kept for OP-TEE, which the open
 *  source BL31 never starts (on the board since 2026-12-25).
 *
 *  The work is done after ReadyToBoot. The screen is on by then, and the
 *  drivers, some of them with 32-bit DMA, have their memory.
 *
 *  What it found is in the volatile variable HiddenRam (same GUID), for the
 *  OS to read.
 *
 *  Copyright (c) 2026, Notime2d8
 *
 *  SPDX-License-Identifier: BSD-2-Clause-Patent
 *
 **/

#include <PiDxe.h>
#include <IndustryStandard/ArmStdSmc.h>
#include <Library/ArmSmcLib.h>
#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/CacheMaintenanceLib.h>
#include <Library/DebugLib.h>
#include <Library/DxeServicesTableLib.h>
#include <Library/PcdLib.h>
#include <Library/RkAtagsLib.h>
#include <Library/SdramLib.h>
#include <Library/TimerLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/UefiRuntimeServicesTableLib.h>
#include <Guid/EventGroup.h>
#include <Protocol/Cpu.h>

#define HOLE_BASE  0xF0000000ULL
#define HOLE_SIZE  SIZE_256MB

//
// Alias probes: one per MB, off the start of each 256 MB block, whose first
// 2 MB hold BL31.
//
#define PROBE_STEP   SIZE_1MB
#define PROBE_START  (SIZE_4MB + 0x40)

//
// What a HOB of other RAM here has. A buffer for DMA needs WC or UC.
//
#define RAM_CAPABILITIES  (EFI_MEMORY_WC | EFI_MEMORY_WT | EFI_MEMORY_WB)

//
// Reserved by PlatformLib (Rk3588Mem.c).
//
#define OPTEE_BASE  0x08400000ULL
#define OPTEE_SIZE  SIZE_16MB

#define TRY_VARIABLE    L"RamTry"
#define TRY_ATTRIBUTES  (EFI_VARIABLE_NON_VOLATILE | EFI_VARIABLE_BOOTSERVICE_ACCESS | EFI_VARIABLE_RUNTIME_ACCESS)
#define TRY_HIDDEN      BIT1

#define HIDDEN_RAM_VERSION  3

typedef enum {
  HiddenRamNoTag      = 1,   // no DDR_MEM tag
  HiddenRamNoBank     = 2,   // the tag has no such bank
  HiddenRamMapFailed  = 3,   // could not be mapped
  HiddenRamAlias      = 4,   // Address is the other address of RAM in use
  HiddenRamBadData    = 5,   // Address did not hold what was written
  HiddenRamAddFailed  = 6,   // good, but could not be added (Status)
  HiddenRamAdded      = 7,   // the OS has it
  HiddenRamNotSaved   = 8,   // RamTry could not be taken off the disk
  HiddenRamNotAsked   = 9
} HIDDEN_RAM_RESULT;

typedef enum {
  OpteeRamFreed     = 1,     // the OS has it
  OpteeRamInUse     = 2,     // BL31 runs a trusted OS
  OpteeRamFailed    = 3      // OpteeStatus
} OPTEE_RAM_RESULT;

#pragma pack(1)
typedef struct {
  UINT32    Version;
  UINT32    Result;          // HIDDEN_RAM_RESULT
  UINT64    Status;          // EFI_STATUS of the step that failed
  UINT64    Base;
  UINT64    Size;
  UINT64    Address;
  UINT64    Expected;
  UINT64    Found;
  UINT64    TestMicroSeconds;
  UINT64    SdramSize;       // from the DDR init's registers
  UINT32    BankCount;       // the tag's: Bank[0..n-1] starts, [n..2n-1] sizes
  UINT32    TagFlags;
  UINT64    Bank[20];
  UINT32    OpteeResult;     // OPTEE_RAM_RESULT
  UINT32    Asked;           // RamTry
  UINT64    OpteeStatus;
} HIDDEN_RAM_REPORT;
#pragma pack()

STATIC HIDDEN_RAM_REPORT  mReport;
STATIC UINT32             mSaves;

STATIC
UINT64
ReadFromRam (
  IN UINT64  Address
  )
{
  WriteBackInvalidateDataCacheRange ((VOID *)(UINTN)Address, sizeof (UINT64));
  return *(volatile UINT64 *)(UINTN)Address;
}

STATIC
VOID
WriteToRam (
  IN UINT64  Address,
  IN UINT64  Value
  )
{
  *(volatile UINT64 *)(UINTN)Address = Value;
  WriteBackInvalidateDataCacheRange ((VOID *)(UINTN)Address, sizeof (UINT64));
}

/**
  Whether a write to the bank shows up anywhere in the RAM already in use.
  Each word written is put back before the next, so RAM behind an alias is
  as it was.
**/
STATIC
BOOLEAN
IsAlias (
  IN UINT64  Base,
  IN UINT64  Top
  )
{
  UINT64   Offset;
  UINT64   Block;
  UINT64   Saved;
  UINT64   Marker;
  BOOLEAN  Alias;
  EFI_TPL  Tpl;

  Alias = FALSE;

  for (Offset = PROBE_START; Offset < HOLE_SIZE && !Alias; Offset += PROBE_STEP) {
    Tpl = gBS->RaiseTPL (TPL_HIGH_LEVEL);

    for (Block = 0; Block < Top; Block += HOLE_SIZE) {
      if (Block != HOLE_BASE) {
        ReadFromRam (Block + Offset);
      }
    }

    Saved  = ReadFromRam (Base + Offset);
    Marker = ~Saved ^ (0x9E3779B97F4A7C15ULL * (Offset + 1));
    WriteToRam (Base + Offset, Marker);

    for (Block = 0; Block < Top; Block += HOLE_SIZE) {
      if ((Block != HOLE_BASE) && (ReadFromRam (Block + Offset) == Marker)) {
        mReport.Address  = Block + Offset;
        mReport.Expected = Saved;
        mReport.Found    = Marker;
        Alias            = TRUE;
        break;
      }
    }

    WriteToRam (Base + Offset, Saved);
    if (Alias) {
      ReadFromRam (Block + Offset);
    }

    gBS->RestoreTPL (Tpl);
  }

  return Alias;
}

/**
  Every word gets a value made from its own address, then the inverse, so
  that a stuck bit and a word that answers at two addresses both show.
**/
STATIC
BOOLEAN
HoldsData (
  IN UINT64  Base,
  IN UINT64  Size
  )
{
  volatile UINT64  *Ram;
  UINT64           Index;
  UINT64           Count;
  UINT64           Flip;
  UINT64           Value;
  UINT64           Found;
  UINTN            Pass;

  Ram   = (volatile UINT64 *)(UINTN)Base;
  Count = Size / sizeof (UINT64);

  for (Pass = 0; Pass < 2; Pass++) {
    Flip = (Pass == 0) ? 0 : MAX_UINT64;

    for (Index = 0; Index < Count; Index++) {
      Ram[Index] = ((Base + Index * sizeof (UINT64)) * 0x9E3779B97F4A7C15ULL) ^ Flip;
    }

    WriteBackInvalidateDataCacheRange ((VOID *)(UINTN)Base, (UINTN)Size);

    for (Index = 0; Index < Count; Index++) {
      Value = ((Base + Index * sizeof (UINT64)) * 0x9E3779B97F4A7C15ULL) ^ Flip;
      Found = Ram[Index];
      if (Found != Value) {
        mReport.Address  = Base + Index * sizeof (UINT64);
        mReport.Expected = Value;
        mReport.Found    = Found;
        return FALSE;
      }
    }
  }

  // No test pattern is left for the OS to find.
  ZeroMem ((VOID *)(UINTN)Base, (UINTN)Size);
  WriteBackInvalidateDataCacheRange ((VOID *)(UINTN)Base, (UINTN)Size);
  return TRUE;
}

STATIC
HIDDEN_RAM_RESULT
AddHiddenRam (
  VOID
  )
{
  RKATAG_DDR_MEM         *Tag;
  EFI_CPU_ARCH_PROTOCOL  *Cpu;
  EFI_STATUS             Status;
  UINT64                 Base;
  UINT64                 Size;
  UINT64                 Top;
  UINT64                 Start;
  UINT32                 Index;
  HIDDEN_RAM_RESULT      Result;

  Top               = SdramGetMemorySize ();
  mReport.SdramSize = Top;

  Tag = RkAtagsGetDdrMem ();
  if (Tag == NULL) {
    return HiddenRamNoTag;
  }

  mReport.BankCount = Tag->Count;
  mReport.TagFlags  = Tag->Flags;
  CopyMem (mReport.Bank, Tag->Bank, sizeof (mReport.Bank));

  if ((Tag->Count == 0) || (Tag->Count > ARRAY_SIZE (Tag->Bank) / 2)) {
    return HiddenRamNoBank;
  }

  Base = 0;
  Size = 0;
  for (Index = 0; Index < Tag->Count; Index++) {
    if ((mReport.Bank[Index] >= MAX (Top, SIZE_4GB)) &&
        ((mReport.Bank[Index] & MAX_UINT32) == HOLE_BASE) &&
        (mReport.Bank[Index] < 0x800000000ULL) &&
        (mReport.Bank[Tag->Count + Index] == HOLE_SIZE))
    {
      Base = mReport.Bank[Index];
      Size = HOLE_SIZE;
    }
  }

  if (Base == 0) {
    return HiddenRamNoBank;
  }

  mReport.Base = Base;
  mReport.Size = Size;

  Status = gBS->LocateProtocol (&gEfiCpuArchProtocolGuid, NULL, (VOID **)&Cpu);
  if (!EFI_ERROR (Status)) {
    Status = gDS->AddMemorySpace (EfiGcdMemoryTypeReserved, Base, Size, EFI_MEMORY_WB);
  }

  if (!EFI_ERROR (Status)) {
    Status = Cpu->SetMemoryAttributes (Cpu, Base, Size, EFI_MEMORY_WB | EFI_MEMORY_XP);
  }

  if (EFI_ERROR (Status)) {
    mReport.Status = Status;
    return HiddenRamMapFailed;
  }

  Start = GetTimeInNanoSecond (GetPerformanceCounter ());
  if (IsAlias (Base, Top)) {
    Result = HiddenRamAlias;
  } else if (!HoldsData (Base, Size)) {
    Result = HiddenRamBadData;
  } else {
    Result = HiddenRamAdded;
  }

  mReport.TestMicroSeconds = (GetTimeInNanoSecond (GetPerformanceCounter ()) - Start) / 1000;

  if (Result != HiddenRamAdded) {
    Cpu->SetMemoryAttributes (Cpu, Base, Size, EFI_MEMORY_WB | EFI_MEMORY_RP | EFI_MEMORY_XP);
    gDS->RemoveMemorySpace (Base, Size);
    return Result;
  }

  Status = gDS->RemoveMemorySpace (Base, Size);
  if (!EFI_ERROR (Status)) {
    Status = gDS->AddMemorySpace (EfiGcdMemoryTypeSystemMemory, Base, Size, RAM_CAPABILITIES);
  }

  if (!EFI_ERROR (Status)) {
    // Maps it again too, executable, as all other RAM here.
    Status = gDS->SetMemorySpaceAttributes (Base, Size, EFI_MEMORY_WB);
  }

  if (EFI_ERROR (Status)) {
    mReport.Status = Status;
    return HiddenRamAddFailed;
  }

  return HiddenRamAdded;
}

/**
  The boot loader always loads OP-TEE, but the open source BL31 has no
  dispatcher for it, never starts it and locks no memory for it. That BL31
  answers the UID call of the trusted OS range with "unknown"; with anything
  else the memory stays reserved.
**/
STATIC
OPTEE_RAM_RESULT
FreeOpteeRam (
  VOID
  )
{
  ARM_SMC_ARGS  Args;
  EFI_STATUS    Status;

  ZeroMem (&Args, sizeof (Args));
  Args.Arg0 = ARM_SMC_ID_TOS_UID;
  ArmCallSmc (&Args);
  if ((UINT32)Args.Arg0 != MAX_UINT32) {
    return OpteeRamInUse;
  }

  Status              = gBS->FreePages (OPTEE_BASE, EFI_SIZE_TO_PAGES (OPTEE_SIZE));
  mReport.OpteeStatus = Status;
  return EFI_ERROR (Status) ? OpteeRamFailed : OpteeRamFreed;
}

//
// On the screen, so that a start that hangs shows where.
//
STATIC
VOID
Say (
  IN CHAR16  *Text
  )
{
  if (gST->ConOut != NULL) {
    gST->ConOut->OutputString (gST->ConOut, Text);
  }
}

STATIC
VOID
EFIAPI
HiddenRamAfterReadyToBoot (
  IN EFI_EVENT  Event,
  IN VOID       *Context
  )
{
  EFI_STATUS  Status;

  gBS->CloseEvent (Event);

  mReport.Version     = HIDDEN_RAM_VERSION;
  mReport.Result      = HiddenRamNotAsked;
  mReport.OpteeResult = FreeOpteeRam ();

  if ((mReport.Asked & TRY_HIDDEN) != 0) {
    if (PcdGet32 (PcdNvStoreSaves) == mSaves) {
      Say (L"Memory test: the setting could not be saved, not run\r\n");
      mReport.Result = HiddenRamNotSaved;
    } else {
      Say (L"Memory test: 256 MB...");
      mReport.Result = AddHiddenRam ();
      Say ((mReport.Result == HiddenRamAdded) ? L" added\r\n" : L" not added\r\n");
    }
  }

  Status = gRT->SetVariable (
                  L"HiddenRam",
                  &gRockchipTokenSpaceGuid,
                  EFI_VARIABLE_BOOTSERVICE_ACCESS | EFI_VARIABLE_RUNTIME_ACCESS,
                  sizeof (mReport),
                  &mReport
                  );
  DEBUG ((
    DEBUG_INFO,
    "%a: result %u, 0x%lx + 0x%lx, %lu us, OP-TEE %u, report %r\n",
    __func__,
    mReport.Result,
    mReport.Base,
    mReport.Size,
    mReport.TestMicroSeconds,
    mReport.OpteeResult,
    Status
    ));
}

STATIC
VOID
EFIAPI
HiddenRamEndOfDxe (
  IN EFI_EVENT  Event,
  IN VOID       *Context
  )
{
  EFI_STATUS  Status;
  EFI_EVENT   AfterReadyToBoot;
  UINT8       Try;
  UINTN       Size;

  gBS->CloseEvent (Event);

  Size   = sizeof (Try);
  Status = gRT->GetVariable (TRY_VARIABLE, &gRockchipTokenSpaceGuid, NULL, &Size, &Try);
  if (!EFI_ERROR (Status)) {
    mSaves = PcdGet32 (PcdNvStoreSaves);
    Status = gRT->SetVariable (TRY_VARIABLE, &gRockchipTokenSpaceGuid, TRY_ATTRIBUTES, 0, NULL);
    if (!EFI_ERROR (Status) && (Size == sizeof (Try))) {
      mReport.Asked = Try;
    }
  }

  //
  // Signalled once every ReadyToBoot handler has run, RkFvbDxe's that saves
  // the variable store among them.
  //
  gBS->CreateEventEx (
         EVT_NOTIFY_SIGNAL,
         TPL_CALLBACK,
         HiddenRamAfterReadyToBoot,
         NULL,
         &gEfiEventAfterReadyToBootGuid,
         &AfterReadyToBoot
         );
}

EFI_STATUS
EFIAPI
HiddenRamInitialize (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_EVENT  EndOfDxe;

  return gBS->CreateEventEx (
                EVT_NOTIFY_SIGNAL,
                TPL_CALLBACK,
                HiddenRamEndOfDxe,
                NULL,
                &gEfiEndOfDxeEventGroupGuid,
                &EndOfDxe
                );
}
