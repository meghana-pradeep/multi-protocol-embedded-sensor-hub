/**
 * @file adc.c
 * @brief Register-level ADC1 driver: single, scan and EOC-interrupt.
 */
#include "adc.h"
#include "board.h"
#include "stm32f4xx.h"
#ifdef HOST_SIMULATION
#include <sched.h>
#endif

#ifdef HOST_SIMULATION
/* On the host the "hardware" is a simulator thread subject to OS
 * scheduling, so the poll bound must span far more wall-clock time
 * than on target, where 1e6 iterations is already ~10-20 ms. */
#define ADC_TIMEOUT_LOOPS 200000000UL
#else
#define ADC_TIMEOUT_LOOPS 1000000UL
#endif

static volatile uint16_t latest_result;
static volatile bool     result_ready;

uint32_t adc_raw_to_mv(uint16_t raw, uint32_t vref_mv)
{
    /* raw / 4095 * vref, rounded to nearest millivolt. */
    return ((uint32_t)raw * vref_mv + (ADC_FULL_SCALE / 2U)) /
           ADC_FULL_SCALE;
}

uint32_t adc_pack_sqr3(const uint8_t *channels, size_t count)
{
    uint32_t sqr3 = 0;
    size_t i;
    if (count > ADC_MAX_CHANNELS) {
        count = ADC_MAX_CHANNELS;
    }
    for (i = 0; i < count; i++) {
        sqr3 |= (uint32_t)(channels[i] & 0x1FU) << (i * 5U);
    }
    return sqr3;
}

void adc_init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_ADC1EN;

    /* ADCCLK = APB2 / 4 = 21 MHz (max 36 MHz on STM32F4). */
    ADC_COMMON->CCR &= ~ADC_CCR_ADCPRE_Msk;
    ADC_COMMON->CCR |= (1UL << ADC_CCR_ADCPRE_Pos); /* divide by 4 */

    ADC1->CR1 = 0; /* 12-bit resolution is the reset default */
    ADC1->CR2 = ADC_CR2_EOCS; /* EOC after each conversion (scan-safe) */
    /* Sample time 56 cycles for channels 0-9: a middle setting that
     * tolerates moderately high source impedance.  SMPR2 holds 3 bits
     * per channel for channels 0-9; 0b011 = 56 cycles. */
    ADC1->SMPR2 = 0;
    {
        uint32_t ch;
        for (ch = 0; ch < 10U; ch++) {
            ADC1->SMPR2 |= (3UL << (ch * 3U));
        }
    }
    ADC1->CR2 |= ADC_CR2_ADON; /* power up the ADC */
}

static adc_status_t wait_eoc(void)
{
    uint32_t timeout = ADC_TIMEOUT_LOOPS;
    while ((ADC1->SR & ADC_SR_EOC) == 0U) {
        if (--timeout == 0U) {
            return ADC_ERR_TIMEOUT;
        }
#ifdef HOST_SIMULATION
        if ((timeout & 0x3FFU) == 0U) {
            sched_yield();
        }
#endif
    }
    return ADC_OK;
}

static uint16_t read_dr_and_clear_eoc(void)
{
    uint16_t raw = (uint16_t)(ADC1->DR & 0xFFFU);
    ADC1->SR &= ~ADC_SR_EOC; /* DR read clears EOC on HW; explicit
                                clear keeps the host mock consistent */
    return raw;
}

adc_status_t adc_read_channel(uint8_t channel, uint16_t *raw_out)
{
    adc_status_t st;
    if (raw_out == NULL || channel > 15U) {
        return ADC_ERR_ARG;
    }
    ADC1->CR1 &= ~ADC_CR1_SCAN;
    ADC1->SQR1 = 0;                       /* sequence length 1 */
    ADC1->SQR3 = adc_pack_sqr3(&channel, 1);
    ADC1->SR &= ~ADC_SR_EOC;
    ADC1->CR2 |= ADC_CR2_SWSTART;
    st = wait_eoc();
    if (st != ADC_OK) {
        return st;
    }
    *raw_out = read_dr_and_clear_eoc();
    return ADC_OK;
}

adc_status_t adc_scan_read(const uint8_t *channels, uint16_t *raw_out,
                           size_t count)
{
    adc_status_t st;
    size_t i;

    if (channels == NULL || raw_out == NULL || count == 0U ||
        count > ADC_MAX_CHANNELS) {
        return ADC_ERR_ARG;
    }
    for (i = 0; i < count; i++) {
        if (channels[i] > 15U) {
            return ADC_ERR_ARG;
        }
    }
    ADC1->SQR3 = adc_pack_sqr3(channels, count);
    ADC1->SQR1 = (uint32_t)(count - 1U) << 20; /* L field: conversions-1 */
    ADC1->CR1 |= ADC_CR1_SCAN;
    ADC1->SR &= ~ADC_SR_EOC;
    ADC1->CR2 |= ADC_CR2_SWSTART;
    for (i = 0; i < count; i++) {
        /* EOCS=1: EOC after every conversion, read DR before the
         * next result overwrites it. */
        st = wait_eoc();
        if (st != ADC_OK) {
            ADC1->CR1 &= ~ADC_CR1_SCAN;
            return st;
        }
        raw_out[i] = read_dr_and_clear_eoc();
    }
    ADC1->CR1 &= ~ADC_CR1_SCAN;
    return ADC_OK;
}

void adc_start_conversion(uint8_t channel)
{
    result_ready = false;
    ADC1->CR1 &= ~ADC_CR1_SCAN;
    ADC1->SQR1 = 0;
    ADC1->SQR3 = adc_pack_sqr3(&channel, 1);
    ADC1->SR &= ~ADC_SR_EOC;
    ADC1->CR1 |= ADC_CR1_EOCIE;
    nvic_set_priority(ADC_IRQn, 6);
    nvic_enable_irq(ADC_IRQn);
    ADC1->CR2 |= ADC_CR2_SWSTART;
}

bool adc_result_ready(void)
{
    return result_ready;
}

uint16_t adc_latest_result(void)
{
    result_ready = false;
    return latest_result;
}

void adc_irq_handler(void)
{
    if ((ADC1->SR & ADC_SR_EOC) != 0U) {
        latest_result = read_dr_and_clear_eoc();
        result_ready = true;
    }
}

#ifndef HOST_SIMULATION
void ADC_IRQHandler(void)
{
    adc_irq_handler();
}
#endif
