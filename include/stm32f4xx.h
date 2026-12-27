/**
 * @file stm32f4xx.h
 * @brief Minimal CMSIS-style register definitions for an STM32F4-like MCU.
 *
 * Only the peripherals used by this project are defined: RCC, GPIO,
 * USART, I2C, SPI, ADC, NVIC and SysTick.  Register layouts and base
 * addresses follow the STM32F407 reference manual (RM0090).
 *
 * On target the peripheral pointers are the memory-mapped addresses.
 * With HOST_SIMULATION defined they point at mock register blocks
 * (see mock_registers.h) so the exact same driver code compiles and
 * runs under gcc on a development host.  No HAL is used anywhere.
 */
#ifndef STM32F4XX_H
#define STM32F4XX_H

#include <stdint.h>

#define __IO volatile

/* ------------------------------------------------------------------ */
/* Peripheral register structures                                      */
/* ------------------------------------------------------------------ */

typedef struct {
    __IO uint32_t CR;        /* 0x00 clock control                    */
    __IO uint32_t PLLCFGR;   /* 0x04 PLL configuration                */
    __IO uint32_t CFGR;      /* 0x08 clock configuration              */
    __IO uint32_t CIR;       /* 0x0C clock interrupt                  */
    __IO uint32_t AHB1RSTR;  /* 0x10 AHB1 reset                       */
    __IO uint32_t AHB2RSTR;  /* 0x14 AHB2 reset                       */
    __IO uint32_t AHB3RSTR;  /* 0x18 AHB3 reset                       */
    uint32_t      RESERVED0; /* 0x1C                                  */
    __IO uint32_t APB1RSTR;  /* 0x20 APB1 reset                       */
    __IO uint32_t APB2RSTR;  /* 0x24 APB2 reset                       */
    uint32_t      RESERVED1[2];
    __IO uint32_t AHB1ENR;   /* 0x30 AHB1 clock enable                */
    __IO uint32_t AHB2ENR;   /* 0x34 AHB2 clock enable                */
    __IO uint32_t AHB3ENR;   /* 0x38 AHB3 clock enable                */
    uint32_t      RESERVED2;
    __IO uint32_t APB1ENR;   /* 0x40 APB1 clock enable                */
    __IO uint32_t APB2ENR;   /* 0x44 APB2 clock enable                */
} RCC_TypeDef;

typedef struct {
    __IO uint32_t MODER;   /* 0x00 mode              */
    __IO uint32_t OTYPER;  /* 0x04 output type       */
    __IO uint32_t OSPEEDR; /* 0x08 output speed      */
    __IO uint32_t PUPDR;   /* 0x0C pull-up/down      */
    __IO uint32_t IDR;     /* 0x10 input data        */
    __IO uint32_t ODR;     /* 0x14 output data       */
    __IO uint32_t BSRR;    /* 0x18 bit set/reset     */
    __IO uint32_t LCKR;    /* 0x1C lock              */
    __IO uint32_t AFR[2];  /* 0x20 alternate function*/
} GPIO_TypeDef;

typedef struct {
    __IO uint32_t SR;  /* 0x00 status       */
    __IO uint32_t DR;  /* 0x04 data         */
    __IO uint32_t BRR; /* 0x08 baud rate    */
    __IO uint32_t CR1; /* 0x0C control 1    */
    __IO uint32_t CR2; /* 0x10 control 2    */
    __IO uint32_t CR3; /* 0x14 control 3    */
    __IO uint32_t GTPR;/* 0x18 guard time   */
} USART_TypeDef;

typedef struct {
    __IO uint32_t CR1;   /* 0x00 control 1     */
    __IO uint32_t CR2;   /* 0x04 control 2     */
    __IO uint32_t OAR1;  /* 0x08 own address 1 */
    __IO uint32_t OAR2;  /* 0x0C own address 2 */
    __IO uint32_t DR;    /* 0x10 data          */
    __IO uint32_t SR1;   /* 0x14 status 1      */
    __IO uint32_t SR2;   /* 0x18 status 2      */
    __IO uint32_t CCR;   /* 0x1C clock control */
    __IO uint32_t TRISE; /* 0x20 rise time     */
} I2C_TypeDef;

typedef struct {
    __IO uint32_t CR1;     /* 0x00 control 1       */
    __IO uint32_t CR2;     /* 0x04 control 2       */
    __IO uint32_t SR;      /* 0x08 status          */
    __IO uint32_t DR;      /* 0x0C data            */
    __IO uint32_t CRCPR;   /* 0x10 CRC polynomial  */
    __IO uint32_t RXCRCR;  /* 0x14 RX CRC          */
    __IO uint32_t TXCRCR;  /* 0x18 TX CRC          */
    __IO uint32_t I2SCFGR; /* 0x1C I2S config      */
    __IO uint32_t I2SPR;   /* 0x20 I2S prescaler   */
} SPI_TypeDef;

typedef struct {
    __IO uint32_t SR;    /* 0x00 status            */
    __IO uint32_t CR1;   /* 0x04 control 1         */
    __IO uint32_t CR2;   /* 0x08 control 2         */
    __IO uint32_t SMPR1; /* 0x0C sample time 1     */
    __IO uint32_t SMPR2; /* 0x10 sample time 2     */
    __IO uint32_t JOFR1; /* 0x14 injected offset 1 */
    __IO uint32_t JOFR2; /* 0x18 injected offset 2 */
    __IO uint32_t JOFR3; /* 0x1C injected offset 3 */
    __IO uint32_t JOFR4; /* 0x20 injected offset 4 */
    __IO uint32_t HTR;   /* 0x24 watchdog high     */
    __IO uint32_t LTR;   /* 0x28 watchdog low      */
    __IO uint32_t SQR1;  /* 0x2C regular seq 1     */
    __IO uint32_t SQR2;  /* 0x30 regular seq 2     */
    __IO uint32_t SQR3;  /* 0x34 regular seq 3     */
    __IO uint32_t JSQR;  /* 0x38 injected sequence */
    __IO uint32_t JDR1;  /* 0x3C injected data 1   */
    __IO uint32_t JDR2;  /* 0x40 injected data 2   */
    __IO uint32_t JDR3;  /* 0x44 injected data 3   */
    __IO uint32_t JDR4;  /* 0x48 injected data 4   */
    __IO uint32_t DR;    /* 0x4C regular data      */
} ADC_TypeDef;

typedef struct {
    __IO uint32_t CSR;   /* 0x00 common status   */
    __IO uint32_t CCR;   /* 0x04 common control  */
    __IO uint32_t CDR;   /* 0x08 common data     */
} ADC_Common_TypeDef;

typedef struct {
    __IO uint32_t ISER[8]; /* interrupt set-enable   */
    uint32_t      RESERVED0[24];
    __IO uint32_t ICER[8]; /* interrupt clear-enable */
    uint32_t      RESERVED1[24];
    __IO uint32_t ISPR[8]; /* interrupt set-pending  */
    uint32_t      RESERVED2[24];
    __IO uint32_t ICPR[8]; /* interrupt clear-pending*/
    uint32_t      RESERVED3[24];
    __IO uint32_t IABR[8]; /* interrupt active bit   */
    uint32_t      RESERVED4[56];
    __IO uint8_t  IP[240]; /* interrupt priorities   */
} NVIC_TypeDef;

typedef struct {
    __IO uint32_t CTRL; /* 0x00 control and status */
    __IO uint32_t LOAD; /* 0x04 reload value       */
    __IO uint32_t VAL;  /* 0x08 current value      */
    __IO uint32_t CALIB;/* 0x0C calibration        */
} SysTick_TypeDef;

/* ------------------------------------------------------------------ */
/* Peripheral instances                                                */
/* ------------------------------------------------------------------ */

#ifdef HOST_SIMULATION
/* Mock register blocks defined in src/mock_registers.c */
extern RCC_TypeDef        mock_rcc;
extern GPIO_TypeDef       mock_gpioa;
extern GPIO_TypeDef       mock_gpiob;
extern USART_TypeDef      mock_usart2;
extern I2C_TypeDef        mock_i2c1;
extern SPI_TypeDef        mock_spi1;
extern ADC_TypeDef        mock_adc1;
extern ADC_Common_TypeDef mock_adc_common;
extern NVIC_TypeDef       mock_nvic;
extern SysTick_TypeDef    mock_systick;

#define RCC        (&mock_rcc)
#define GPIOA      (&mock_gpioa)
#define GPIOB      (&mock_gpiob)
#define USART2     (&mock_usart2)
#define I2C1       (&mock_i2c1)
#define SPI1       (&mock_spi1)
#define ADC1       (&mock_adc1)
#define ADC_COMMON (&mock_adc_common)
#define NVIC       (&mock_nvic)
#define SysTick    (&mock_systick)
#else
#define RCC        ((RCC_TypeDef *)0x40023800UL)
#define GPIOA      ((GPIO_TypeDef *)0x40020000UL)
#define GPIOB      ((GPIO_TypeDef *)0x40020400UL)
#define USART2     ((USART_TypeDef *)0x40004400UL)
#define I2C1       ((I2C_TypeDef *)0x40005400UL)
#define SPI1       ((SPI_TypeDef *)0x40013000UL)
#define ADC1       ((ADC_TypeDef *)0x40012000UL)
#define ADC_COMMON ((ADC_Common_TypeDef *)0x40012300UL)
#define NVIC       ((NVIC_TypeDef *)0xE000E100UL)
#define SysTick    ((SysTick_TypeDef *)0xE000E010UL)
#endif

/* ------------------------------------------------------------------ */
/* Bit definitions                                                     */
/* ------------------------------------------------------------------ */

/* RCC clock enables */
#define RCC_AHB1ENR_GPIOAEN   (1UL << 0)
#define RCC_AHB1ENR_GPIOBEN   (1UL << 1)
#define RCC_APB1ENR_USART2EN  (1UL << 17)
#define RCC_APB1ENR_I2C1EN    (1UL << 21)
#define RCC_APB2ENR_SPI1EN    (1UL << 12)
#define RCC_APB2ENR_ADC1EN    (1UL << 8)

/* USART SR / CR1 */
#define USART_SR_RXNE   (1UL << 5)
#define USART_SR_TC     (1UL << 6)
#define USART_SR_TXE    (1UL << 7)
#define USART_CR1_RE    (1UL << 2)
#define USART_CR1_TE    (1UL << 3)
#define USART_CR1_RXNEIE (1UL << 5)
#define USART_CR1_TXEIE (1UL << 7)
#define USART_CR1_UE    (1UL << 13)

/* I2C CR1 / SR1 / SR2 */
#define I2C_CR1_PE      (1UL << 0)
#define I2C_CR1_START   (1UL << 8)
#define I2C_CR1_STOP    (1UL << 9)
#define I2C_CR1_ACK     (1UL << 10)
#define I2C_CR1_SWRST   (1UL << 15)
#define I2C_SR1_SB      (1UL << 0)
#define I2C_SR1_ADDR    (1UL << 1)
#define I2C_SR1_BTF     (1UL << 2)
#define I2C_SR1_RXNE    (1UL << 6)
#define I2C_SR1_TXE     (1UL << 7)
#define I2C_SR1_AF      (1UL << 10) /* acknowledge failure (NACK) */
#define I2C_SR2_BUSY    (1UL << 1)
#define I2C_SR2_TRA     (1UL << 2)
#define I2C_CCR_FS      (1UL << 15) /* fast mode */

/* SPI CR1 / SR */
#define SPI_CR1_CPHA    (1UL << 0)
#define SPI_CR1_CPOL    (1UL << 1)
#define SPI_CR1_MSTR    (1UL << 2)
#define SPI_CR1_BR_Pos  3
#define SPI_CR1_BR_Msk  (7UL << SPI_CR1_BR_Pos)
#define SPI_CR1_SPE     (1UL << 6)
#define SPI_CR1_SSI     (1UL << 8)
#define SPI_CR1_SSM     (1UL << 9)
#define SPI_SR_RXNE     (1UL << 0)
#define SPI_SR_TXE      (1UL << 1)
#define SPI_SR_BSY      (1UL << 7)

/* ADC SR / CR1 / CR2 / common CCR */
#define ADC_SR_EOC      (1UL << 1)
#define ADC_CR1_SCAN    (1UL << 8)
#define ADC_CR1_EOCIE   (1UL << 5)
#define ADC_CR2_ADON    (1UL << 0)
#define ADC_CR2_EOCS    (1UL << 10)
#define ADC_CR2_SWSTART (1UL << 30)
#define ADC_CCR_ADCPRE_Pos 16
#define ADC_CCR_ADCPRE_Msk (3UL << ADC_CCR_ADCPRE_Pos)

/* SysTick CTRL */
#define SYSTICK_CTRL_ENABLE    (1UL << 0)
#define SYSTICK_CTRL_TICKINT   (1UL << 1)
#define SYSTICK_CTRL_CLKSOURCE (1UL << 2)
#define SYSTICK_CTRL_COUNTFLAG (1UL << 16)

/* IRQ numbers (STM32F407 vector table) */
#define ADC_IRQn     18
#define I2C1_EV_IRQn 31
#define SPI1_IRQn    35
#define USART2_IRQn  38

static inline void nvic_enable_irq(uint32_t irq)
{
    NVIC->ISER[irq / 32U] = (1UL << (irq % 32U));
}

static inline void nvic_disable_irq(uint32_t irq)
{
    NVIC->ICER[irq / 32U] = (1UL << (irq % 32U));
}

static inline void nvic_set_priority(uint32_t irq, uint8_t priority)
{
    NVIC->IP[irq] = (uint8_t)(priority << 4); /* 4 priority bits implemented */
}

#endif /* STM32F4XX_H */
