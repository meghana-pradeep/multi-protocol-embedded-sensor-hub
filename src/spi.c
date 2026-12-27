/**
 * @file spi.c
 * @brief Register-level SPI1 master driver, full-duplex 8-bit frames.
 */
#include "spi.h"
#include "board.h"
#include "stm32f4xx.h"

uint32_t spi_br_field(uint32_t baud_div)
{
    /* BR encoding: f_PCLK / 2^(BR+1), so BR = log2(baud_div) - 1. */
    uint32_t br = 0;
    uint32_t div = baud_div;
    while (div > 2U && br < 7U) {
        div >>= 1;
        br++;
    }
    return br;
}

void spi_init(const spi_config_t *cfg)
{
    RCC->APB2ENR |= RCC_APB2ENR_SPI1EN;

    SPI1->CR1 = 0; /* disable while configuring */
    SPI1->CR1 = SPI_CR1_MSTR | SPI_CR1_SSM | SPI_CR1_SSI |
                (spi_br_field(cfg->baud_div) << SPI_CR1_BR_Pos) |
                (cfg->cpol ? SPI_CR1_CPOL : 0U) |
                (cfg->cpha ? SPI_CR1_CPHA : 0U);
    /* SSM+SSI: software slave management with internal NSS high, so
     * the master never faults into slave mode; the real chip-select
     * is the PA4 GPIO toggled by spi_cs_assert/deassert. */
    SPI1->CR1 |= SPI_CR1_SPE;

    spi_cs_deassert();
}

void spi_cs_assert(void)
{
    GPIOA->BSRR = (1UL << (BOARD_SPI_CS_PIN + 16U)); /* reset bit = low */
    GPIOA->ODR &= ~(1UL << BOARD_SPI_CS_PIN);        /* keep mock ODR true */
}

void spi_cs_deassert(void)
{
    GPIOA->BSRR = (1UL << BOARD_SPI_CS_PIN);         /* set bit = high */
    GPIOA->ODR |= (1UL << BOARD_SPI_CS_PIN);
}

uint8_t spi_transfer(uint8_t tx_byte)
{
    while ((SPI1->SR & SPI_SR_TXE) == 0U) {
        /* TX buffer empty: safe to load DR */
    }
    SPI1->DR = tx_byte;
    while ((SPI1->SR & SPI_SR_RXNE) == 0U) {
        /* Full-duplex: the received byte lands as the sent byte leaves.
         * Reading DR below also clears RXNE on hardware. */
    }
    return (uint8_t)(SPI1->DR & 0xFFU);
}

void spi_transfer_buffer(const uint8_t *tx, uint8_t *rx, size_t len)
{
    size_t i;
    for (i = 0; i < len; i++) {
        uint8_t out = (tx != NULL) ? tx[i] : 0xFFU; /* dummy clocks */
        uint8_t in = spi_transfer(out);
        if (rx != NULL) {
            rx[i] = in;
        }
    }
    while ((SPI1->SR & SPI_SR_BSY) != 0U) {
        /* Wait for the last bit to leave before CS can rise. */
    }
}
