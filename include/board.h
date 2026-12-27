/**
 * @file board.h
 * @brief Board/clock configuration for the sensor hub (STM32F407-like).
 *
 * Clock tree assumed by every driver in this project:
 *   SYSCLK 168 MHz, AHB 168 MHz, APB1 42 MHz, APB2 84 MHz.
 * Pin map (see README for the full table):
 *   USART2  PA2 (TX) / PA3 (RX)          AF7
 *   I2C1    PB6 (SCL) / PB7 (SDA)        AF4, open-drain, pull-up
 *   SPI1    PA5 (SCK) / PA6 (MISO) / PA7 (MOSI)  AF5, PA4 = CS (GPIO)
 *   ADC1    PA0 = channel 0, analogue input
 */
#ifndef BOARD_H
#define BOARD_H

#include <stdint.h>

#define BOARD_SYSCLK_HZ   168000000UL
#define BOARD_APB1_HZ      42000000UL
#define BOARD_APB2_HZ      84000000UL

#define BOARD_UART_BAUD      115200UL
#define BOARD_I2C_SPEED_HZ   400000UL   /* fast mode */
#define BOARD_SPI_BAUD_DIV   16U        /* APB2/16 = 5.25 MHz */
#define BOARD_ADC_VREF_MV    3300U
#define BOARD_SAMPLE_PERIOD_MS 100U

/* SPI chip-select: PA4, plain GPIO output, active low. */
#define BOARD_SPI_CS_PIN 4U

/* Configure GPIO alternate functions for all hub peripherals. */
void board_gpio_init(void);

#endif /* BOARD_H */
