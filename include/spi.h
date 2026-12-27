/**
 * @file spi.h
 * @brief Register-level SPI1 master driver, full-duplex, 8-bit frames.
 *
 * SPI is inherently full-duplex: every byte clocked out on MOSI
 * simultaneously clocks one byte in on MISO, so the primitive is a
 * single-byte exchange.  Chip-select is a plain GPIO (PA4) toggled by
 * spi_cs_assert()/spi_cs_deassert() so multi-byte sensor frames stay
 * inside one CS assertion.
 */
#ifndef SPI_H
#define SPI_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint8_t  cpol;      /* clock polarity 0/1            */
    uint8_t  cpha;      /* clock phase 0/1               */
    uint32_t baud_div;  /* power of two, 2..256 (APB2/x) */
} spi_config_t;

/** BR field encoding for a baud divider (2->0, 4->1, ..., 256->7). */
uint32_t spi_br_field(uint32_t baud_div);

void    spi_init(const spi_config_t *cfg);
void    spi_cs_assert(void);    /* PA4 low  */
void    spi_cs_deassert(void);  /* PA4 high */
uint8_t spi_transfer(uint8_t tx_byte); /* exchange one byte */
/** Exchange len bytes; rx may be NULL to discard, tx may be NULL to
 *  clock out 0xFF dummy bytes (typical sensor register read). */
void    spi_transfer_buffer(const uint8_t *tx, uint8_t *rx, size_t len);

#endif /* SPI_H */
