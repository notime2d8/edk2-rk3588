# SPDX-License-Identifier: BSD-2-Clause-Patent
# Restarts while an OS changes settings on an SD card (FvbRecord.h), on the host. `make run`.
CFLAGS = -std=gnu11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined
SRC = ../../edk2-rockchip/Silicon/Rockchip/Drivers/RkFvbDxe/FvbRecord.h

run: fvb-record-host
	./fvb-record-host

fvb-record-host: test.c $(SRC)
	$(CC) $(CFLAGS) -o $@ test.c

clean:
	rm -f fvb-record-host

.PHONY: run clean
