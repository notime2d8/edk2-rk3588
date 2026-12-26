/** @file
 *
 *  The expansion header's GPIO pins for applications of an ACPI OS.
 *
 *  Copyright (c) 2026, Notime2d8
 *
 *  SPDX-License-Identifier: BSD-2-Clause-Patent
 *
 **/

#ifndef HEADER_GPIO_H_
#define HEADER_GPIO_H_

VOID
EFIAPI
SetupHeaderGpioVariables (
  VOID
  );

VOID
EFIAPI
ApplyHeaderGpioVariables (
  VOID
  );

#endif
