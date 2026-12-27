/**
 * @file mock_registers.h
 * @brief Host-simulation mock peripheral layer (HOST_SIMULATION only).
 *
 * The mock register blocks stand in for memory-mapped hardware.  A
 * small simulator thread models the flag behaviour the drivers poll
 * for: I2C START->SB, address->ADDR (or AF for NACK), RX byte supply,
 * and ADC SWSTART->EOC with queued conversion results.  UART RX bytes
 * are injected by the test, which then calls the ISR body directly,
 * exactly as the NVIC would on target.  SPI is modelled as loopback
 * (MISO tied to MOSI), so a transfer returns the byte sent.
 *
 * Known modelling limits (see README): multi-byte I2C reads are not
 * sequenced byte-by-byte, and SPI MISO data cannot differ from MOSI.
 * This file is never compiled for the target.
 */
#ifndef MOCK_REGISTERS_H
#define MOCK_REGISTERS_H

#ifdef HOST_SIMULATION

#include <stdbool.h>
#include <stdint.h>

/** Start the simulator thread and reset all mock registers. */
void mock_init(void);
/** Stop the simulator thread. */
void mock_deinit(void);
/** Reset registers/queues/counters to power-on-like state. */
void mock_reset_all(void);

/* --- I2C slave model ------------------------------------------------ */
void     mock_i2c_queue_rx(uint8_t byte);   /* byte slave will send   */
void     mock_i2c_set_ack(bool ack);        /* false -> NACK address  */
void     mock_i2c_set_enabled(bool enabled);/* false -> dead bus      */
uint32_t mock_i2c_start_count(void);
uint32_t mock_i2c_stop_count(void);

/* --- ADC model ------------------------------------------------------ */
void mock_adc_queue_result(uint16_t raw);   /* next conversion result */

/* --- UART model ----------------------------------------------------- */
/** Place a byte in USART2 DR with RXNE set, as if it arrived on RX. */
void mock_uart_inject_rx(uint8_t byte);

#endif /* HOST_SIMULATION */
#endif /* MOCK_REGISTERS_H */
