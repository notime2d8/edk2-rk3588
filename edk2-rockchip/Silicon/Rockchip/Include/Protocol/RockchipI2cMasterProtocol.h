/** @file

  Copyright (c) 2023, Mario Bălănică <mariobalanica02@gmail.com>

  SPDX-License-Identifier: BSD-2-Clause-Patent

**/

#ifndef _ROCKCHIP_I2C_MASTER_PROTOCOL_H_
#define _ROCKCHIP_I2C_MASTER_PROTOCOL_H_

#include <Uefi/UefiBaseType.h>

#define ROCKCHIP_I2C_MASTER_PROTOCOL_GUID \
  { 0x7b4af789, 0x43d2, 0x44a5, { 0xa0, 0xb3, 0x3f, 0xa5, 0xde, 0xd7, 0xa1, 0x27 } }

typedef struct {
  UINT8              Bus;
  //
  // For a bus with runtime support: a lock word in runtime memory that
  // I2cDxe holds for each request at runtime (0 free, 1 held, taken with
  // InterlockedCompareExchange32).  A runtime driver that drives the same
  // controller itself (the Indiedroid Nova's USB-C port, next to the RTC)
  // takes it too, so the two never interleave.  NULL otherwise.
  //
  volatile UINT32    *RuntimeLock;
  //
  // The hardware spinlock for the same bus (PcdI2cRuntimeHwLockAddress), or
  // 0.  ACPI code drives the controller too and can only take this one: at
  // runtime, take it after RuntimeLock.  A write of a user number takes a
  // free lock and is ignored by a held one; 0 frees it.
  //
  UINTN              RuntimeHwLock;
} ROCKCHIP_I2C_MASTER_PROTOCOL;

#define ROCKCHIP_I2C_HWLOCK_FIRMWARE  1
#define ROCKCHIP_I2C_HWLOCK_ACPI      2
#define ROCKCHIP_I2C_HWLOCK_MASK      0xF

extern EFI_GUID  gRockchipI2cMasterProtocolGuid;

#endif // _ROCKCHIP_I2C_MASTER_PROTOCOL_H_
