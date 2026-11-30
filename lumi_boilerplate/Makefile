PREFIX  ?= arm-none-eabi-
CC      := $(PREFIX)gcc
OBJCOPY := $(PREFIX)objcopy
SIZE    := $(PREFIX)size

CFLAGS  := -mcpu=cortex-m7 -mthumb -mfpu=fpv5-sp-d16 -mfloat-abi=hard
CFLAGS  += -Os -ffreestanding -ffunction-sections -fdata-sections -g3 -Wall -Wextra -Werror
CFLAGS  += -std=c11 -Iinclude -I. -Ithird_party/lvgl
CFLAGS  += -Ithird_party/tinyusb -Ithird_party/cmsis -DSTM32F730xx -DHSE_VALUE=25000000U
CFLAGS  += -DLV_CONF_INCLUDE_SIMPLE=1
LDFLAGS := -nostdlib -Wl,--gc-sections -Wl,-Map=build/firmware.map -T linker.ld

SOURCES := startup.s src/main.c src/board.c src/ili9341.c src/lv_port.c src/peripherals.c src/usb_cdc.c
OBJECTS := $(addprefix build/,$(notdir $(SOURCES:.s=.o)))
OBJECTS := $(OBJECTS:.c=.o)
LVGL_SOURCES := $(shell find third_party/lvgl/src -type f -name '*.c' | sort)
LVGL_OBJECTS := $(patsubst third_party/lvgl/src/%.c,build/lvgl/%.o,$(LVGL_SOURCES))
TINYUSB_SOURCES := third_party/tinyusb/tusb.c \
	third_party/tinyusb/common/tusb_fifo.c \
	third_party/tinyusb/device/usbd.c \
	third_party/tinyusb/device/usbd_control.c \
	third_party/tinyusb/class/cdc/cdc_device.c \
	third_party/tinyusb/portable/synopsys/dwc2/dcd_dwc2.c \
	third_party/tinyusb/portable/synopsys/dwc2/dwc2_common.c
TINYUSB_OBJECTS := $(patsubst third_party/tinyusb/%.c,build/tinyusb/%.o,$(TINYUSB_SOURCES))

.PHONY: all clean flash

all: build/firmware.bin build/firmware.hex

build/firmware.elf: $(OBJECTS) $(LVGL_OBJECTS) $(TINYUSB_OBJECTS)
	$(CC) $(CFLAGS) $(LDFLAGS) $^ -lc -lm -lgcc -o $@
	$(SIZE) $@

build/firmware.bin: build/firmware.elf
	$(OBJCOPY) -O binary $< $@

build/firmware.hex: build/firmware.elf
	$(OBJCOPY) -O ihex $< $@

build/%.o: src/%.c
	@mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@

build/%.o: %.s
	@mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@

build/lvgl/%.o: third_party/lvgl/src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -Wno-unused-parameter -Wno-unused-function -c $< -o $@

build/tinyusb/%.o: third_party/tinyusb/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -rf build

flash: build/firmware.bin
	tools/qspi_flash.sh build/firmware.bin
