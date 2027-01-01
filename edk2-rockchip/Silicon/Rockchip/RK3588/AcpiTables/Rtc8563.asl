/** @file
 *
 *  The clock chip, HYM8563 or PCF8563 at 0x51, as the ACPI Time and Alarm
 *  Device.  The board defines BOARD_RTC_I2C_BASE, the registers of its bus,
 *  and hides that bus from the OS.
 *
 *  Windows calls the UEFI time services only while it starts.  A time set
 *  later goes to an ACPI000E device (inbox acpitime.sys): the kernel asks
 *  _GRT for the time zone, then calls _SRT.  Without this device the chip
 *  never gets the time, and the old one is back after a restart.
 *
 *  The chip holds UTC (RealTimeIsUniversal 1, set by the image), and _GRT
 *  says so: time zone 0.  Not "unknown" (2047), as the UEFI service has it:
 *  the kernel then writes UTC here but takes what it reads for local time,
 *  whatever RealTimeIsUniversal is (HalpAcpiRealTimeToUtcTime).  With no time
 *  service running it reads the chip now and then, and the clock was six
 *  hours ahead.  _SRT takes the digits as they come.  No wake alarms.
 *
 *  The bus is the firmware's (hidden in Dsdt.asl), and NovaUsbcRuntimeDxe
 *  drives it for the USB-C driver while Windows runs.  Both sides hold the
 *  RK3588's hardware spinlock 6 (PcdI2cRuntimeHwLockAddress) for each
 *  transaction: a write of a user number takes a free lock and does nothing
 *  to a held one.  1 is the firmware, 2 is this file.
 *
 *  The transfers are I2cDxe.c's, polled.  The divider is as I2cDxe left it.
 *
 *  AcpiPlatformDxe tries the lock at boot and sets _STA to 0 if it does not
 *  work.  Keep _STA a plain Name.
 *
 *  Copyright (c) 2026, Notime2d8
 *
 *  SPDX-License-Identifier: BSD-2-Clause-Patent
 *
 **/

Device (CLK0) {
  Name (_HID, "ACPI000E")
  Name (_UID, 0)
  Name (_STA, 0xF)

  // Bit 2: _GRT and _SRT. Seconds, no wake.
  Method (_GCP, 0, NotSerialized) {
    Return (0x4)
  }

  OperationRegion (HWLK, SystemMemory, FixedPcdGet32 (PcdI2cRuntimeHwLockAddress), 0x4)
  Field (HWLK, DWordAcc, NoLock, Preserve) {
    HLCK, 32
  }

  OperationRegion (I2CR, SystemMemory, BOARD_RTC_I2C_BASE, 0x220)
  Field (I2CR, DWordAcc, NoLock, Preserve) {
    ICON, 32,             // 0x00 control
    Offset (0x08),
    MRXA, 32,             // 0x08 target address for reads
    MRXR, 32,             // 0x0C register address for reads
    MTXC, 32,             // 0x10 bytes to send
    MRXC, 32,             // 0x14 bytes to receive
    IIEN, 32,             // 0x18 interrupt enable
    IIPD, 32,             // 0x1C interrupt pending
    Offset (0x100),
    TXD0, 32,
    TXD1, 32,
    TXD2, 32,
    Offset (0x200),
    RXD0, 32,
    RXD1, 32
  }

  Mutex (MTX0, 0)

  // Take the bus: 1 when we have it
  Method (TAKE, 0, Serialized) {
    Local0 = 100
    While (Local0 > 0) {
      HLCK = 2
      If ((HLCK & 0xF) == 2) {
        Return (1)
      }
      Sleep (1)
      Local0--
    }
    Return (0)
  }

  // Wait up to 20 ms for one of the pending bits; 0 when none came
  Method (POLL, 1, Serialized) {
    Local0 = 2000
    While (Local0 > 0) {
      Local1 = IIPD
      If ((Local1 & Arg0) != 0) {
        Return (Local1)
      }
      Stall (10)
      Local0--
    }
    Return (0)
  }

  // START with the mode bits in Arg0 (I2cStartEnable); 1 when it is out.
  // 0x1149: enable, START, stop at a NAK, 100 kHz timing.
  Method (STRT, 1, Serialized) {
    IIPD = 0x7F
    IIEN = 0x10
    ICON = (0x1149 | Arg0)
    If (POLL (0x10) == 0) {
      Return (0)
    }
    IIPD = 0x10
    ICON = (0x1141 | Arg0)
    Return (1)
  }

  // Send Arg0 bytes from TXD0..; 1 when all were acknowledged
  Method (SEND, 1, Serialized) {
    If (STRT (0) == 0) {
      Return (0)
    }
    IIEN = 0x44
    MTXC = Arg0
    Local0 = POLL (0x44)
    IIPD = 0x44
    Return ((Local0 & 0x44) == 0x4)
  }

  // STOP, controller off
  Method (HALT, 0, Serialized) {
    IIPD = 0x7F
    ICON = 0x1111
    IIEN = 0x20
    POLL (0x20)
    IIEN = 0
    IIPD = 0x7F
    ICON = 0
  }

  // Registers 2-8 into RAW0 and RAW1; 1 when read
  Name (RAW0, 0)
  Name (RAW1, 0)
  Method (RDCK, 0, Serialized) {
    TXD0 = 0x02A2
    Local1 = 0
    If (SEND (2)) {
      ICON = 0
      MRXA = 0x010000A3
      MRXR = 0
      // 0x22: read after the START, no acknowledge for the last byte
      If (STRT (0x22)) {
        IIEN = 0x48
        MRXC = 7
        Local0 = POLL (0x48)
        IIPD = 0x48
        If ((Local0 & 0x48) == 0x8) {
          RAW0 = RXD0
          RAW1 = RXD1
          Local1 = 1
        }
      }
    }
    HALT ()
    Return (Local1)
  }

  Method (WRCK, 2, Serialized) {
    TXD0 = (0x02A2 | ((Arg0 & 0xFFFF) << 16))
    TXD1 = (((Arg0 >> 16) & 0xFFFF) | ((Arg1 & 0xFFFF) << 16))
    TXD2 = ((Arg1 >> 16) & 0xFF)
    Local1 = SEND (9)
    HALT ()
    Return (Local1)
  }

  // The real time, 16 bytes; Valid (byte 7) 0 when it cannot be read
  Method (_GRT, 0, Serialized) {
    Name (BUFF, Buffer (16) {})
    CreateWordField (BUFF, 0, YEAR)
    CreateByteField (BUFF, 2, MNTH)
    CreateByteField (BUFF, 3, DAYM)
    CreateByteField (BUFF, 4, HOUR)
    CreateByteField (BUFF, 5, MINU)
    CreateByteField (BUFF, 6, SECO)
    CreateByteField (BUFF, 7, VALD)
    CreateWordField (BUFF, 8, MSEC)
    CreateWordField (BUFF, 10, ZONE)
    CreateByteField (BUFF, 12, DAYL)

    YEAR = 2000
    MNTH = 1
    DAYM = 1
    HOUR = 0
    MINU = 0
    SECO = 0
    VALD = 0
    MSEC = 0
    ZONE = 0
    DAYL = 0

    Acquire (MTX0, 0xFFFF)
    If (TAKE ()) {
      Local0 = RDCK ()
      HLCK = 0
      // Bit 7 of the seconds: the chip lost its power, the time is void
      If ((Local0 != 0) && ((RAW0 & 0x80) == 0)) {
        SECO = FromBCD (RAW0 & 0x7F)
        MINU = FromBCD ((RAW0 >> 8) & 0x7F)
        HOUR = FromBCD ((RAW0 >> 16) & 0x3F)
        DAYM = FromBCD ((RAW0 >> 24) & 0x3F)
        MNTH = FromBCD ((RAW1 >> 8) & 0x1F)
        YEAR = (2000 + FromBCD ((RAW1 >> 16) & 0xFF))
        VALD = 1
      }
    }
    Release (MTX0)
    Return (BUFF)
  }

  // Set the real time: 0 when the chip has it, checked by reading it back
  Method (_SRT, 1, Serialized) {
    CreateWordField (Arg0, 0, YEAR)
    CreateByteField (Arg0, 2, MNTH)
    CreateByteField (Arg0, 3, DAYM)
    CreateByteField (Arg0, 4, HOUR)
    CreateByteField (Arg0, 5, MINU)
    CreateByteField (Arg0, 6, SECO)

    If ((YEAR < 2000) || (YEAR > 2099) || (MNTH < 1) || (MNTH > 12) || (DAYM < 1) || (DAYM > 31) ||
        (HOUR > 23) || (MINU > 59) || (SECO > 59)) {
      Return (0xFFFFFFFF)
    }

    // The weekday stays 0, as the firmware writes it; nothing reads it
    Local0 = (ToBCD (SECO) | (ToBCD (MINU) << 8) | (ToBCD (HOUR) << 16) | (ToBCD (DAYM) << 24))
    Local1 = ((ToBCD (MNTH) << 8) | (ToBCD (YEAR - 2000) << 16))
    Local2 = 0xFFFFFFFF
    Local3 = 3

    Acquire (MTX0, 0xFFFF)
    If (TAKE ()) {
      While ((Local3 > 0) && (Local2 != 0)) {
        If (WRCK (Local0, Local1)) {
          If (RDCK ()) {
            // A second may have passed: not the seconds, and at second 59
            // only that the clock runs
            If ((RAW0 & 0x80) == 0) {
              If ((SECO == 59) || (((RAW0 & 0x3F3F7F00) == (Local0 & 0xFFFFFF00)) &&
                                   ((RAW1 & 0x00FF1F00) == Local1))) {
                Local2 = 0
              }
            }
          }
        }
        Local3--
      }
      HLCK = 0
    }
    Release (MTX0)
    Return (Local2)
  }
}
