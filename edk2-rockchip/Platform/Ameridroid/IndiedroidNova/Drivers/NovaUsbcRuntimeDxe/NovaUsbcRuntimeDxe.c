/** @file
 *
 *  The Indiedroid Nova's FUSB302 for the Windows USB-C driver.
 *
 *  The chip is on I2C6 next to the HYM8563 clock, which the firmware reads
 *  for the OS at runtime, so I2C6 is hidden from Windows.  This driver does
 *  the FUSB302's register transfers for it, asked for through names of
 *  synthetic variables (NovaUsbcI2c.h), one transfer a call: at 350 kHz a
 *  register takes about 0.1 ms and the longest FIFO burst under 1 ms.  All
 *  policy (CC, PD, VBUS, lanes) is the Windows driver's; until it asks,
 *  the port stays as UsbcDp.c left it at ExitBootServices.
 *
 *  Each transfer holds I2cDxe's runtime lock for the bus, so it never
 *  interleaves with a clock access, whichever CPU either runs on, and puts
 *  the controller's divider and read address back as found (Fusb302Lib).
 *  Without that lock nothing is offered at all.  The hardware lock keeps
 *  out AcpiTables/Clock.asl, which sets the clock for Windows.
 *
 *  Refused during boot services, when UsbcDp.c has the chip.
 *
 *  Copyright (c) 2026, Notime2d8
 *
 *  SPDX-License-Identifier: BSD-2-Clause-Patent
 *
 **/

#include <PiDxe.h>
#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/DebugLib.h>
#include <Library/Fusb302Lib.h>
#include <Library/IoLib.h>
#include <Library/PcdLib.h>
#include <Library/SynchronizationLib.h>
#include <Library/TimerLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/UefiLib.h>
#include <Library/UefiRuntimeLib.h>
#include <Library/UefiRuntimeServicesTableLib.h>
#include <Protocol/RockchipI2cMasterProtocol.h>
#include <Soc.h>

#include "../../Include/NovaUsbcI2c.h"

#ifndef NOVA_USBC_I2C_BUS  // a board with the chip on another bus: its .dsc
#define NOVA_USBC_I2C_BUS  6
#endif
#define LOCK_WAIT_US       3000    // a clock request is a few bytes

STATIC EFI_GUID          mGuid = NOVA_USBC_GUID;
STATIC FUSB302_BUS       mBus;
STATIC volatile UINT32   *mLock;
STATIC UINTN             mHwLock;
STATIC NOVA_USBC_INFO    mInfo;
STATIC EFI_GET_VARIABLE  mGetVariable;
STATIC EFI_SET_VARIABLE  mSetVariable;
STATIC VOID              *mI2cRegistration;

STATIC
BOOLEAN
TakeBus (
  VOID
  )
{
  UINTN  Waited;

  for (Waited = 0; InterlockedCompareExchange32 ((UINT32 *)mLock, 0, 1) != 0; Waited++) {
    if (Waited == 0) {
      mInfo.Waits++;
    }

    if (Waited >= LOCK_WAIT_US) {
      return FALSE;
    }

    MicroSecondDelay (1);
  }

  for (Waited = 0; mHwLock != 0; Waited++) {
    MmioWrite32 (mHwLock, ROCKCHIP_I2C_HWLOCK_FIRMWARE);
    if ((MmioRead32 (mHwLock) & ROCKCHIP_I2C_HWLOCK_MASK) == ROCKCHIP_I2C_HWLOCK_FIRMWARE) {
      break;
    }

    if (Waited == 0) {
      mInfo.Waits++;
    }

    if (Waited >= LOCK_WAIT_US) {
      InterlockedCompareExchange32 ((UINT32 *)mLock, 1, 0);
      return FALSE;
    }

    MicroSecondDelay (1);
  }

  return TRUE;
}

STATIC
EFI_STATUS
Serve (
  IN     NOVA_USBC_REQUEST  *Req,
  OUT    UINT32             *Attributes OPTIONAL,
  IN OUT UINTN              *Size,
  OUT    VOID               *Data OPTIONAL
  )
{
  UINTN    Need;
  BOOLEAN  Ok;
  BOOLEAN  Busy;
  UINT8    *Answer;
  UINT8    Buffer[NOVA_USBC_MAX_READ];

  if (!EfiAtRuntime () || (mLock == NULL)) {
    return EFI_NOT_FOUND;
  }

  ZeroMem (Buffer, sizeof (Buffer));
  Need = (Req->Op == 'I') ? sizeof (mInfo) : 1 + ((Req->Op == 'R') ? (UINTN)Req->Len : 0);
  if (Attributes != NULL) {
    *Attributes = EFI_VARIABLE_BOOTSERVICE_ACCESS | EFI_VARIABLE_RUNTIME_ACCESS;
  }

  if (*Size < Need) {
    *Size = Need;
    return EFI_BUFFER_TOO_SMALL;    // nothing was sent
  }

  if (Data == NULL) {
    return EFI_INVALID_PARAMETER;
  }

  *Size = Need;
  if (Req->Op == 'I') {
    CopyMem (Data, &mInfo, sizeof (mInfo));
    return EFI_SUCCESS;
  }

  Answer = Data;
  if (!TakeBus ()) {
    mInfo.Busy++;
    ZeroMem (Data, Need);
    Answer[0] = NOVA_USBC_BUSY;
    return EFI_SUCCESS;
  }

  mInfo.Transfers++;
  Ok = Fusb302RegTransfer (
         &mBus,
         Req->Op == 'W',
         Req->Reg,
         (Req->Op == 'W') ? Req->Data : Buffer,
         Req->Len,
         &Busy
         );
  if (mHwLock != 0) {
    MmioWrite32 (mHwLock, 0);
  }

  InterlockedCompareExchange32 ((UINT32 *)mLock, 1, 0);

  if (Busy) {
    mInfo.Busy++;
    Answer[0] = NOVA_USBC_BUSY;
  } else if (!Ok) {
    mInfo.Naks++;
    Answer[0] = NOVA_USBC_NAK;
  } else {
    Answer[0] = NOVA_USBC_OK;
  }

  CopyMem (&Answer[1], Buffer, Need - 1);

  return EFI_SUCCESS;
}

STATIC
EFI_STATUS
EFIAPI
NovaUsbcGetVariable (
  IN     CHAR16    *Name,
  IN     EFI_GUID  *Guid,
  OUT    UINT32    *Attributes OPTIONAL,
  IN OUT UINTN     *Size,
  OUT    VOID      *Data OPTIONAL
  )
{
  NOVA_USBC_REQUEST  Req;

  if ((Name != NULL) && (Guid != NULL) && (Size != NULL) && CompareGuid (Guid, &mGuid)) {
    if (!NovaUsbcParse (Name, &Req)) {
      return EFI_NOT_FOUND;
    }

    return Serve (&Req, Attributes, Size, Data);
  }

  return mGetVariable (Name, Guid, Attributes, Size, Data);
}

STATIC
EFI_STATUS
EFIAPI
NovaUsbcSetVariable (
  IN CHAR16    *Name,
  IN EFI_GUID  *Guid,
  IN UINT32    Attributes,
  IN UINTN     Size,
  IN VOID      *Data
  )
{
  if ((Guid != NULL) && CompareGuid (Guid, &mGuid)) {
    return EFI_WRITE_PROTECTED;
  }

  return mSetVariable (Name, Guid, Attributes, Size, Data);
}

//
// I2cDxe's master for the bus: it has mapped the registers for runtime by
// now, and gives the lock.
//
STATIC
VOID
EFIAPI
OnI2cMaster (
  IN EFI_EVENT  Event,
  IN VOID       *Context
  )
{
  EFI_STATUS                    Status;
  EFI_HANDLE                    Handle;
  UINTN                         Size;
  ROCKCHIP_I2C_MASTER_PROTOCOL  *Bus;

  for ( ; ; ) {
    Size   = sizeof (Handle);
    Status = gBS->LocateHandle (ByRegisterNotify, NULL, mI2cRegistration, &Size, &Handle);
    if (EFI_ERROR (Status)) {
      return;
    }

    Status = gBS->HandleProtocol (Handle, &gRockchipI2cMasterProtocolGuid, (VOID **)&Bus);
    if (!EFI_ERROR (Status) && (Bus->Bus == NOVA_USBC_I2C_BUS) && (Bus->RuntimeLock != NULL)) {
      mLock       = Bus->RuntimeLock;
      mHwLock     = Bus->RuntimeHwLock;
      mInfo.Flags = NOVA_USBC_INFO_LOCK;
      DEBUG ((DEBUG_INFO, "NovaUsbc: FUSB302 on I2C%u offered to the OS\n", NOVA_USBC_I2C_BUS));
      gBS->CloseEvent (Event);
      return;
    }
  }
}

STATIC
VOID
EFIAPI
OnVirtualAddressChange (
  IN EFI_EVENT  Event,
  IN VOID       *Context
  )
{
  EfiConvertPointer (EFI_OPTIONAL_PTR, (VOID **)&mLock);
  EfiConvertPointer (EFI_OPTIONAL_PTR, (VOID **)&mHwLock);
  EfiConvertPointer (0, (VOID **)&mBus.I2cBase);
  EfiConvertPointer (0, (VOID **)&mGetVariable);
  EfiConvertPointer (0, (VOID **)&mSetVariable);
}

EFI_STATUS
EFIAPI
NovaUsbcRuntimeInitialize (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_STATUS  Status;
  EFI_EVENT   VirtualEvent;

  mBus.I2cBase  = I2C_BASE (NOVA_USBC_I2C_BUS);
  mBus.ClkHz    = FixedPcdGet32 (PcdI2cClockFrequency);
  mInfo.Version = NOVA_USBC_VERSION;

  Status = gBS->CreateEventEx (
                  EVT_NOTIFY_SIGNAL,
                  TPL_NOTIFY,
                  OnVirtualAddressChange,
                  NULL,
                  &gEfiEventVirtualAddressChangeGuid,
                  &VirtualEvent
                  );
  if (EFI_ERROR (Status)) {
    return Status;
  }

  if (EfiCreateProtocolNotifyEvent (
        &gRockchipI2cMasterProtocolGuid,
        TPL_CALLBACK,
        OnI2cMaster,
        NULL,
        &mI2cRegistration
        ) == NULL)
  {
    gBS->CloseEvent (VirtualEvent);
    return EFI_OUT_OF_RESOURCES;
  }

  mGetVariable     = gRT->GetVariable;
  mSetVariable     = gRT->SetVariable;
  gRT->GetVariable = NovaUsbcGetVariable;
  gRT->SetVariable = NovaUsbcSetVariable;
  gRT->Hdr.CRC32   = 0;
  gBS->CalculateCrc32 (gRT, gRT->Hdr.HeaderSize, &gRT->Hdr.CRC32);
  return EFI_SUCCESS;
}
