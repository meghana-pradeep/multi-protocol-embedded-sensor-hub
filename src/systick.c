/**
 * @file systick.c
 * @brief 1 ms SysTick timebase.
 */
#include "systick.h"
#include "board.h"
#include "stm32f4xx.h"

static volatile uint32_t millis_count;

uint32_t systick_load_for_1ms(uint32_t sysclk_hz)
{
    return (sysclk_hz / 1000UL) - 1UL; /* 168 MHz -> 167999 */
}

void systick_init(void)
{
    millis_count = 0;
    SysTick->LOAD = systick_load_for_1ms(BOARD_SYSCLK_HZ);
    SysTick->VAL = 0;
    SysTick->CTRL = SYSTICK_CTRL_CLKSOURCE | SYSTICK_CTRL_TICKINT |
                    SYSTICK_CTRL_ENABLE;
}

uint32_t systick_millis(void)
{
    return millis_count;
}

uint32_t systick_elapsed_ms(uint32_t since_ms)
{
    /* Unsigned subtraction stays correct across the 2^32 wrap. */
    return millis_count - since_ms;
}

void systick_delay_ms(uint32_t ms)
{
    uint32_t start = millis_count;
    while (systick_elapsed_ms(start) < ms) {
#ifdef HOST_SIMULATION
        /* No hardware timer on the host: advance time manually so
         * the delay terminates and stays testable. */
        systick_irq_handler();
#endif
    }
}

void systick_irq_handler(void)
{
    millis_count++;
}

#ifndef HOST_SIMULATION
void SysTick_Handler(void)
{
    systick_irq_handler();
}
#endif
