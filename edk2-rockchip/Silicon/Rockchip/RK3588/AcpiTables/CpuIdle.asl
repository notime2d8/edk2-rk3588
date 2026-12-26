/** @file
 *
 *  Secondary System Description Table (SSDT), OEM table ID "RKLPI": CPU idle
 *  states (_LPI) for the eight RK3588 cores.
 *
 *  Installed by AcpiPlatformDxe when "Modern Standby (sleep)" or "CPU Idle
 *  States" is on in setup and Cppc.asl, which brings its own WFI-only _LPI
 *  and _OSC, is not installed.  AcpiPlatformDxe patches LPIE:
 *
 *    1      states 0 and 1, with Csrt.aslc ("CPU Idle States" = Core
 *           power-down)
 *    other  state 0 only
 *
 *  States
 *  ------
 *    0  WFI         FFH address 0xFFFFFFFF, plain WFI.
 *    1  CorePwrDn   FFH address 0x00010000, the PSCI CPU_SUSPEND power_state:
 *                   power level 0, power down, state ID 0.  Mainline's
 *                   CPU_SLEEP (rk3588-base.dtsi): entry 100 us, exit 120 us,
 *                   min residency 1000 us, local-timer-stop.
 *
 *  BL31 (plat/rockchip/common/plat_pm.c, rk3588/drivers/pmu/pmu.c) powers
 *  the core down on WFI and back up on an interrupt.  It has no cluster
 *  level suspend for RK3588, so no cluster state is offered.  The GIC-600
 *  stays powered: only core context is lost.
 *
 *  The core's generic timer stops in state 1.  Windows then needs a timer
 *  registered as always-on or it stops with bugcheck 0x5C (0x113, 0x21,
 *  timer, 0): Csrt.aslc describes BUSTIMER0 and the HAL extension package
 *  installed on \_SB.ATMR (ACPI\RKCP0A40, the RK3576 boards' package, which
 *  takes address, interrupt and rate from the CSRT) registers it.  Install
 *  the package before selecting state 1.
 *
 *  Copyright (c) 2026, Jiaxing Hu <gahing@gahingwoo.com>
 *
 *  SPDX-License-Identifier: BSD-2-Clause-Patent
 *
 **/

DefinitionBlock ("CpuIdle.aml", "SSDT", 2, "RKCP  ", "RKLPI   ", 1)
{
  External (\_SB.PKG0, DeviceObj)
  External (\_SB.PKG0.CLU0.CPU0, DeviceObj)
  External (\_SB.PKG0.CLU0.CPU1, DeviceObj)
  External (\_SB.PKG0.CLU0.CPU2, DeviceObj)
  External (\_SB.PKG0.CLU0.CPU3, DeviceObj)
  External (\_SB.PKG0.CLU1.CPU4, DeviceObj)
  External (\_SB.PKG0.CLU1.CPU5, DeviceObj)
  External (\_SB.PKG0.CLU2.CPU6, DeviceObj)
  External (\_SB.PKG0.CLU2.CPU7, DeviceObj)

  Scope (\_SB)
  {
    //
    // Platform-wide _OSC (ACPI 6.5, 6.2.11.2).  Arg3 is the capabilities
    // buffer: DWORD 0 status, DWORD 1 the OS's support bits.  Grant bit 7
    // (_LPI, platform coordinated) and clear the rest.
    //
    Method (_OSC, 4, NotSerialized)
    {
      CreateDWordField (Arg3, 0x00, STS0)
      If (Arg0 == ToUUID ("0811b06e-4a27-44f9-8d60-3cbbc22e7b48"))
      {
        If (Arg1 != One)
        {
          STS0 |= 0x0A          // unrecognized revision
          Return (Arg3)
        }

        If (SizeOf (Arg3) < 8)
        {
          STS0 |= 0x02          // _OSC failure
          Return (Arg3)
        }

        CreateDWordField (Arg3, 0x04, CAP0)
        If ((CAP0 & ~0x80) != Zero)
        {
          STS0 |= 0x10          // capabilities masked
        }

        CAP0 &= 0x80
        Return (Arg3)
      }

      STS0 |= 0x06              // unrecognized UUID
      Return (Arg3)
    }

    //
    // Install target for the HalExtRk3576Timer package (ACPI\RKCP0A40), the
    // HAL extension that registers the CSRT always-on timer (Csrt.aslc).  It
    // has no resources; the package only writes the OSExtensionDatabase
    // entry winload reads.  Present with either LPIE so the package can be
    // installed before core power-down is selected.
    //
    Device (ATMR)
    {
      Name (_HID, "RKCP0A40")
      Name (_UID, Zero)
      Method (_STA, 0, NotSerialized) { Return (0x0F) }
    }

    Scope (PKG0)
    {
      Name (LPIE, 0x02)         // patched by AcpiPlatformDxe

      Name (PLPI, Package () {
        0,                      // Version
        0,                      // Level Index
        2,                      // Count
        Package () {            // State 0: WFI
          1,                    // Min Residency (us)
          1,                    // Worst Case Wakeup Latency (us)
          1,                    // Flags: enabled
          0,                    // Arch Context Lost Flags: none
          0,                    // Residency Counter Frequency
          0,                    // Enabled Parent State: none
          ResourceTemplate () { // Entry Method: FFH, WFI
            Register (FFixedHW, 0x20, 0x00, 0xFFFFFFFF, 0x03)
          },
          ResourceTemplate () { // Residency Counter: none
            Register (SystemMemory, 0, 0, 0, 0)
          },
          ResourceTemplate () { // Usage Counter: none
            Register (SystemMemory, 0, 0, 0, 0)
          },
          "WFI"
        },
        Package () {            // State 1: core power down
          1000,                 // Min Residency (us)
          220,                  // Worst Case Wakeup Latency (us): entry 100 + exit 120
          1,                    // Flags: enabled
          1,                    // Arch Context Lost Flags: core context only
          0,                    // Residency Counter Frequency
          0,                    // Enabled Parent State: none
          ResourceTemplate () { // Entry Method: FFH, PSCI CPU_SUSPEND power_state
            Register (FFixedHW, 0x20, 0x00, 0x00010000, 0x03)
          },
          ResourceTemplate () { // Residency Counter: none
            Register (SystemMemory, 0, 0, 0, 0)
          },
          ResourceTemplate () { // Usage Counter: none
            Register (SystemMemory, 0, 0, 0, 0)
          },
          "CorePwrDn"
        }
      })

      Name (PLPW, Package () {
        0,                      // Version
        0,                      // Level Index
        1,                      // Count
        Package () {            // State 0: WFI
          1,                    // Min Residency (us)
          1,                    // Worst Case Wakeup Latency (us)
          1,                    // Flags: enabled
          0,                    // Arch Context Lost Flags: none
          0,                    // Residency Counter Frequency
          0,                    // Enabled Parent State: none
          ResourceTemplate () { // Entry Method: FFH, WFI
            Register (FFixedHW, 0x20, 0x00, 0xFFFFFFFF, 0x03)
          },
          ResourceTemplate () { // Residency Counter: none
            Register (SystemMemory, 0, 0, 0, 0)
          },
          ResourceTemplate () { // Usage Counter: none
            Register (SystemMemory, 0, 0, 0, 0)
          },
          "WFI"
        }
      })

      Method (LPIS, 0, NotSerialized)
      {
        If (LPIE == One)
        {
          Return (PLPI)
        }

        Return (PLPW)
      }
    }
  }

  Scope (\_SB.PKG0.CLU0.CPU0) { Method (_LPI, 0, NotSerialized) { Return (\_SB.PKG0.LPIS ()) } }
  Scope (\_SB.PKG0.CLU0.CPU1) { Method (_LPI, 0, NotSerialized) { Return (\_SB.PKG0.LPIS ()) } }
  Scope (\_SB.PKG0.CLU0.CPU2) { Method (_LPI, 0, NotSerialized) { Return (\_SB.PKG0.LPIS ()) } }
  Scope (\_SB.PKG0.CLU0.CPU3) { Method (_LPI, 0, NotSerialized) { Return (\_SB.PKG0.LPIS ()) } }
  Scope (\_SB.PKG0.CLU1.CPU4) { Method (_LPI, 0, NotSerialized) { Return (\_SB.PKG0.LPIS ()) } }
  Scope (\_SB.PKG0.CLU1.CPU5) { Method (_LPI, 0, NotSerialized) { Return (\_SB.PKG0.LPIS ()) } }
  Scope (\_SB.PKG0.CLU2.CPU6) { Method (_LPI, 0, NotSerialized) { Return (\_SB.PKG0.LPIS ()) } }
  Scope (\_SB.PKG0.CLU2.CPU7) { Method (_LPI, 0, NotSerialized) { Return (\_SB.PKG0.LPIS ()) } }
}
