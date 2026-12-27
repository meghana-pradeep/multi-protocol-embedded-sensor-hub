/**
 * @file test_sensor_hub.c
 * @brief Host-simulation test suite for the sensor hub drivers.
 *
 * Exercises the real driver code against the mock register layer:
 * ring-buffer wrap/overflow, UART TX/RX through the ISR body, I2C
 * write/read/NACK/timeout transactions, SPI full-duplex loopback and
 * chip-select, ADC single/scan/interrupt conversions and scaling,
 * SysTick timebase, and a full sensor-hub acquisition + report.
 * Prints PASS/FAIL per test and a summary; exit code is non-zero if
 * anything fails.
 */
#include <stdio.h>
#include <string.h>

#include "adc.h"
#include "board.h"
#include "i2c.h"
#include "mock_registers.h"
#include "ring_buffer.h"
#include "sensor_hub.h"
#include "spi.h"
#include "stm32f4xx.h"
#include "systick.h"
#include "uart.h"

static int tests_run;
static int tests_failed;

#define CHECK(name, cond)                                              \
    do {                                                               \
        tests_run++;                                                   \
        if (cond) {                                                    \
            printf("PASS: %s\n", name);                                \
        } else {                                                       \
            printf("FAIL: %s (line %d)\n", name, __LINE__);            \
            tests_failed++;                                            \
        }                                                            \
    } while (0)

/* ------------------------------------------------------------------ */
static void test_ring_buffer(void)
{
    ring_buffer_t rb;
    uint8_t byte = 0;
    int i;
    bool ok;

    ring_buffer_init(&rb);
    CHECK("ring buffer starts empty",
          ring_buffer_is_empty(&rb) && ring_buffer_available(&rb) == 0U);
    CHECK("ring buffer pop on empty fails", !ring_buffer_pop(&rb, &byte));

    /* Fill to capacity (size-1 usable), then overflow. */
    ok = true;
    for (i = 0; i < (int)RING_BUFFER_SIZE - 1; i++) {
        ok = ok && ring_buffer_push(&rb, (uint8_t)i);
    }
    CHECK("ring buffer fills to capacity-1", ok && ring_buffer_is_full(&rb));
    CHECK("ring buffer push when full drops + counts overflow",
          !ring_buffer_push(&rb, 0xEE) && rb.overflow_count == 1U);

    /* Drain half, refill past the physical end (wrap-around), drain all
     * and verify FIFO order survived the wrap. */
    ok = true;
    for (i = 0; i < 64; i++) {
        ok = ok && ring_buffer_pop(&rb, &byte) && byte == (uint8_t)i;
    }
    for (i = 0; i < 64; i++) {
        ok = ok && ring_buffer_push(&rb, (uint8_t)(200 + i));
    }
    for (i = 64; i < (int)RING_BUFFER_SIZE - 1; i++) {
        ok = ok && ring_buffer_pop(&rb, &byte) && byte == (uint8_t)i;
    }
    for (i = 0; i < 64; i++) {
        ok = ok && ring_buffer_pop(&rb, &byte) &&
             byte == (uint8_t)(200 + i);
    }
    CHECK("ring buffer wrap-around preserves FIFO order",
          ok && ring_buffer_is_empty(&rb));
}

/* ------------------------------------------------------------------ */
static void test_uart(void)
{
    char drained[32];
    size_t n = 0;
    uint8_t byte = 0;
    int i;

    mock_reset_all();
    uart_init(BOARD_UART_BAUD);

    CHECK("uart BRR for 42MHz/115200 is 365",
          uart_compute_brr(42000000UL, 115200UL) == 365U &&
          USART2->BRR == 365U);
    CHECK("uart CR1 has UE/TE/RE/RXNEIE set",
          (USART2->CR1 & (USART_CR1_UE | USART_CR1_TE | USART_CR1_RE |
                          USART_CR1_RXNEIE)) ==
              (USART_CR1_UE | USART_CR1_TE | USART_CR1_RE |
               USART_CR1_RXNEIE));
    CHECK("uart NVIC IRQ enabled",
          (NVIC->ISER[USART2_IRQn / 32] &
           (1UL << (USART2_IRQn % 32))) != 0U);

    /* TX: enqueue is non-blocking; the ISR drains one byte per call. */
    CHECK("uart_write queues without blocking",
          uart_write_str("HELLO") == 5U && uart_tx_pending() == 5U &&
          (USART2->CR1 & USART_CR1_TXEIE) != 0U);
    while (uart_tx_pending() > 0U && n < sizeof(drained) - 1U) {
        uart_irq_handler();
        drained[n++] = (char)(USART2->DR & 0xFFU);
    }
    drained[n] = '\0';
    CHECK("uart TX ISR drains ring in order", strcmp(drained, "HELLO") == 0);
    uart_irq_handler(); /* one more: ring empty, ISR must mask TXEIE */
    CHECK("uart TX ISR masks TXEIE when ring empty",
          (USART2->CR1 & USART_CR1_TXEIE) == 0U);

    /* RX: inject bytes as hardware would, service via the ISR body. */
    mock_uart_inject_rx('O');
    uart_irq_handler();
    mock_uart_inject_rx('K');
    uart_irq_handler();
    CHECK("uart RX ISR queues received bytes",
          uart_rx_available() == 2U && uart_read_byte(&byte) &&
          byte == 'O' && uart_read_byte(&byte) && byte == 'K');

    /* RX overflow: flood past capacity, oldest data must survive. */
    for (i = 0; i < 200; i++) {
        mock_uart_inject_rx((uint8_t)i);
        uart_irq_handler();
    }
    CHECK("uart RX overflow drops newest and counts",
          uart_rx_overflow_count() > 0U &&
          uart_rx_available() == RING_BUFFER_SIZE - 1U &&
          uart_read_byte(&byte) && byte == 0U);
}

/* ------------------------------------------------------------------ */
static void test_i2c(void)
{
    uint8_t value = 0;
    uint8_t buf[3] = {0x10, 0xAB, 0xCD};
    uint32_t stops_before;

    mock_reset_all();
    i2c_init(BOARD_I2C_SPEED_HZ);

    CHECK("i2c CCR for 42MHz fast-mode 400kHz is 35 + FS bit",
          i2c_compute_ccr(42000000UL, 400000UL) == 35U &&
          (I2C1->CCR & 0xFFFU) == 35U && (I2C1->CCR & I2C_CCR_FS) != 0U);
    CHECK("i2c TRISE for 42MHz fast-mode is 13",
          i2c_compute_trise(42000000UL, 400000UL) == 13U &&
          I2C1->TRISE == 13U);
    CHECK("i2c CR2 peripheral clock field is 42 MHz", I2C1->CR2 == 42U);

    /* Write transaction: START, addr+W, reg, value, STOP. */
    stops_before = mock_i2c_stop_count();
    CHECK("i2c_write_reg succeeds against ACKing slave",
          i2c_write_reg(0x4D, 0x01, 0x60) == I2C_OK &&
          (I2C1->DR & 0xFFU) == 0x60U &&
          mock_i2c_stop_count() == stops_before + 1U &&
          mock_i2c_start_count() >= 1U);

    CHECK("i2c_write multi-byte succeeds",
          i2c_write(0x4D, buf, sizeof(buf)) == I2C_OK &&
          (I2C1->DR & 0xFFU) == 0xCDU);

    /* Register read with repeated START: slave returns 25 (degrees C). */
    mock_i2c_queue_rx(25);
    CHECK("i2c_read_reg returns slave byte",
          i2c_read_reg(0x4D, 0x00, &value, 1) == I2C_OK && value == 25U);

    /* NACK: slave refuses its address -> AF flag -> I2C_ERR_NACK,
     * STOP generated and AF cleared so the bus stays usable. */
    mock_i2c_set_ack(false);
    stops_before = mock_i2c_stop_count();
    CHECK("i2c NACK returns I2C_ERR_NACK and recovers bus",
          i2c_write_reg(0x4D, 0x01, 0x00) == I2C_ERR_NACK &&
          (I2C1->SR1 & I2C_SR1_AF) == 0U &&
          mock_i2c_stop_count() == stops_before + 1U);
    mock_i2c_set_ack(true);
    CHECK("i2c works again after NACK",
          i2c_write_reg(0x4D, 0x01, 0x60) == I2C_OK);

    /* Dead bus: no SB ever arrives -> bounded timeout, not a hang. */
    mock_i2c_set_enabled(false);
    CHECK("i2c dead bus returns I2C_ERR_TIMEOUT",
          i2c_write_reg(0x4D, 0x01, 0x00) == I2C_ERR_TIMEOUT);
    mock_i2c_set_enabled(true);
    mock_reset_all();
    i2c_init(BOARD_I2C_SPEED_HZ);
    CHECK("i2c recovers after timeout + re-init",
          i2c_write_reg(0x4D, 0x01, 0x60) == I2C_OK);

    CHECK("i2c rejects NULL/zero-length arguments",
          i2c_write(0x4D, NULL, 1) == I2C_ERR_ARG &&
          i2c_read(0x4D, &value, 0) == I2C_ERR_ARG);
}

/* ------------------------------------------------------------------ */
static void test_spi(void)
{
    spi_config_t cfg = {0, 0, 16}; /* mode 0, APB2/16 = 5.25 MHz */
    uint8_t tx[4] = {0x9F, 0xFF, 0xFF, 0xFF};
    uint8_t rx[4] = {0, 0, 0, 0};

    mock_reset_all();
    board_gpio_init();
    spi_init(&cfg);

    CHECK("spi BR field for /16 is 3", spi_br_field(16) == 3U &&
          spi_br_field(2) == 0U && spi_br_field(256) == 7U);
    CHECK("spi CR1 master + SPE + BR + SSM/SSI, mode 0",
          (SPI1->CR1 & (SPI_CR1_MSTR | SPI_CR1_SPE | SPI_CR1_SSM |
                        SPI_CR1_SSI)) ==
              (SPI_CR1_MSTR | SPI_CR1_SPE | SPI_CR1_SSM | SPI_CR1_SSI) &&
          ((SPI1->CR1 & SPI_CR1_BR_Msk) >> SPI_CR1_BR_Pos) == 3U &&
          (SPI1->CR1 & (SPI_CR1_CPOL | SPI_CR1_CPHA)) == 0U);

    /* Mock models MISO tied to MOSI (loopback): full-duplex exchange
     * returns the byte that was sent. */
    spi_cs_assert();
    CHECK("spi CS assert drives PA4 low",
          (GPIOA->ODR & (1UL << BOARD_SPI_CS_PIN)) == 0U);
    CHECK("spi_transfer full-duplex loopback",
          spi_transfer(0xA5) == 0xA5U && spi_transfer(0x3C) == 0x3CU);
    spi_transfer_buffer(tx, rx, sizeof(tx));
    CHECK("spi_transfer_buffer loopback",
          memcmp(tx, rx, sizeof(tx)) == 0);
    spi_cs_deassert();
    CHECK("spi CS deassert drives PA4 high",
          (GPIOA->ODR & (1UL << BOARD_SPI_CS_PIN)) != 0U);

    /* Mode 3 config: CPOL + CPHA both set. */
    cfg.cpol = 1;
    cfg.cpha = 1;
    cfg.baud_div = 4;
    spi_init(&cfg);
    CHECK("spi mode 3 sets CPOL+CPHA, BR for /4 is 1",
          (SPI1->CR1 & (SPI_CR1_CPOL | SPI_CR1_CPHA)) ==
              (SPI_CR1_CPOL | SPI_CR1_CPHA) &&
          ((SPI1->CR1 & SPI_CR1_BR_Msk) >> SPI_CR1_BR_Pos) == 1U);
}

/* ------------------------------------------------------------------ */
static void test_adc(void)
{
    uint16_t raw = 0;
    uint8_t channels[3] = {0, 1, 4};
    uint16_t scan[3] = {0, 0, 0};
    int spins;

    mock_reset_all();
    adc_init();

    CHECK("adc ADON set and prescaler /4 configured",
          (ADC1->CR2 & ADC_CR2_ADON) != 0U &&
          ((ADC_COMMON->CCR & ADC_CCR_ADCPRE_Msk) >>
           ADC_CCR_ADCPRE_Pos) == 1U);
    CHECK("adc scaling: 0->0mV, 2048->1650mV, 4095->3300mV",
          adc_raw_to_mv(0, 3300) == 0U &&
          adc_raw_to_mv(2048, 3300) == 1650U &&
          adc_raw_to_mv(4095, 3300) == 3300U);
    CHECK("adc SQR3 packing for channels 0,1,4",
          adc_pack_sqr3(channels, 3) ==
              (0U | (1U << 5) | (4U << 10)));

    mock_adc_queue_result(2048);
    CHECK("adc single conversion returns queued result",
          adc_read_channel(0, &raw) == ADC_OK && raw == 2048U);

    mock_adc_queue_result(100);
    mock_adc_queue_result(2000);
    mock_adc_queue_result(4095);
    CHECK("adc scan converts channels in order",
          adc_scan_read(channels, scan, 3) == ADC_OK &&
          scan[0] == 100U && scan[1] == 2000U && scan[2] == 4095U &&
          (ADC1->SQR1 >> 20) == 2U);

    /* Interrupt completion: start, wait for EOC, service ISR body. */
    mock_adc_queue_result(1234);
    adc_start_conversion(0);
    for (spins = 0; spins < 1000000 && (ADC1->SR & ADC_SR_EOC) == 0U;
         spins++) {
        /* mock simulator completes the conversion asynchronously */
    }
    adc_irq_handler();
    CHECK("adc EOC interrupt stores latest result",
          adc_result_ready() && adc_latest_result() == 1234U &&
          !adc_result_ready());

    /* No queued result -> conversion never completes -> timeout. */
    CHECK("adc conversion timeout is bounded",
          adc_read_channel(0, &raw) == ADC_ERR_TIMEOUT);
    CHECK("adc rejects bad channel / NULL",
          adc_read_channel(16, &raw) == ADC_ERR_ARG &&
          adc_read_channel(0, NULL) == ADC_ERR_ARG);
}

/* ------------------------------------------------------------------ */
static void test_systick_and_gpio(void)
{
    uint32_t start;

    mock_reset_all();
    systick_init();
    CHECK("systick LOAD for 1ms at 168MHz is 167999",
          systick_load_for_1ms(168000000UL) == 167999U &&
          SysTick->LOAD == 167999U &&
          (SysTick->CTRL & (SYSTICK_CTRL_ENABLE | SYSTICK_CTRL_TICKINT |
                            SYSTICK_CTRL_CLKSOURCE)) ==
              (SYSTICK_CTRL_ENABLE | SYSTICK_CTRL_TICKINT |
               SYSTICK_CTRL_CLKSOURCE));
    start = systick_millis();
    systick_delay_ms(5);
    CHECK("systick delay advances millis by 5",
          systick_elapsed_ms(start) == 5U);

    board_gpio_init();
    CHECK("gpio PA2/PA3 alternate function 7 (USART2)",
          ((GPIOA->AFR[0] >> 8) & 0xFU) == 7U &&
          ((GPIOA->AFR[0] >> 12) & 0xFU) == 7U &&
          ((GPIOA->MODER >> 4) & 3U) == 2U);
    CHECK("gpio PB6/PB7 AF4 open-drain (I2C1)",
          ((GPIOB->AFR[0] >> 24) & 0xFU) == 4U &&
          ((GPIOB->AFR[0] >> 28) & 0xFU) == 4U &&
          (GPIOB->OTYPER & ((1UL << 6) | (1UL << 7))) ==
              ((1UL << 6) | (1UL << 7)));
    CHECK("gpio PA5/PA6/PA7 AF5 (SPI1), PA0 analogue (ADC)",
          ((GPIOA->AFR[0] >> 20) & 0xFU) == 5U &&
          ((GPIOA->AFR[0] >> 24) & 0xFU) == 5U &&
          ((GPIOA->AFR[0] >> 28) & 0xFU) == 5U &&
          (GPIOA->MODER & 3U) == 3U);
}

/* ------------------------------------------------------------------ */
static void test_sensor_hub(void)
{
    sensor_reading_t reading;
    char line[96];
    size_t len;
    char drained[96];
    size_t n = 0;

    CHECK("temp decode: 25C and -5C (0xFB)",
          sensor_hub_decode_temp_c(25) == 25 &&
          sensor_hub_decode_temp_c(0xFB) == -5);

    mock_reset_all();
    sensor_hub_init();

    /* Queue one acquisition: temp 25 C, ADC mid-scale.
     * SPI ID comes back 0xFF in the loopback mock (dummy byte). */
    mock_i2c_queue_rx(25);
    mock_adc_queue_result(2048);
    CHECK("sensor hub acquire reads I2C + SPI + ADC",
          sensor_hub_acquire(&reading) == SENSOR_HUB_OK &&
          reading.temperature_c == 25 &&
          reading.spi_device_id == 0xFFU &&
          reading.adc_raw == 2048U && reading.adc_mv == 1650U &&
          reading.sequence == 1U);

    len = sensor_hub_format_report(&reading, line, sizeof(line));
    CHECK("sensor hub report format",
          len > 0U && strstr(line, "[0001]") != NULL &&
          strstr(line, "T=25C") != NULL &&
          strstr(line, "SPI_ID=0xFF") != NULL &&
          strstr(line, "ADC=2048 (1650mV)") != NULL);

    /* Full cycle: acquire + report queued on UART, drained via ISR. */
    mock_i2c_queue_rx((uint8_t)-5); /* 0xFB */
    mock_adc_queue_result(4095);
    CHECK("sensor hub poll-and-report queues UART line",
          sensor_hub_poll_and_report() == SENSOR_HUB_OK &&
          uart_tx_pending() > 0U);
    while (uart_tx_pending() > 0U && n < sizeof(drained) - 1U) {
        uart_irq_handler();
        drained[n++] = (char)(USART2->DR & 0xFFU);
    }
    drained[n] = '\0';
    printf("      report line: %s", drained);
    CHECK("sensor hub UART line carries negative temp + full-scale ADC",
          strstr(drained, "T=-5C") != NULL &&
          strstr(drained, "ADC=4095 (3300mV)") != NULL &&
          strstr(drained, "[0002]") != NULL);

    /* I2C sensor NACKing must surface as an error, not stale data. */
    mock_i2c_set_ack(false);
    CHECK("sensor hub reports I2C failure",
          sensor_hub_acquire(&reading) == SENSOR_HUB_ERR_I2C);
    mock_i2c_set_ack(true);
}

/* ------------------------------------------------------------------ */
int main(void)
{
    printf("=== Multi-protocol sensor hub: host simulation tests ===\n");
    mock_init();

    test_ring_buffer();
    test_uart();
    test_i2c();
    test_spi();
    test_adc();
    test_systick_and_gpio();
    test_sensor_hub();

    mock_deinit();
    printf("=== %d/%d tests passed ===\n",
           tests_run - tests_failed, tests_run);
    return (tests_failed == 0) ? 0 : 1;
}
