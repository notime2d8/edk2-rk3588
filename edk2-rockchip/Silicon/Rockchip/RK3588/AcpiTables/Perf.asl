/** @file
 *
 *  Secondary System Description Table (SSDT): the device behind which the
 *  OS sets the GPU's and the NPU's speed.  BL31 does the work
 *  (RK_SIP_PERF_SET and GET, TF-A rk3588_perf.c); the device has no
 *  registers of its own.  Its driver also reads the TSADC (0xFEC00000),
 *  which the thermal zones share, so that is not claimed in _CRS.
 *
 *  AcpiPlatformDxe installs it only when BL31 has accepted the board's GPU
 *  regulator (PcdOsGpuRk806Id).
 *
 *  Copyright (c) 2026, Notime2d8
 *
 *  SPDX-License-Identifier: BSD-2-Clause-Patent
 *
 **/

DefinitionBlock ("Perf.aml", "SSDT", 2, "RKCP  ", "RKPERF  ", 1)
{
  External (\_SB.NPU0, DeviceObj)
  External (\_SB.NPU0._DSM, MethodObj)
  External (\_SB.FNGT, MethodObj, IntObj)
  External (\_SB.FNMS, MethodObj, IntObj, {IntObj})

  Scope (\_SB) {
    Device (PERF) {
      Name (_HID, "RKCP0C10")
      Name (_UID, 0)

      // The NPU's load, for this device's driver alone: 1 busy now or since
      // the last call, 0 idle, Ones not known (Npu.asl, _DSM function 16).
      Method (NLOD, 0, Serialized) {
        If (!CondRefOf (\_SB.NPU0._DSM)) {
          Return (Ones)
        }
        Return (\_SB.NPU0._DSM (ToUUID ("8599ea0d-52b6-41f1-993a-ce314872566c"), 0, 16, Package () { 0 }))
      }

      // The fan, on a board that has one the OS may set (its Fan.asl): the
      // mode, with the speed in percent in bits 15:8. Ones: no such fan.
      Method (FANG, 0, Serialized) {
        If (!CondRefOf (\_SB.FNGT)) {
          Return (Ones)
        }
        Return (\_SB.FNGT ())
      }

      // Sets the mode. Ones: refused.
      Method (FANS, 1, Serialized) {
        If (!CondRefOf (\_SB.FNMS)) {
          Return (Ones)
        }
        Return (\_SB.FNMS (Arg0))
      }
    }
  }
}
