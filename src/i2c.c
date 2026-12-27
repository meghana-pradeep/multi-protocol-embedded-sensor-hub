/**
 * @file i2c.c
 * @brief Register-level I2C1 master driver with ACK + timeout handling.
 *
 * Flag sequences follow RM0090 master transmitter/receiver mode:
 * START -> SB, address -> ADDR (cleared by reading SR1 then SR2),
 * data bytes gated by TXE/RXNE, STOP at the end.  Every wait is
 * bounded; a NACK (AF flag) or a timeout aborts with STOP so the
 * bus is never left wedged.
 */
#include "i2c.h"
#include "board.h"
#include "stm32f4xx.h"
#ifdef HOST_SIMULATION
#include <sched.h> /* yield to the mock simulator thread while polling */
#endif

/* Poll bound: generous for a 400 kHz bus (one byte ~22.5 us) yet
 * finite, so a dead slave cannot hang the firmware. */
#ifdef HOST_SIMULATION
/* On the host the "hardware" is a simulator thread subject to OS
 * scheduling, so the poll bound must span far more wall-clock time
 * than on target, where 1e6 iterations is already ~10-20 ms. */
#define I2C_TIMEOUT_LOOPS 200000000UL
#else
#define I2C_TIMEOUT_LOOPS 1000000UL
#endif

uint32_t i2c_compute_ccr(uint32_t pclk_hz, uint32_t speed_hz)
{
    if (speed_hz <= 100000UL) {
        /* Standard mode: T_high = T_low = CCR * T_pclk */
        return pclk_hz / (2UL * speed_hz);
    }
    /* Fast mode, DUTY=0: T_low = 2*CCR*T_pclk, T_high = CCR*T_pclk,
     * so the period is 3*CCR*T_pclk.  42 MHz / (3*400 kHz) = 35. */
    return pclk_hz / (3UL * speed_hz);
}

uint32_t i2c_compute_trise(uint32_t pclk_hz, uint32_t speed_hz)
{
    /* Max rise time: 1000 ns standard mode, 300 ns fast mode.
     * TRISE = (max_rise_ns / T_pclk_ns) + 1. */
    uint32_t max_rise_ns = (speed_hz <= 100000UL) ? 1000U : 300U;
    return ((pclk_hz / 1000000UL) * max_rise_ns / 1000UL) + 1UL;
}

void i2c_init(uint32_t speed_hz)
{
    RCC->APB1ENR |= RCC_APB1ENR_I2C1EN;

    I2C1->CR1 = I2C_CR1_SWRST; /* software reset, then release */
    I2C1->CR1 = 0;

    I2C1->CR2 = BOARD_APB1_HZ / 1000000UL; /* peripheral clock in MHz */
    I2C1->CCR = i2c_compute_ccr(BOARD_APB1_HZ, speed_hz) |
                ((speed_hz > 100000UL) ? I2C_CCR_FS : 0U);
    I2C1->TRISE = i2c_compute_trise(BOARD_APB1_HZ, speed_hz);
    I2C1->CR1 = I2C_CR1_PE | I2C_CR1_ACK;
}

/* Wait until (SR1 & mask) == mask, watching for NACK. */
static i2c_status_t wait_sr1(uint32_t mask)
{
    uint32_t timeout = I2C_TIMEOUT_LOOPS;
    while ((I2C1->SR1 & mask) != mask) {
        if ((I2C1->SR1 & I2C_SR1_AF) != 0U) {
            return I2C_ERR_NACK;
        }
        if (--timeout == 0U) {
            return I2C_ERR_TIMEOUT;
        }
#ifdef HOST_SIMULATION
        if ((timeout & 0x3FFU) == 0U) {
            sched_yield();
        }
#endif
    }
    return I2C_OK;
}

static void i2c_stop(void)
{
    uint32_t timeout = I2C_TIMEOUT_LOOPS;
    I2C1->CR1 |= I2C_CR1_STOP;
    /* Hardware clears STOP once the stop condition is generated.
     * Waiting for that (bounded) guarantees the bus is idle before
     * the next transaction starts. */
    while ((I2C1->CR1 & I2C_CR1_STOP) != 0U && --timeout != 0U) {
#ifdef HOST_SIMULATION
        if ((timeout & 0x3FFU) == 0U) {
            sched_yield();
        }
#endif
    }
}

static i2c_status_t i2c_abort(i2c_status_t status)
{
    I2C1->SR1 &= ~I2C_SR1_AF; /* clear acknowledge-failure flag */
    I2C1->CR1 &= ~I2C_CR1_START; /* drop any pending start request */
    i2c_stop();
    I2C1->CR1 |= I2C_CR1_ACK; /* restore ACK for the next transfer */
    return status;
}

static i2c_status_t i2c_start(void)
{
    /* Clear any stale status flags from a previous (possibly
     * aborted) transaction so the SB/ADDR waits below can only be
     * satisfied by this transaction.  These bits are read-only or
     * clear-on-write-0 on hardware, so this is safe on target and
     * keeps the host mock handshake deterministic. */
    I2C1->SR1 &= ~(I2C_SR1_SB | I2C_SR1_ADDR | I2C_SR1_AF |
                   I2C_SR1_RXNE);
    I2C1->CR1 |= I2C_CR1_ACK;
    I2C1->CR1 |= I2C_CR1_START;
    return wait_sr1(I2C_SR1_SB);
}

/* Send 7-bit address + R/W bit and clear ADDR (SR1 read, then SR2). */
static i2c_status_t i2c_send_address(uint8_t addr, uint8_t read)
{
    i2c_status_t st;
    I2C1->DR = (uint32_t)((addr << 1) | (read & 1U));
    /* SB is cleared by reading SR1 then writing DR; the explicit
     * clear after the DR write is harmless on target and signals
     * the host mock that the address byte is ready in DR. */
    I2C1->SR1 &= ~I2C_SR1_SB;
    st = wait_sr1(I2C_SR1_ADDR);
    if (st != I2C_OK) {
        return st;
    }
    (void)I2C1->SR1;
    (void)I2C1->SR2; /* this read is what clears ADDR on hardware */
    I2C1->SR1 &= ~I2C_SR1_ADDR; /* explicit clear: harmless on target
                                   (read-only bit), keeps the host
                                   mock register model consistent */
    return I2C_OK;
}

i2c_status_t i2c_write(uint8_t addr, const uint8_t *data, size_t len)
{
    i2c_status_t st;
    size_t i;

    if (data == NULL || len == 0U) {
        return I2C_ERR_ARG;
    }
    st = i2c_start();
    if (st != I2C_OK) {
        return i2c_abort(st);
    }
    st = i2c_send_address(addr, 0);
    if (st != I2C_OK) {
        return i2c_abort(st);
    }
    for (i = 0; i < len; i++) {
        st = wait_sr1(I2C_SR1_TXE);
        if (st != I2C_OK) {
            return i2c_abort(st);
        }
        I2C1->DR = data[i];
    }
    st = wait_sr1(I2C_SR1_TXE | I2C_SR1_BTF); /* last byte fully out */
    if (st != I2C_OK) {
        return i2c_abort(st);
    }
    i2c_stop();
    return I2C_OK;
}

i2c_status_t i2c_read(uint8_t addr, uint8_t *data, size_t len)
{
    i2c_status_t st;
    size_t i;

    if (data == NULL || len == 0U) {
        return I2C_ERR_ARG;
    }
    st = i2c_start();
    if (st != I2C_OK) {
        return i2c_abort(st);
    }

    /* Address phase needs ADDR handled specially for a 1-byte read:
     * ACK must be cleared and STOP set before the byte arrives. */
    I2C1->DR = (uint32_t)((addr << 1) | 1U);
    I2C1->SR1 &= ~I2C_SR1_SB;
    st = wait_sr1(I2C_SR1_ADDR);
    if (st != I2C_OK) {
        return i2c_abort(st);
    }
    if (len == 1U) {
        I2C1->CR1 &= ~I2C_CR1_ACK; /* NACK the only byte */
        (void)I2C1->SR1;
        (void)I2C1->SR2;           /* clear ADDR */
        I2C1->SR1 &= ~I2C_SR1_ADDR;
        i2c_stop();
        st = wait_sr1(I2C_SR1_RXNE);
        if (st != I2C_OK) {
            return i2c_abort(st);
        }
        data[0] = (uint8_t)(I2C1->DR & 0xFFU);
        I2C1->SR1 &= ~I2C_SR1_RXNE; /* DR read clears RXNE on HW */
        I2C1->CR1 |= I2C_CR1_ACK;
        return I2C_OK;
    }

    (void)I2C1->SR1;
    (void)I2C1->SR2; /* clear ADDR, ACK stays on */
    I2C1->SR1 &= ~I2C_SR1_ADDR;
    for (i = 0; i < len; i++) {
        if (i == len - 1U) {
            I2C1->CR1 &= ~I2C_CR1_ACK; /* NACK the last byte */
            i2c_stop();
        }
        st = wait_sr1(I2C_SR1_RXNE);
        if (st != I2C_OK) {
            return i2c_abort(st);
        }
        data[i] = (uint8_t)(I2C1->DR & 0xFFU);
        I2C1->SR1 &= ~I2C_SR1_RXNE;
    }
    I2C1->CR1 |= I2C_CR1_ACK;
    return I2C_OK;
}

i2c_status_t i2c_read_reg(uint8_t addr, uint8_t reg, uint8_t *data,
                          size_t len)
{
    i2c_status_t st;

    if (data == NULL || len == 0U) {
        return I2C_ERR_ARG;
    }
    /* Phase 1: write the register pointer, but keep the bus with a
     * repeated START instead of STOP so no other master can interleave. */
    st = i2c_start();
    if (st != I2C_OK) {
        return i2c_abort(st);
    }
    st = i2c_send_address(addr, 0);
    if (st != I2C_OK) {
        return i2c_abort(st);
    }
    st = wait_sr1(I2C_SR1_TXE);
    if (st != I2C_OK) {
        return i2c_abort(st);
    }
    I2C1->DR = reg;
    st = wait_sr1(I2C_SR1_TXE | I2C_SR1_BTF);
    if (st != I2C_OK) {
        return i2c_abort(st);
    }
    /* Phase 2: repeated START + read (i2c_read issues its own START,
     * which on an already-owned bus is exactly a repeated START). */
    return i2c_read(addr, data, len);
}

i2c_status_t i2c_write_reg(uint8_t addr, uint8_t reg, uint8_t value)
{
    uint8_t buf[2] = {reg, value};
    return i2c_write(addr, buf, sizeof(buf));
}
