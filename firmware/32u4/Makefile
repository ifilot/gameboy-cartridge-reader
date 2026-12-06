# SPDX-License-Identifier: GPL-3.0-or-later
MCU := atmega32u4
USB_ONLY ?= 0
BUILD := build/$(if $(filter 1,$(USB_ONLY)),usb-only,release)
TARGET := $(BUILD)/gbcr
AVR_PREFIX ?= avr-
HOST_CC ?= cc
HOST_CFLAGS ?= -std=c11 -O1 -g -Wall -Wextra -Werror

LUFA := src/LUFA/LUFA
USB_CORE := $(LUFA)/Drivers/USB/Core
USB_SOURCES := $(USB_CORE)/ConfigDescriptors.c $(USB_CORE)/DeviceStandardReq.c \
               $(USB_CORE)/Events.c $(USB_CORE)/USBTask.c \
               $(USB_CORE)/AVR8/Device_AVR8.c $(USB_CORE)/AVR8/Endpoint_AVR8.c \
               $(USB_CORE)/AVR8/EndpointStream_AVR8.c \
               $(USB_CORE)/AVR8/USBController_AVR8.c $(USB_CORE)/AVR8/USBInterrupt_AVR8.c \
               $(LUFA)/Drivers/USB/Class/Device/CDCClassDevice.c
APP_SOURCES := main.c protocol.c usb_serial.c Descriptors.c \
               $(if $(filter 1,$(USB_ONLY)),cartridge_usb_only.c,cartridge.c)
OBJECTS := $(addprefix $(BUILD)/,$(APP_SOURCES:.c=.o) $(USB_SOURCES:.c=.o))
CPPFLAGS := -I. -Isrc/config -Isrc/LUFA -DF_CPU=16000000UL -DF_USB=16000000UL \
            -DARCH=ARCH_AVR8 -DBOARD=BOARD_NONE -DUSE_LUFA_CONFIG_HEADER \
            -DGBCR_USB_ONLY=$(USB_ONLY)
CFLAGS := -mmcu=$(MCU) -std=gnu11 -Os -g -Wall -Wextra \
          -ffunction-sections -fdata-sections -MMD -MP
LDFLAGS := -mmcu=$(MCU) -Wl,--gc-sections,-Map=$(TARGET).map \
           -Wl,--section-start=.text=0,--defsym=__TEXT_REGION_LENGTH__=28672

.DEFAULT_GOAL := all
.PHONY: all size usb-only test test-sanitize clean
all: $(TARGET).hex size
$(TARGET).elf: $(OBJECTS)
	$(AVR_PREFIX)gcc $(LDFLAGS) $^ -o $@
$(TARGET).hex: $(TARGET).elf
	$(AVR_PREFIX)objcopy -O ihex -R .eeprom $< $@
$(BUILD)/%.o: %.c Makefile
	@mkdir -p $(dir $@)
	$(AVR_PREFIX)gcc $(CPPFLAGS) $(CFLAGS) -c $< -o $@
# --format=avr, not -C: newer binutils-avr (2.43) dropped the short option.
size: $(TARGET).elf
	$(AVR_PREFIX)size --format=avr --mcu=$(MCU) $<
usb-only:
	$(MAKE) USB_ONLY=1 all

test: build/test-protocol build/test-protocol-usb-only
	./build/test-protocol
	./build/test-protocol-usb-only
build/test-protocol: tests/test_protocol.c protocol.c protocol.h cartridge.h usb_serial.h Makefile
	@mkdir -p build
	$(HOST_CC) $(HOST_CFLAGS) -I. tests/test_protocol.c protocol.c -o $@
build/test-protocol-usb-only: tests/test_protocol.c protocol.c protocol.h cartridge.h usb_serial.h Makefile
	@mkdir -p build
	$(HOST_CC) $(HOST_CFLAGS) -DGBCR_USB_ONLY=1 -I. tests/test_protocol.c protocol.c -o $@
test-sanitize:
	$(MAKE) test HOST_CFLAGS='$(HOST_CFLAGS) -fsanitize=address,undefined -fno-omit-frame-pointer' -B
clean:
	rm -rf build
-include $(OBJECTS:.o=.d)
