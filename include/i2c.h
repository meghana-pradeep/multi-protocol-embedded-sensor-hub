/**
 * @file i2c.h
 * @brief Register-level I2C1 master driver (polling, bounded timeouts).
 *
 * I2C transactions here are short (a few bytes at 400 kHz), so the
 * driver polls status flags with a hard loop bound instead of taking
 * an interrupt per byte.  Every wait can fail: a missing ACK returns
 * I2C_ERR_NACK and a stuck bus returns I2C_ERR_TIMEOUT; in both cases
 * a STOP is generated and the error flag cleared so the bus is left
 * usable for the next transaction.
 */
#ifndef I2C_H
#define I2C_H

#include <stddef.h>
#include <stdint.h>

typedef enum {
    I2C_OK = 0,
    I2C_ERR_NACK,    /* slave did not acknowledge address/data */
    I2C_ERR_TIMEOUT, /* flag never arrived: bus stuck/dead    */
    I2C_ERR_ARG      /* bad argument (NULL / zero length)     */
} i2c_status_t;

/** CCR/TRISE values for a given APB1 clock and bus speed. Pure helpers. */
uint32_t i2c_compute_ccr(uint32_t pclk_hz, uint32_t speed_hz);
uint32_t i2c_compute_trise(uint32_t pclk_hz, uint32_t speed_hz);

void i2c_init(uint32_t speed_hz); /* I2C1 master, 7-bit addressing */

/** Write len bytes to 7-bit slave @p addr, then STOP. */
i2c_status_t i2c_write(uint8_t addr, const uint8_t *data, size_t len);

/** Read len bytes from 7-bit slave @p addr (ACK all but last), STOP. */
i2c_status_t i2c_read(uint8_t addr, uint8_t *data, size_t len);

/** Classic register read: write reg pointer, repeated START, read. */
i2c_status_t i2c_read_reg(uint8_t addr, uint8_t reg, uint8_t *data, size_t len);

/** Write one register: [reg][value], then STOP. */
i2c_status_t i2c_write_reg(uint8_t addr, uint8_t reg, uint8_t value);

#endif /* I2C_H */
