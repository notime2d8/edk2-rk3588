/** @file
 *
 *  For a board's HeaderGpio.asl: a header pin, and a PWM channel on one.
 *  The Indiedroid Nova's table explains them.
 *
 *  Copyright (c) 2026, Jiaxing Hu <gahing@gahingwoo.com>
 *  Copyright (c) 2026, Notime2d8
 *
 *  SPDX-License-Identifier: BSD-2-Clause-Patent
 *
 **/

#define HDR_GPIO(Controller, Pin, Pull) \
  GpioIo (Shared, Pull, 0, 0, IoRestrictionNoneAndPreserve, Controller, 0, ResourceConsumer, , ) { Pin } \
  GpioInt (Edge, ActiveBoth, Shared, Pull, 0, Controller, 0, ResourceConsumer, , ) { Pin }

#define HDR_PWM(Number, PwmName, Base) \
    Name (_HID, "RKCP3008") \
    Name (_UID, Number) \
    Name (_CRS, ResourceTemplate () { \
      Memory32Fixed (ReadWrite, Base, 0x10) \
    }) \
    Name (PNAM, PwmName) \
    Method (_STA) { \
      If (\_SB.RHPX.PWMA) { \
        Return (0xF) \
      } \
      Return (0) \
    }

#define HDR_PWM_MUX(Register, Pwm, Gpio) \
    OperationRegion (MUXR, SystemMemory, Register, 4) \
    Field (MUXR, DWordAcc, NoLock, WriteAsZeros) { MUXV, 32 } \
    Method (PMUX, 1, Serialized) { \
      If (Arg0) { \
        MUXV = Pwm \
      } Else { \
        MUXV = Gpio \
      } \
    }

// Controller 2's clock is read, not set, as it may run the fan: 24 MHz, or
// 50 or 100 MHz divided from GPLL (1188 MHz) or CPLL (1500 MHz).
#define HDR_PWM2_RATE \
    OperationRegion (CKR0, SystemMemory, 0xFD7C0300, 4) \
    Field (CKR0, DWordAcc, NoLock, Preserve) { \
      D50M, 5, \
      S50M, 1, \
      D100, 5, \
      S100, 1 \
    } \
    OperationRegion (CKR1, SystemMemory, 0xFD7C03EC, 4) \
    Field (CKR1, DWordAcc, NoLock, Preserve) { \
      Offset (0x01), , 6, SELC, 2 \
    } \
    Method (RATE, 0, Serialized) { \
      If (SELC == 0) { \
        Local0 = 1188000 \
        If (S100) { \
          Local0 = 1500000 \
        } \
        Return (Local0 / (D100 + 1)) \
      } \
      If (SELC == 1) { \
        Local0 = 1188000 \
        If (S50M) { \
          Local0 = 1500000 \
        } \
        Return (Local0 / (D50M + 1)) \
      } \
      Return (24000) \
    }
