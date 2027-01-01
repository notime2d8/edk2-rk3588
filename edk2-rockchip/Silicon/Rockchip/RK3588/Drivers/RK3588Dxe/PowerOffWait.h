/** @file
  Stay dark after a power off on boards whose PMIC cannot stay off.

  Copyright (c) 2026, Notime2d8
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#ifndef POWER_OFF_WAIT_H_
#define POWER_OFF_WAIT_H_

VOID
PowerOffWait (
  VOID
  );

VOID
PowerOffWaitLog (
  VOID
  );

#endif
