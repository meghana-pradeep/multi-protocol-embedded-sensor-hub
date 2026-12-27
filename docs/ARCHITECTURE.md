# Architecture notes

## Why polling for I2C/SPI/ADC but interrupts for UART/SysTick?

The acquisition transactions are short and bounded: an I2C register
read at 400 kHz is ~90 µs, an SPI exchange ~1 µs, an ADC conversion
~4 µs. Taking an interrupt per byte would add state-machine complexity
for no latency benefit at a 100 ms sampling period, so those drivers
poll status flags — but every wait has a hard iteration bound and
returns a distinct error (`I2C_ERR_NACK`, `I2C_ERR_TIMEOUT`,
`ADC_ERR_TIMEOUT`) instead of hanging.

UART is the opposite case: a ~45-character report at 115200 baud takes
~3.9 ms on the wire, and received bytes arrive at unpredictable times.
Both directions therefore run through interrupt-driven ring buffers so
the CPU never waits on the serial line. SysTick provides the 1 ms
timebase that paces acquisition; the main loop sleeps with `WFI`
between events.

## Ring buffer invariants

- Size is a power of two (128) so indices wrap with a mask.
- One slot is kept empty: `head == tail` means empty,
  `(head + 1) & mask == tail` means full. Usable capacity is 127.
- `head` is written only by the producer, `tail` only by the consumer,
  so the UART ISR ↔ main-loop handoff needs no locks on Cortex-M.
- Push into a full buffer drops the newest byte and increments
  `overflow_count` — queued data is never silently corrupted.

## Error handling policy

- I2C: NACK (AF flag) or timeout aborts the transaction with STOP,
  clears AF, restores ACK, and returns an error code. The next
  transaction starts by clearing stale status flags, so an aborted
  transfer cannot poison the following one.
- Sensor hub: an I2C or ADC failure aborts the cycle, reports
  `ERR sensor read failed` over UART, and does not publish stale data.
- UART RX overflow is counted and exposed via
  `uart_rx_overflow_count()`.

## Host simulation model

With `HOST_SIMULATION` defined, peripheral pointers in
`include/stm32f4xx.h` refer to mock register blocks instead of
memory-mapped addresses, and a simulator thread in
`src/mock_registers.c` plays the hardware:

- I2C: START → SB; address byte in DR (signalled by the driver
  clearing SB after the DR write, mirroring the hardware sequence) →
  ADDR, or AF in NACK mode; read addresses load the next queued byte
  into DR with ADDR+RXNE set in a single update; STOP is counted and
  cleared.
- ADC: SWSTART → next queued result in DR with EOC set; scan mode
  supplies further results as EOC clears.
- UART: TXE held set; tests inject RX bytes and call the ISR body
  directly, as the NVIC would.
- SPI: TXE/RXNE held set and DR is a plain variable — a loopback
  model (MISO tied to MOSI).

Known limits: SPI MISO data cannot differ from MOSI in the mock;
multi-byte I2C reads are not sequenced byte-by-byte; timing/latency
is not modelled. The mock verifies driver logic and register
configuration, not electrical behaviour.

One subtlety worth recording: because mock registers are shared
software variables, a driver read-modify-write on a status register
can clobber a flag the simulator sets between the read and the
write-back — a race real hardware does not have. The simulator
therefore sets ADDR and RXNE in a single update after loading DR, so
the driver can only observe ADDR once RXNE is already set. This was
found by stress-running the test suite (80 consecutive runs) after
intermittent failures.
