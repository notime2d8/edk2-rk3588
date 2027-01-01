/** @file
 *
 *  The RK806's power key for an ACPI OS: BL31's call (TF-A rk3588_cppc.h).
 *  AcpiPlatformDxe probes; the OS driver behind AcpiTables/PowerKey.asl
 *  (ACPI\RKCP806C) reads and writes.
 *
 *  Copyright (c) 2026, Notime2d8
 *
 *  SPDX-License-Identifier: BSD-2-Clause-Patent
 *
 **/

#ifndef __RK3588_POWER_KEY_H__
#define __RK3588_POWER_KEY_H__

// x1 one of the below, x2 the register, x3 the value to write.
// x0 comes back 0 or an error, x1 the value read.
#define RK_SIP_POWER_KEY        0x82000037
#define RK3588_POWER_KEY_PROBE  0
#define RK3588_POWER_KEY_READ   1
#define RK3588_POWER_KEY_WRITE  2

// The PMIC's interrupt line, active low.
#define RK3588_POWER_KEY_GPIO_GROUP  0
#define RK3588_POWER_KEY_GPIO_PIN    GPIO_PIN_PA7

#endif // __RK3588_POWER_KEY_H__
