/**
 * @file sensor_hub.c
 * @brief Periodic multi-protocol acquisition + UART reporting.
 */
#include "sensor_hub.h"
#include "adc.h"
#include "board.h"
#include "i2c.h"
#include "spi.h"
#include "systick.h"
#include "uart.h"

#include <stdio.h>

static uint32_t sequence_counter;

int16_t sensor_hub_decode_temp_c(uint8_t raw)
{
    /* TC74: two's complement, 1 LSB = 1 degree C, range -65..+127. */
    return (int16_t)(int8_t)raw;
}

void sensor_hub_init(void)
{
    sequence_counter = 0;
    board_gpio_init();
    systick_init();
    uart_init(BOARD_UART_BAUD);
    i2c_init(BOARD_I2C_SPEED_HZ);
    {
        spi_config_t spi_cfg = {0, 0, BOARD_SPI_BAUD_DIV}; /* mode 0 */
        spi_init(&spi_cfg);
    }
    adc_init();
}

sensor_hub_status_t sensor_hub_acquire(sensor_reading_t *reading)
{
    uint8_t  temp_raw = 0;
    uint16_t adc_raw = 0;

    /* 1. I2C temperature (TC74 register 0x00, repeated START read). */
    if (i2c_read_reg(SENSOR_HUB_TEMP_I2C_ADDR, SENSOR_HUB_TEMP_REG,
                     &temp_raw, 1) != I2C_OK) {
        return SENSOR_HUB_ERR_I2C;
    }
    reading->temperature_c = sensor_hub_decode_temp_c(temp_raw);

    /* 2. SPI device ID: send command, clock one dummy byte back. */
    spi_cs_assert();
    (void)spi_transfer(SENSOR_HUB_SPI_ID_CMD);
    reading->spi_device_id = spi_transfer(0xFFU);
    spi_cs_deassert();

    /* 3. ADC channel 0 (analogue sensor / potentiometer on PA0). */
    if (adc_read_channel(SENSOR_HUB_ADC_CHANNEL, &adc_raw) != ADC_OK) {
        return SENSOR_HUB_ERR_ADC;
    }
    reading->adc_raw = adc_raw;
    reading->adc_mv = adc_raw_to_mv(adc_raw, BOARD_ADC_VREF_MV);

    reading->sequence = ++sequence_counter;
    reading->timestamp_ms = systick_millis();
    return SENSOR_HUB_OK;
}

size_t sensor_hub_format_report(const sensor_reading_t *reading,
                                char *buf, size_t buf_size)
{
    int written = snprintf(buf, buf_size,
                           "[%04lu] t=%lums T=%dC SPI_ID=0x%02X "
                           "ADC=%u (%lumV)\r\n",
                           (unsigned long)reading->sequence,
                           (unsigned long)reading->timestamp_ms,
                           (int)reading->temperature_c,
                           (unsigned)reading->spi_device_id,
                           (unsigned)reading->adc_raw,
                           (unsigned long)reading->adc_mv);
    if (written < 0) {
        return 0;
    }
    if ((size_t)written >= buf_size) {
        return buf_size - 1U; /* truncated */
    }
    return (size_t)written;
}

sensor_hub_status_t sensor_hub_poll_and_report(void)
{
    sensor_reading_t reading;
    sensor_hub_status_t st = sensor_hub_acquire(&reading);
    char line[80];
    size_t len;

    if (st != SENSOR_HUB_OK) {
        (void)uart_write_str("ERR sensor read failed\r\n");
        return st;
    }
    len = sensor_hub_format_report(&reading, line, sizeof(line));
    /* Enqueue only: the UART TX interrupt drains the ring while the
     * CPU goes back to sleep / waits for the next SysTick period. */
    (void)uart_write((const uint8_t *)line, len);
    return SENSOR_HUB_OK;
}
