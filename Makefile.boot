# HomeTidy boot launcher (see source/boot/main.c): make -f Makefile.boot -> clockd-boot.3dsx
.SUFFIXES:

ifeq ($(strip $(DEVKITARM)),)
$(error "Please set DEVKITARM in your environment. export DEVKITARM=<path to>devkitARM")
endif

include $(DEVKITARM)/3ds_rules

SRC := source/boot/main.c source/clockd_launch.c source/clockd_alive.c source/core/plan.c
ARCH := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
CFLAGS := -g -Wall -Wextra -Wstack-usage=8192 -Werror=stack-usage=8192 -O2 -mword-relocations -ffunction-sections \
	$(ARCH) -std=gnu11 -D__3DS__ -Isource -Isource/core -I$(CTRULIB)/include

clockd-boot.3dsx: clockd-boot.elf
	3dsxtool $< $@

clockd-boot.elf: $(SRC) $(wildcard source/*.h source/core/*.h)
	$(CC) $(CFLAGS) $(SRC) -specs=3dsx.specs -g $(ARCH) -L$(CTRULIB)/lib -lctru -lm -o $@

clean:
	rm -f clockd-boot.elf clockd-boot.3dsx

.PHONY: clean
