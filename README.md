# Multi-Protocol Embedded Sensor Hub

Bare-metal Embedded C firmware for an STM32F4-class microcontroller that
periodically reads sensors over **I2C, SPI and ADC** and reports the results
over **UART** — with every peripheral driver written at register level.
No HAL, no vendor libraries: direct register access throughout, with a
small CMSIS-style register header written for this project.

The same driver code also compiles and runs on a development host against
a mock peripheral layer, so the logic is unit-tested with plain `gcc`
before it ever touches a board.

## Overview

Every 100 ms (paced by a 1 ms SysTick interrupt) the hub runs one
acquisition cycle:

1. **Temperature** from a TC74-style I2C sensor (7-bit address `0x4D`,
   register `0x00`, one signed byte in whole °C), read with a repeated
   START.
2. **Device ID** from an SPI sensor (command `0x9F`, JEDEC-style), using
   full-duplex transfers inside one chip-select assertion.
3. **Analogue input** on ADC1 channel 0 (PA0), 12-bit, scaled to
   millivolts against a 3.3 V reference.

The reading is formatted as one line and queued into the UART transmit
ring buffer; the UART TX interrupt drains it asynchronously, so the
acquisition path never blocks waiting for the serial wire:

```
[0001] t=100ms T=25C SPI_ID=0xFF ADC=2048 (1650mV)
```

## Features

- **Register-level drivers, no HAL** — RCC clock enables, GPIO alternate
  functions, USART, I2C, SPI, ADC, NVIC and SysTick are all configured by
  writing peripheral registers directly (`include/stm32f4xx.h` defines the
  register maps for the peripherals used).
- **Interrupt-driven UART** — TX and RX each have a 128-byte
  single-producer/single-consumer ring buffer. `uart_write()` only
  enqueues and enables the TXE interrupt; the ISR drains the ring and
  masks TXEIE when empty. RX bytes are queued by the ISR; overflow drops
  the newest byte and is counted, never corrupting queued data.
- **I2C master with error handling** — START/STOP/repeated-START,
  7-bit addressing, ACK/NACK handling (AF flag), and a bounded timeout on
  every flag wait. A NACKing or dead slave returns an error code and the
  bus is left usable, instead of hanging the firmware.
- **SPI master, full-duplex** — configurable CPOL/CPHA (modes 0–3) and
  baud divider, software chip-select on a GPIO, single-byte and buffer
  transfers (NULL TX clocks out `0xFF` dummies for register reads).
- **ADC single, scan and interrupt modes** — 12-bit conversions,
  ADCCLK = APB2/4 = 21 MHz, scan sequences of up to 6 channels with
  EOC-after-each-conversion, plus an EOC-interrupt completion path.
- **Host simulation + tests** — a mock register layer and a small
  simulator thread model the flag behaviour the drivers poll for
  (I2C SB/ADDR/AF/RXNE, ADC SWSTART→EOC, UART RX injection, SPI
  loopback), so 50 checks run on any machine with `make test`.

## Architecture

```mermaid
flowchart TD
    ST[SysTick 1 ms IRQ] -->|100 ms period| APP[sensor_hub_acquire]
    APP -->|i2c_read_reg| I2C[I2C1 master driver]
    APP -->|spi_transfer| SPI[SPI1 master driver]
    APP -->|adc_read_channel| ADC[ADC1 driver]
    I2C --> TEMP[TC74 temp sensor<br/>PB6/PB7, 400 kHz]
    SPI --> ID[SPI sensor ID<br/>PA4-PA7, 5.25 MHz]
    ADC --> AIN[Analogue input<br/>PA0, 12-bit]
    APP -->|format + enqueue| TXR[UART TX ring buffer]
    TXR -->|TXE interrupt| UART[USART2 driver]
    UART --> HOST[Host / terminal<br/>PA2/PA3, 115200 8N1]
    HOST -->|RXNE interrupt| RXR[UART RX ring buffer]
```

ASCII fallback:

```
 SysTick IRQ (1 ms) --100 ms--> sensor_hub_acquire()
                                   |        |        |
                              I2C1 read  SPI1 xfer  ADC1 conv
                              (TC74)     (dev ID)   (PA0)
                                   \        |        /
                                    format report line
                                           |
                                    UART TX ring buffer
                                           | TXE IRQ
                                    USART2 --> host terminal
                                    USART2 <-- host (RXNE IRQ -> RX ring)
```

Layering: `src/main.c` → `src/sensor_hub.c` (application) →
`src/uart.c`, `src/i2c.c`, `src/spi.c`, `src/adc.c`, `src/systick.c`,
`src/board.c` (drivers) → `include/stm32f4xx.h` (registers).
`src/mock_registers.c` replaces the memory-mapped addresses with mock
register blocks when `HOST_SIMULATION` is defined; it is never compiled
for the target.

## Pin / protocol map

Clock tree assumed throughout: SYSCLK 168 MHz, APB1 42 MHz, APB2 84 MHz
(STM32F407-style).

| Peripheral | Pins | Config | Settings |
|---|---|---|---|
| USART2 | PA2 TX, PA3 RX (AF7) | 8N1, TX/RX interrupts | 115200 baud, BRR = 365 from 42 MHz |
| I2C1 | PB6 SCL, PB7 SDA (AF4) | open-drain + pull-up | fast mode 400 kHz, CCR = 35, TRISE = 13 |
| SPI1 | PA5 SCK, PA6 MISO, PA7 MOSI (AF5), PA4 CS (GPIO) | master, mode 0 default | APB2/16 = 5.25 MHz, 8-bit frames |
| ADC1 | PA0 = channel 0 | analogue input | 12-bit, ADCCLK 21 MHz, 56-cycle sample time |
| SysTick | — | core timer, interrupt | 1 ms tick, LOAD = 167999 at 168 MHz |

Interrupt priorities: USART2 = 5, ADC = 6 (lower number = higher
priority); SysTick uses the default priority.

## Interrupt design and latency

Design target: **one full acquisition cycle completes in under 5 ms**,
so the 100 ms sampling period is never at risk and the CPU can sleep
(`WFI`) between cycles. Budget for the acquisition path itself:

| Step | Estimate | Basis |
|---|---|---|
| I2C temperature read | ~90 µs | ~4 bytes × 9 bits at 400 kHz |
| SPI ID read | ~1 µs | 2 bytes at 5.25 MHz |
| ADC conversion | ~4 µs | (56 + 12) cycles at 21 MHz |
| Formatting + UART enqueue | a few µs | `snprintf` + ring-buffer push |
| **Total acquisition** | **well under 1 ms** | leaves large margin vs the 5 ms target |

The one slow item is the report line itself: ~45 characters at
115200 baud takes ~3.9 ms on the wire. That is exactly why TX is
interrupt-driven from a ring buffer — enqueueing is microseconds, and
the UART drains the line in the background while the CPU sleeps or
prepares the next cycle. I2C/SPI/ADC transactions are short and bounded,
so they poll status flags with hard timeouts instead of taking an
interrupt per byte; SysTick, UART RX/TX and ADC EOC are interrupt-driven.

**Honesty note:** the sub-5 ms figure is a *design target* derived from
the bus timings above. It has **not** been measured on hardware — see
Verification status below. Host simulation verifies logic, not timing.

## Build and run the host tests

Requires only `gcc` and `make`:

```sh
make test    # build + run the 50-check host simulation suite
make demo    # run 3 simulated acquisition cycles and print the reports
make clean
```

`make test` compiles the real drivers with `-DHOST_SIMULATION` against
the mock peripheral layer and exercises: ring-buffer wrap-around and
overflow, UART baud calculation, TX/RX through the ISR body, I2C
write/read/NACK/timeout transactions, SPI configuration, full-duplex
loopback and chip-select, ADC single/scan/interrupt conversions and
millivolt scaling, SysTick timebase, GPIO alternate-function setup, and
a full sensor-hub acquisition + report cycle. It prints PASS/FAIL per
check and exits non-zero on any failure.

`make demo` output (SPI ID reads `0xFF` because the mock models SPI as
loopback — the dummy byte comes back):

```
Multi-protocol embedded sensor hub (host simulation)
[0001] t=100ms T=25C SPI_ID=0xFF ADC=2048 (1650mV)
[0002] t=200ms T=26C SPI_ID=0xFF ADC=2176 (1754mV)
[0003] t=300ms T=27C SPI_ID=0xFF ADC=2304 (1857mV)
```

## Build for target (STM32CubeIDE)

On-target build requires STM32CubeIDE (or `arm-none-eabi-gcc` with a
startup file and linker script) and an STM32F407-class board; it was
**not** run in the environment where this repository was prepared.

1. Create a new STM32 project for your board/MCU (e.g. STM32F407VG)
   with the default startup code and linker script. Do not add HAL
   drivers.
2. Copy `include/` and `src/` into the project, **excluding**
   `src/mock_registers.c`, and add `include/` to the include path.
3. Make sure `HOST_SIMULATION` is **not** defined. The drivers then use
   the real memory-mapped peripheral addresses, and the IRQ handler
   names (`USART2_IRQHandler`, `ADC_IRQHandler`, `SysTick_Handler`)
   match the vector table.
4. Configure the system clock to 168 MHz (APB1 42 MHz, APB2 84 MHz) in
   your startup/`SystemInit` code — the baud-rate, I2C timing and
   SysTick calculations in `include/board.h` assume that clock tree.
5. Wire a TC74-style I2C temperature sensor to PB6/PB7 (with 4.7 kΩ
   pull-ups), an SPI device to PA4–PA7, an analogue source to PA0, and
   a USB-serial adapter to PA2/PA3. Build, flash, and open a terminal
   at 115200 8N1.

## Verification status

- ✅ **Host simulation verified:** `make test` — 50/50 checks pass
  (also stress-run repeatedly to shake out mock-simulator races).
- ✅ **Host demo verified:** `make demo` prints three acquisition
  reports through the real formatting + UART ring-buffer path.
- ⚠️ **On-target build not run here:** no STM32CubeIDE, ARM toolchain
  or board was available in this environment. Register layouts,
  addresses and flag sequences follow the STM32F407 reference manual
  (RM0090), but the firmware has not been compiled for ARM or run on
  hardware yet.
- ⚠️ **Mock modelling limits:** SPI is modelled as loopback (MISO tied
  to MOSI), so a distinct MISO byte cannot be simulated; multi-byte
  I2C reads are not sequenced byte-by-byte by the mock (single-byte
  register reads, as used by the hub, are). Latency figures are
  design calculations, not measurements.

## Project structure

```
include/   stm32f4xx.h (register maps), board.h, driver + app headers,
           mock_registers.h
src/       ring_buffer.c, board.c, uart.c, i2c.c, spi.c, adc.c,
           systick.c, sensor_hub.c, main.c, mock_registers.c (host only)
tests/     test_sensor_hub.c — host simulation test suite
docs/      ARCHITECTURE.md — design notes
Makefile   host test/demo build
```

## Tech stack

Embedded C (C11) · STM32F4 register-level programming · UART / I2C /
SPI / ADC · NVIC interrupts · SysTick · ring buffers · host-based
mock/simulation testing with gcc + Make · STM32CubeIDE for target builds

## Author

**Meghana Pradeep** — final-year B.E. Electronics and Communication
Engineering student interested in embedded systems, digital VLSI and
RTL design.

## License

MIT — see [LICENSE](LICENSE).
