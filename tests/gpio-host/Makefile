# GpioLib's pulls and drive strengths on the host. `make run`.
R = ../..
CFLAGS = -O1 -g -w -std=gnu11 -fshort-wchar -fno-builtin-printf -DMDE_CPU_X64 '-DEFIAPI=' \
	-I$(R)/edk2/MdePkg/Include -I$(R)/edk2/MdePkg/Include/X64 \
	-I$(R)/edk2-rockchip/Silicon/Rockchip/RK3588/Include

run: gpio-host
	./gpio-host

gpio-host: test.c $(R)/edk2-rockchip/Silicon/Rockchip/RK3588/Library/GpioLib/GpioLib.c
	$(CC) $(CFLAGS) -o $@ test.c

clean:
	rm -f gpio-host

.PHONY: run clean
