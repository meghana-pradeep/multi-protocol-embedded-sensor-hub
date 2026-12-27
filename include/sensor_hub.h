/**
 * @file sensor_hub.h
 * @brief Application layer: periodic multi-protocol sensor acquisition.
 *
 * One acquisition cycle reads:
 *   - temperature from a TC74-style I2C sensor (7-bit addr 0x4D,
 *     register 0x00, one signed byte in whole degrees C),
 *   - a device-ID byte from an SPI sensor (command 0x9F, JEDEC-style),
 *   - an analogue channel on ADC1 channel 0 (PA0).
 * The reading is formatted as one text line and queued on the UART
 * TX ring; the UART ISR drains it asynchronously, so the acquisition
 * path itself never waits for the serial wire.
 */
#ifndef SENSOR_HUB_H
#define SENSOR_HUB_H

#include <stddef.h>
#include <stdint.h>

#define SENSOR_HUB_TEMP_I2C_ADDR 0x4DU /* TC74A5 */
#define SENSOR_HUB_TEMP_REG      0x00U
#define SENSOR_HUB_SPI_ID_CMD    0x9FU
#define SENSOR_HUB_ADC_CHANNEL   0U

typedef struct {
    uint32_t sequence;      /* acquisition counter, starts at 1 */
    int16_t  temperature_c; /* whole degrees C, signed          */
    uint8_t  spi_device_id;
    uint16_t adc_raw;       /* 12-bit code                      */
    uint32_t adc_mv;        /* scaled millivolts                */
    uint32_t timestamp_ms;  /* SysTick time of acquisition      */
} sensor_reading_t;

typedef enum {
    SENSOR_HUB_OK = 0,
    SENSOR_HUB_ERR_I2C,
    SENSOR_HUB_ERR_ADC
} sensor_hub_status_t;

void sensor_hub_init(void);

/** Run one acquisition cycle into @p reading (sequence auto-increments). */
sensor_hub_status_t sensor_hub_acquire(sensor_reading_t *reading);

/** Format one report line, e.g.
 *  "[0007] t=700ms T=25C SPI_ID=0xFF ADC=2048 (1650mV)\r\n"
 *  Returns the number of characters written (excluding NUL). */
size_t sensor_hub_format_report(const sensor_reading_t *reading,
                                char *buf, size_t buf_size);

/** Acquire + format + queue on UART. Returns the acquire status. */
sensor_hub_status_t sensor_hub_poll_and_report(void);

/** Decode a TC74 temperature byte (two's complement, 1 LSB = 1 C). */
int16_t sensor_hub_decode_temp_c(uint8_t raw);

#endif /* SENSOR_HUB_H */
