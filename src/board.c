/**
 * @file board.c
 * @brief Register-level GPIO alternate-function setup for the hub pins.
 */
#include "board.h"
#include "stm32f4xx.h"

/* MODER field values */
#define GPIO_MODE_INPUT  0U
#define GPIO_MODE_OUTPUT 1U
#define GPIO_MODE_AF     2U
#define GPIO_MODE_ANALOG 3U

static void gpio_set_mode(GPIO_TypeDef *port, uint32_t pin, uint32_t mode)
{
    port->MODER &= ~(3UL << (pin * 2U));
    port->MODER |= (mode << (pin * 2U));
}

static void gpio_set_af(GPIO_TypeDef *port, uint32_t pin, uint32_t af)
{
    uint32_t reg = pin / 8U;              /* AFR[0] pins 0-7, AFR[1] 8-15 */
    uint32_t shift = (pin % 8U) * 4U;
    port->AFR[reg] &= ~(0xFUL << shift);
    port->AFR[reg] |= (af << shift);
}

static void gpio_set_speed_high(GPIO_TypeDef *port, uint32_t pin)
{
    port->OSPEEDR &= ~(3UL << (pin * 2U));
    port->OSPEEDR |= (2UL << (pin * 2U)); /* high speed */
}

void board_gpio_init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN | RCC_AHB1ENR_GPIOBEN;

    /* USART2: PA2 = TX, PA3 = RX, AF7 */
    gpio_set_mode(GPIOA, 2, GPIO_MODE_AF);
    gpio_set_mode(GPIOA, 3, GPIO_MODE_AF);
    gpio_set_af(GPIOA, 2, 7);
    gpio_set_af(GPIOA, 3, 7);
    gpio_set_speed_high(GPIOA, 2);

    /* I2C1: PB6 = SCL, PB7 = SDA, AF4, open-drain with pull-ups.
     * I2C lines must never be driven high actively; the pull-ups
     * (external 4.7k on a real board) do that. */
    gpio_set_mode(GPIOB, 6, GPIO_MODE_AF);
    gpio_set_mode(GPIOB, 7, GPIO_MODE_AF);
    gpio_set_af(GPIOB, 6, 4);
    gpio_set_af(GPIOB, 7, 4);
    GPIOB->OTYPER |= (1UL << 6) | (1UL << 7);          /* open-drain */
    GPIOB->PUPDR &= ~((3UL << 12) | (3UL << 14));
    GPIOB->PUPDR |= (1UL << 12) | (1UL << 14);          /* pull-up    */
    gpio_set_speed_high(GPIOB, 6);
    gpio_set_speed_high(GPIOB, 7);

    /* SPI1: PA5 = SCK, PA6 = MISO, PA7 = MOSI, AF5; PA4 = CS output */
    gpio_set_mode(GPIOA, 5, GPIO_MODE_AF);
    gpio_set_mode(GPIOA, 6, GPIO_MODE_AF);
    gpio_set_mode(GPIOA, 7, GPIO_MODE_AF);
    gpio_set_af(GPIOA, 5, 5);
    gpio_set_af(GPIOA, 6, 5);
    gpio_set_af(GPIOA, 7, 5);
    gpio_set_speed_high(GPIOA, 5);
    gpio_set_speed_high(GPIOA, 7);
    gpio_set_mode(GPIOA, BOARD_SPI_CS_PIN, GPIO_MODE_OUTPUT);
    GPIOA->BSRR = (1UL << BOARD_SPI_CS_PIN);            /* CS idle high */

    /* ADC1 channel 0: PA0 analogue, no pull */
    gpio_set_mode(GPIOA, 0, GPIO_MODE_ANALOG);
    GPIOA->PUPDR &= ~(3UL << 0);
}
