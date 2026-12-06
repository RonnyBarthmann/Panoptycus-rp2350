# Panoptycus ASCII/bare-metal  --  Ziele: linux (Standard), rp2350, clean, size
#   make            -> build/linux/panoptycus   (statisch, stdin/stdout)
#   make rp2350     -> build/rp2350/panoptycus.uf2 (Pico 2 / 2 W, USB-CDC)
# Variablen:  CFLAGS_EXTRA="-DNHERO=4 -DMAX_COLS=200 -DMAX_ROWS=60 -DCFG_START_GOLD=500"
#             PICO_SDK_PATH=/pfad/zum/pico-sdk   (sonst wird der SDK einmalig nach build/pico-sdk geklont)
#             PICO_BOARD=pico2_w (Standard) oder pico2
SRC     := panoptycus.c
BUILD   := build
CC      ?= cc
CFLAGS  := -std=c99 -Os -Wall -Wextra -ffunction-sections -fdata-sections $(CFLAGS_EXTRA)
PICO_BOARD ?= pico2_w
PICO_SDK_TAG ?= 2.1.1

.DEFAULT_GOAL := linux
.PHONY: linux rp2350 clean size run test

linux: $(BUILD)/linux/panoptycus
$(BUILD)/linux/panoptycus: $(SRC) Makefile
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -static -Wl,--gc-sections -s -o $@ $(SRC)
	@ls -l $@ | awk '{print "ROM: " $$5 " Byte"}'

run: linux
	$(BUILD)/linux/panoptycus

test:
	$(CC) -std=c99 -g -fsanitize=address,undefined -Wall -o build/savetest tests/savetest.c
	./build/savetest

size: linux
	@size $(BUILD)/linux/panoptycus

ifdef PICO_SDK_PATH
SDK := $(PICO_SDK_PATH)
else
SDK := $(abspath $(BUILD)/pico-sdk)
endif

$(BUILD)/pico-sdk/pico_sdk_init.cmake:
	@mkdir -p $(BUILD)
	git clone --depth 1 --branch $(PICO_SDK_TAG) https://github.com/raspberrypi/pico-sdk.git $(BUILD)/pico-sdk
	git -C $(BUILD)/pico-sdk submodule update --init --depth 1 lib/tinyusb lib/cyw43-driver lib/lwip lib/btstack

ifdef PICO_SDK_PATH
SDK_DEP :=
else
SDK_DEP := $(BUILD)/pico-sdk/pico_sdk_init.cmake
endif

rp2350: $(SDK_DEP)
	@mkdir -p $(BUILD)/rp2350
	cmake -S rp2350 -B $(BUILD)/rp2350 -DPICO_SDK_PATH=$(SDK) -DPICO_PLATFORM=rp2350 -DPICO_BOARD=$(PICO_BOARD) \
	      -DGAME_SRC=$(abspath $(SRC)) -DGAME_FLAGS="$(CFLAGS_EXTRA)"
	cmake --build $(BUILD)/rp2350 -j
	@ls -l $(BUILD)/rp2350/panoptycus.uf2 | awk '{print "UF2: " $$5 " Byte"}'
	@echo "Pico 2 (W) mit gedrueckter BOOTSEL-Taste anstecken und die .uf2 aufs Laufwerk kopieren."
	@echo "Danach: Terminal oeffnen (z.B. 'screen /dev/ttyACM0' oder 'picocom /dev/ttyACM0'), mind. 132x43."

clean:
	rm -rf $(BUILD)
