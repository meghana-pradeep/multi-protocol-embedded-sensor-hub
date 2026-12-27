/**
 * @file systick.h
 * @brief 1 ms SysTick timebase driving periodic sensor acquisition.
 */
#ifndef SYSTICK_H
#define SYSTICK_H

#include <stdint.h>

/** LOAD value for a 1 ms tick at @p sysclk_hz. Pure function. */
uint32_t systick_load_for_1ms(uint32_t sysclk_hz);

void     systick_init(void);          /* 1 ms tick, interrupt enabled */
uint32_t systick_millis(void);        /* ms since init (wraps at 2^32) */
uint32_t systick_elapsed_ms(uint32_t since_ms);
void     systick_delay_ms(uint32_t ms);

/** Interrupt service routine body (vector name: SysTick_Handler). */
void systick_irq_handler(void);

#endif /* SYSTICK_H */
