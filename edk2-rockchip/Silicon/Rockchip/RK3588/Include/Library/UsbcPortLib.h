/** @file
 *
 *  A board's USB-C port behind a USBDP PHY, for UsbDpPhyDxe: where the
 *  FUSB302 is, and the board's VBUS switch and SBU (AUX) bias pins.  A board
 *  without one uses UsbcPortLibNull and UsbDpPhyDxe keeps the fixed lane
 *  mapping of PcdDp0LaneMux/PcdDp1LaneMux.
 *
 *  Copyright (c) 2026, Ga Hing Woo <gahing@gahingwoo.com>
 *
 *  SPDX-License-Identifier: BSD-2-Clause-Patent
 *
 **/

#ifndef USBC_PORT_LIB_H_
#define USBC_PORT_LIB_H_

#include <Uefi/UefiBaseType.h>
#include <Library/Fusb302Lib.h>

typedef struct {
  FUSB302_BUS    Fusb302;

  //
  // Pins: the FUSB302's I2C bus muxed, the SBU bias GPIOs outputs (both
  // low).  Called once, before anything else.
  //
  VOID           (EFIAPI *Init)(VOID);

  //
  // The port's VBUS switch (a 5 V source).
  //
  VOID           (EFIAPI *VbusSet)(IN BOOLEAN On);
  BOOLEAN        (EFIAPI *VbusGet)(VOID);

  //
  // DP AUX on SBU1/SBU2: the bias pins of mainline's sbu1-dc-gpios and
  // sbu2-dc-gpios (phy-rockchip-usbdp.c), by plug orientation.  NULL if the
  // board has none.
  //
  VOID           (EFIAPI *SbuSet)(IN BOOLEAN Sbu1, IN BOOLEAN Sbu2);

  //
  // TRUE when no OS driver will run the port (the FUSB302's bus stays with
  // the firmware): an empty port goes to the OS with VBUS on, so that a
  // device plugged in later gets power.
  //
  BOOLEAN        VbusForOs;

  //
  // TRUE when a monitor is on another connector (HDMI's hot-plug pin).
  // Without one the boot waits a few seconds for a USB-C monitor that is
  // still starting, so that the first picture is on it.  NULL: never waits.
  //
  BOOLEAN        (EFIAPI *OtherDisplay)(VOID);
} USBC_PORT;

/**
  The USB-C port on a USBDP PHY.

  @param[in]  UsbDpPhyId  0 or 1.

  @return The port, or NULL when the PHY has no USB-C port this firmware
          manages.
**/
CONST USBC_PORT *
EFIAPI
UsbcPortGet (
  IN UINT32  UsbDpPhyId
  );

#endif // USBC_PORT_LIB_H_
