/** @file
 *
 *  Secondary System Description Table (SSDT): the ODROID-M2's fan as three
 *  ACPI 1.0 cooling devices (PNP0C0B) with active trip points on the package
 *  zone.  The model, the hysteresis and the PWM registers are those of the
 *  Indiedroid Nova's Fan.asl, which explains them.
 *
 *  Differences:
 *    - The fan mode can change while Windows runs: \_SB.FNGT and \_SB.FNMS,
 *      which Perf.asl offers to rkclock.  So this table is installed in every
 *      mode; AcpiPlatformDxe puts the one from setup into FMOD.
 *    - The fan is PWM0: controller 0 (0xFD8B0000), channel 0, GPIO1_A2.
 *    - Hardkernel's speeds and steps (rk3588s-odroid-m2.dtsi, pwm-fan):
 *
 *          on at   off below   fan    duty
 *    _AC2  T       T - 10 C    FAN0    75%
 *    _AC1  T + 5   T           FAN1    88%
 *    _AC0  T + 10  T + 5 C     FAN2   100%
 *
 *      T is 60 C in Balanced (Hardkernel's), 50 in Performance, 70 in Quiet.
 *    - Always on is 100% and Off 0%, whatever the temperature.
 *
 *  Not run on a board yet.
 *
 *  Copyright (c) 2026, gahingwoo <gahing@gahingwoo.com>
 *  Copyright (c) 2026, Notime2d8
 *
 *  SPDX-License-Identifier: BSD-2-Clause-Patent
 *
 **/

DefinitionBlock ("Fan.aml", "SSDT", 2, "RKCP  ", "RKFAN   ", 1)
{
  External (\_SB.TZ00, ThermalZoneObj)

  Scope (\_SB) {
    OperationRegion (FPWM, SystemMemory, 0xFD8B0000, 0x10)
    Field (FPWM, DWordAcc, NoLock, Preserve) {
      Offset (0x04),
      FPER, 32,     // PERIOD_HPR, in PWM clock cycles
      FDTY, 32,     // DUTY_LPR, in PWM clock cycles
      FCTL, 32,     // CTRL: [6] LOCK, [2:1] mode, [0] PWM_EN
    }

    Mutex (FNMX, 0)
    Name (FNST, 7)  // bit n: FPRn on

    // ACPI_FAN_MODE_*: 0 always on, 1 balanced, 2 performance, 3 quiet, 4 off.
    // Patched by AcpiPlatformDxe; 0x0F keeps the ByteConst encoding and
    // counts as balanced.
    Name (FMOD, 0x0F)

    // The mode's on-point, tenths of a kelvin
    Method (FTON, 0, NotSerialized) {
      If (FMOD == 2) {
        Return (3232)
      }
      If (FMOD == 3) {
        Return (3432)
      }
      Return (3332)
    }

    // Duty in percent for each level, FAN0..FAN2, and with all off
    Name (FDL0, 75)
    Name (FDL1, 88)
    Name (FDL2, 100)
    Name (FDLO, 0)

    // The duty that the mode and the levels ask for
    Method (FNPC, 0, NotSerialized) {
      If (FMOD == 0) {
        Return (100)
      }
      If (FMOD == 4) {
        Return (0)
      }
      If (FNST & 4) {
        Return (FDL2)
      }
      If (FNST & 2) {
        Return (FDL1)
      }
      If (FNST & 1) {
        Return (FDL0)
      }
      Return (FDLO)
    }

    // Called with FNMX held
    Method (FNUP, 0, Serialized) {
      Local2 = FCTL
      If ((Local2 & 7) != 3) {
        Return ()
      }

      Local1 = FPER
      If (Local1 == 0) {
        Return ()
      }

      Local0 = FNPC ()

      FCTL = Local2 | 0x40
      FDTY = (Local1 * Local0) / 100
      FCTL = Local2 & 0xFFFFFFBF
    }

    Method (FNSE, 2, Serialized) {
      // Arg0: bit, Arg1: 1 on / 0 off
      Acquire (FNMX, 0xFFFF)
      Local0 = FNST
      If (Arg1) {
        FNST |= Arg0
      } Else {
        FNST &= (0x7 ^ Arg0)
      }
      Local1 = (FNST != Local0)
      FNUP ()
      Release (FNMX)

      // The level's trip point moved (hysteresis): have OSPM re-read them
      If (Local1) {
        Notify (\_SB.TZ00, 0x81)
      }
    }

    // The mode, and the duty in percent in bits 15:8
    Method (FNGT, 0, Serialized) {
      Local0 = FMOD
      If (Local0 > 4) {
        Local0 = 1
      }
      Return (Local0 | (FNPC () << 8))
    }

    // A new mode; Ones if there is no such mode
    Method (FNMS, 1, Serialized) {
      If (Arg0 > 4) {
        Return (Ones)
      }
      Acquire (FNMX, 0xFFFF)
      FMOD = Arg0
      FNUP ()
      Release (FNMX)
      Notify (\_SB.TZ00, 0x81)
      Return (0)
    }

    // Arg0: level bit, Arg1: on-point, Arg2: off-point
    Method (FTRP, 3, NotSerialized) {
      If (FNST & Arg0) {
        Return (Arg2)
      }
      Return (Arg1)
    }

    PowerResource (FPR0, 0, 0) {
      Method (_STA) { Return ((FNST >> 0) & 1) }
      Method (_ON)  { FNSE (1, 1) }
      Method (_OFF) { FNSE (1, 0) }
    }

    PowerResource (FPR1, 0, 0) {
      Method (_STA) { Return ((FNST >> 1) & 1) }
      Method (_ON)  { FNSE (2, 1) }
      Method (_OFF) { FNSE (2, 0) }
    }

    PowerResource (FPR2, 0, 0) {
      Method (_STA) { Return ((FNST >> 2) & 1) }
      Method (_ON)  { FNSE (4, 1) }
      Method (_OFF) { FNSE (4, 0) }
    }

    Device (FAN0) {
      Name (_HID, EISAID ("PNP0C0B"))
      Name (_UID, 0)
      Name (_PR0, Package () { FPR0 })
    }

    Device (FAN1) {
      Name (_HID, EISAID ("PNP0C0B"))
      Name (_UID, 1)
      Name (_PR0, Package () { FPR1 })
    }

    Device (FAN2) {
      Name (_HID, EISAID ("PNP0C0B"))
      Name (_UID, 2)
      Name (_PR0, Package () { FPR2 })
    }
  }

  // Active trip points, tenths of a kelvin (2732 = 0.0 C), greatest first.
  Scope (\_SB.TZ00) {
    Method (_AC0, 0, NotSerialized) {
      Return (\_SB.FTRP (4, \_SB.FTON () + 100, \_SB.FTON () + 50))
    }
    Name (_AL0, Package () { \_SB.FAN2 })
    Method (_AC1, 0, NotSerialized) {
      Return (\_SB.FTRP (2, \_SB.FTON () + 50, \_SB.FTON ()))
    }
    Name (_AL1, Package () { \_SB.FAN1 })
    Method (_AC2, 0, NotSerialized) {
      Return (\_SB.FTRP (1, \_SB.FTON (), \_SB.FTON () - 100))
    }
    Name (_AL2, Package () { \_SB.FAN0 })
  }
}
