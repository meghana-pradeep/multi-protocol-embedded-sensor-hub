/**
 * @file uart.h
 * @brief Register-level USART2 driver with interrupt-driven ring buffers.
 *
 * TX: uart_write() only enqueues bytes and enables the TXE interrupt;
 *     the ISR drains the ring into DR, so callers never block waiting
 *     for the wire.  RX: the ISR pushes every received byte into the
 *     RX ring; the application polls uart_read_byte().
 */
#ifndef UART_H
#define UART_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** BRR value for 16x oversampling: round(pclk / baud). Pure function. */
uint32_t uart_compute_brr(uint32_t pclk_hz, uint32_t baud);

void     uart_init(uint32_t baud);                 /* USART2, 8N1, IRQs on */
size_t   uart_write(const uint8_t *data, size_t len); /* bytes queued     */
size_t   uart_write_str(const char *str);
bool     uart_read_byte(uint8_t *byte);            /* false if RX empty   */
uint32_t uart_rx_available(void);
uint32_t uart_tx_pending(void);
uint32_t uart_rx_overflow_count(void);

/** Interrupt service routine body (vector name: USART2_IRQHandler). */
void uart_irq_handler(void);

#endif /* UART_H */
