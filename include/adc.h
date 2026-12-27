/**
 * @file adc.h
 * @brief Register-level ADC1 driver: single + scan conversions.
 *
 * 12-bit right-aligned conversions, ADCCLK = APB2/4 = 21 MHz.
 * Two completion styles are provided:
 *   - polling with a bounded timeout (adc_read_channel / adc_scan_read)
 *   - interrupt on EOC (adc_start_conversion + ADC_IRQHandler), which
 *     stores the result for adc_latest_result().
 * Scan mode converts a sequence of channels back-to-back; with EOCS
 * set, EOC fires after each conversion so the CPU can read DR before
 * the next result overwrites it (no DMA in this project).
 */
#ifndef ADC_H
#define ADC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define ADC_MAX_CHANNELS 6U
#define ADC_FULL_SCALE   4095U

typedef enum {
    ADC_OK = 0,
    ADC_ERR_TIMEOUT,
    ADC_ERR_ARG
} adc_status_t;

/** Scale a raw 12-bit code to millivolts. Pure function. */
uint32_t adc_raw_to_mv(uint16_t raw, uint32_t vref_mv);

/** SQR3 packing for up to 6 channels (5 bits each). Pure function. */
uint32_t adc_pack_sqr3(const uint8_t *channels, size_t count);

void adc_init(void);

/** One polling conversion on @p channel (0..15). */
adc_status_t adc_read_channel(uint8_t channel, uint16_t *raw_out);

/** Scan-convert @p count channels in order into @p raw_out. */
adc_status_t adc_scan_read(const uint8_t *channels, uint16_t *raw_out,
                           size_t count);

/** Start one conversion and complete it in the EOC interrupt. */
void     adc_start_conversion(uint8_t channel);
bool     adc_result_ready(void);
uint16_t adc_latest_result(void); /* also clears the ready flag */

/** Interrupt service routine body (vector name: ADC_IRQHandler). */
void adc_irq_handler(void);

#endif /* ADC_H */
