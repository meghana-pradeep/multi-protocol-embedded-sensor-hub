# Host-simulation build for the multi-protocol embedded sensor hub.
#
#   make test   build + run the host test suite (mock peripherals)
#   make demo   build + run 3 simulated acquisition cycles
#   make clean
#
# The on-target build uses STM32CubeIDE / arm-none-eabi-gcc with the
# same src/*.c files except mock_registers.c, and without
# -DHOST_SIMULATION.  See README.md.

CC      ?= gcc
CFLAGS  ?= -std=c11 -Wall -Wextra -Werror -O2 -g
CPPFLAGS += -Iinclude -DHOST_SIMULATION
LDLIBS  += -pthread

DRIVERS := src/ring_buffer.c src/board.c src/uart.c src/i2c.c \
           src/spi.c src/adc.c src/systick.c src/sensor_hub.c \
           src/mock_registers.c

BUILD := build

.PHONY: all test demo clean
all: test

$(BUILD)/test_sensor_hub: tests/test_sensor_hub.c $(DRIVERS)
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -o $@ $(LDLIBS)

$(BUILD)/sensor_hub_demo: src/main.c $(DRIVERS)
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -o $@ $(LDLIBS)

test: $(BUILD)/test_sensor_hub
	./$(BUILD)/test_sensor_hub

demo: $(BUILD)/sensor_hub_demo
	./$(BUILD)/sensor_hub_demo

clean:
	rm -rf $(BUILD)
