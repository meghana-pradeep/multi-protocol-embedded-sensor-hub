/**
 * @file uart.c
 * @brief Register-level USART2 driver, interrupt-driven TX/RX rings.
 */
#include "uart.h"
#include "board.h"
#include "ring_buffer.h"
#include "stm32f4xx.h"

static ring_buffer_t tx_ring;
static ring_buffer_t rx_ring;

uint32_t uart_compute_brr(uint32_t pclk_hz, uint32_t baud)
{
    /* 16x oversampling: BRR holds USARTDIV in 12.4 fixed point, which
     * is numerically round(pclk / baud).  Adding baud/2 rounds to the
     * nearest divider, keeping baud error well under 0.1% here:
     * 42 MHz / 115200 = 364.58 -> BRR 365 -> actual 115068 baud. */
    return (pclk_hz + (baud / 2U)) / baud;
}

void uart_init(uint32_t baud)
{
    ring_buffer_init(&tx_ring);
    ring_buffer_init(&rx_ring);

    RCC->APB1ENR |= RCC_APB1ENR_USART2EN;
    USART2->CR1 = 0; /* disable while configuring */
    USART2->BRR = uart_compute_brr(BOARD_APB1_HZ, baud);
    /* 8 data bits, no parity, 1 stop bit are the reset defaults in
     * CR1/CR2, so only the enables and RX interrupt are set here. */
    USART2->CR1 = USART_CR1_TE | USART_CR1_RE | USART_CR1_RXNEIE |
                  USART_CR1_UE;

    nvic_set_priority(USART2_IRQn, 5);
    nvic_enable_irq(USART2_IRQn);
}

size_t uart_write(const uint8_t *data, size_t len)
{
    size_t queued = 0;
    while (queued < len && ring_buffer_push(&tx_ring, data[queued])) {
        queued++;
    }
    if (queued > 0) {
        /* Kick the transmitter: TXE is already set when idle, so
         * enabling TXEIE raises the interrupt immediately and the
         * ISR drains the ring byte by byte.  This call never waits
         * for the wire. */
        USART2->CR1 |= USART_CR1_TXEIE;
    }
    return queued;
}

size_t uart_write_str(const char *str)
{
    size_t len = 0;
    while (str[len] != '\0') {
        len++;
    }
    return uart_write((const uint8_t *)str, len);
}

bool uart_read_byte(uint8_t *byte)
{
    return ring_buffer_pop(&rx_ring, byte);
}

uint32_t uart_rx_available(void)
{
    return ring_buffer_available(&rx_ring);
}

uint32_t uart_tx_pending(void)
{
    return ring_buffer_available(&tx_ring);
}

uint32_t uart_rx_overflow_count(void)
{
    return rx_ring.overflow_count;
}

void uart_irq_handler(void)
{
    uint32_t sr = USART2->SR;

    if ((sr & USART_SR_RXNE) != 0U) {
        /* Reading DR clears RXNE on hardware.  The explicit SR clear
         * below is harmless on target and keeps the host mock (where
         * a plain struct read has no side effect) consistent. */
        uint8_t byte = (uint8_t)(USART2->DR & 0xFFU);
        USART2->SR &= ~USART_SR_RXNE;
        (void)ring_buffer_push(&rx_ring, byte); /* drops + counts if full */
    }

    if ((sr & USART_SR_TXE) != 0U &&
        (USART2->CR1 & USART_CR1_TXEIE) != 0U) {
        uint8_t byte;
        if (ring_buffer_pop(&tx_ring, &byte)) {
            USART2->DR = byte;
        } else {
            /* Nothing left: mask TXEIE or it would interrupt forever,
             * because TXE stays set whenever the shift register is idle. */
            USART2->CR1 &= ~USART_CR1_TXEIE;
        }
    }
}

#ifndef HOST_SIMULATION
void USART2_IRQHandler(void)
{
    uart_irq_handler();
}
#endif
