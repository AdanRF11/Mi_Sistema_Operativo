MCU := atmega328p
F_CPU := 16000000UL
CC := avr-gcc
OBJCOPY := avr-objcopy
HOST_CC ?= cc
PYTHON ?= python3
PORT ?= /dev/ttyACM0
UPLOAD_BAUD ?= 115200

CFLAGS := -mmcu=$(MCU) -DF_CPU=$(F_CPU) -Iinclude -std=gnu11
CFLAGS += -Os -Wall -Wextra -Werror -ffunction-sections -fdata-sections
CFLAGS += -fstack-usage -fno-lto

SOURCES := kernel/kernel.c sched/scheduler.c mem/heap.c sync/sync.c
SOURCES += drivers/gpio.c drivers/timer.c drivers/uart.c
SOURCES += shell/shell.c app/demo.c app/main.c

OBJECTS := $(patsubst %.c,build/%.o,$(SOURCES))
OBJECTS += build/kernel/port.o
DEPS := $(OBJECTS:.o=.d)

.PHONY: all clean test flash size

all: build/kernel.hex size

build/%.o: %.c
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

build/kernel/port.o: kernel/port.S
	mkdir -p $(dir $@)
	$(CC) -mmcu=$(MCU) -DF_CPU=$(F_CPU) -Iinclude -MMD -MP -c $< -o $@

build/kernel.elf: $(OBJECTS)
	$(CC) -mmcu=$(MCU) -Wl,--gc-sections,-Map,build/kernel.map $(OBJECTS) -o $@

build/kernel.hex: build/kernel.elf
	$(OBJCOPY) -O ihex -R .eeprom $< $@

size: build/kernel.elf
	$(PYTHON) tools/check_size.py $<

test:
	mkdir -p build
	$(HOST_CC) -std=c11 -Wall -Wextra -Werror -Iinclude tests/test_heap.c mem/heap.c -o build/test_heap
	./build/test_heap

flash: all
	avrdude -p $(MCU) -c arduino -P $(PORT) -b $(UPLOAD_BAUD) -D -U flash:w:build/kernel.hex:i

clean:
	rm -rf build

-include $(DEPS)
