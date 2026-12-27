/**
 * @file main.c
 * @brief Sensor hub entry point.
 *
 * On target: initialise everything, then acquire + report every
 * BOARD_SAMPLE_PERIOD_MS, paced by the 1 ms SysTick.  UART TX/RX and
 * the tick itself are interrupt-driven; the short I2C/SPI/ADC
 * transactions run in the main loop with bounded timeouts.
 *
 * On host (HOST_SIMULATION, `make demo`): the same acquisition code
 * runs against the mock peripherals for three cycles and the UART
 * report bytes are drained by calling the ISR body directly, the way
 * the NVIC would on hardware.
 */
#include "board.h"
#include "sensor_hub.h"
#include "systick.h"
#include "uart.h"

#ifdef HOST_SIMULATION
#include "mock_registers.h"
#include "stm32f4xx.h"
#include <stdio.h>

int main(void)
{
    int cycle;

    mock_init();
    sensor_hub_init();
    printf("Multi-protocol embedded sensor hub (host simulation)\n");

    for (cycle = 0; cycle < 3; cycle++) {
        /* Queue the values the mock sensors will "measure". */
        mock_i2c_queue_rx((uint8_t)(25 + cycle));       /* 25, 26, 27 C */
        mock_adc_queue_result((uint16_t)(2048 + cycle * 128));

        systick_delay_ms(BOARD_SAMPLE_PERIOD_MS);
        if (sensor_hub_poll_and_report() != SENSOR_HUB_OK) {
            printf("acquisition failed\n");
            mock_deinit();
            return 1;
        }
        /* Drain the UART TX ring through the ISR body and print what
         * would have gone out on PA2.  SPI ID reads 0xFF because the
         * mock models SPI as loopback (dummy byte comes back). */
        while (uart_tx_pending() > 0U) {
            uart_irq_handler();
            putchar((int)(USART2->DR & 0xFFU));
        }
    }
    mock_deinit();
    return 0;
}

#else /* target */

int main(void)
{
    uint32_t last_sample_ms;

    sensor_hub_init();
    (void)uart_write_str("Multi-protocol embedded sensor hub\r\n");
    last_sample_ms = systick_millis();

    for (;;) {
        if (systick_elapsed_ms(last_sample_ms) >= BOARD_SAMPLE_PERIOD_MS) {
            last_sample_ms = systick_millis();
            (void)sensor_hub_poll_and_report();
        }
        /* Echo any byte received on UART RX (simple command channel
         * placeholder: proves the RX interrupt path end to end). */
        {
            uint8_t byte;
            if (uart_read_byte(&byte)) {
                (void)uart_write(&byte, 1);
            }
        }
        __asm volatile("wfi"); /* sleep until SysTick/UART interrupt */
    }
}

#endif
