# HiddenRamDxe's checks on the host, over RAM mapped at the RK3588's
# addresses. `make run`.
R = ../..
CFLAGS = -O1 -g -w -std=gnu11 -fshort-wchar -fno-builtin-printf -DMDE_CPU_X64 '-DEFIAPI=' -include AutoGen.h \
	-I. -I$(R)/edk2/MdePkg/Include -I$(R)/edk2/MdePkg/Include/X64 -I$(R)/edk2/MdeModulePkg/Include \
	-I$(R)/edk2-rockchip/Silicon/Rockchip/Include -I$(R)/edk2-rockchip/Silicon/Rockchip/RK3588/Include

run: hidden-ram-host
	./hidden-ram-host

hidden-ram-host: test.c $(R)/edk2-rockchip/Silicon/Rockchip/RK3588/Drivers/HiddenRamDxe/HiddenRamDxe.c
	printf "\043include <Uefi.h>\nextern EFI_GUID gRockchipTokenSpaceGuid;\nUINT32 test_saves (VOID);\n\043define _PCD_GET_MODE_32_PcdNvStoreSaves test_saves ()\n" > AutoGen.h
	$(CC) $(CFLAGS) -o $@ test.c

clean:
	rm -f hidden-ram-host AutoGen.h

.PHONY: run clean
