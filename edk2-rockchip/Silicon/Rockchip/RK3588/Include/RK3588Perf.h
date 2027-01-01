/** @file
 *
 *  GPU and NPU speed for an ACPI OS: BL31's calls (TF-A rk3588_perf.c).
 *  AcpiPlatformDxe names the board's regulators once; the OS driver behind
 *  AcpiTables/Perf.asl (ACPI\RKCP0C10) uses SET and GET.
 *
 *  Copyright (c) 2026, Notime2d8
 *
 *  SPDX-License-Identifier: BSD-2-Clause-Patent
 *
 **/

#ifndef __RK3588_PERF_H__
#define __RK3588_PERF_H__

// x1 vdd_gpu_s0's RK806 regulator, x2 vdd_gpu_mem_s0's or 0xFFFFFFFF,
// x3 the voltage of both now (uV), x4 vdd_npu_s0 (uV) or 0
#define RK_SIP_PERF_ENABLE  0x82000034

// x1 what: 0 the GPU, 1 the NPU, x2 MHz
#define RK_SIP_PERF_SET     0x82000035

// vdd_npu_s0 as RK3588Dxe (Npu.c) sets it. Where it ends lower, Npu.c says so
// with the same call: x1 to x3 0xFFFFFFFF, x4 the voltage, or 0 for unknown.
#define RK3588_PERF_NPU_UV       850000
#define RK3588_PERF_NPU_SAFE_UV  800000

#endif // __RK3588_PERF_H__
