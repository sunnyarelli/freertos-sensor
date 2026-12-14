/* ST Nucleo-F401RE (STM32F401RE, Cortex-M4F). Runs from the 16 MHz internal oscillator (HSI),
 * so no clock set-up is needed. Register access only, no vendor HAL.
 *   USART2  PA2 TX / PA3 RX (AF7)  115200 8N1, to the ST-LINK virtual COM port
 *   LD2     PA5                    user LED (shares the Arduino D13 pin)
 *   ADC1    PA0 = A0, channel 0    sensor input, 0-3.3 V
 *   TIM2    IRQ 28                 sample tick
 */
#include <stdint.h>

#include "FreeRTOS.h"

#include "app.h"
#include "bsp.h"

#define REG(addr)        (*(volatile uint32_t *)(addr))

#define RCC_AHB1ENR      REG(0x40023830u)
#define RCC_APB1ENR      REG(0x40023840u)
#define RCC_APB2ENR      REG(0x40023844u)

#define GPIOA_MODER      REG(0x40020000u)
#define GPIOA_BSRR       REG(0x40020018u)
#define GPIOA_AFRL       REG(0x40020020u)

#define USART2_SR        REG(0x40004400u)
#define USART2_DR        REG(0x40004404u)
#define USART2_BRR       REG(0x40004408u)
#define USART2_CR1       REG(0x4000440Cu)
#define USART_SR_TXE       (1u << 7)
#define USART_SR_TC        (1u << 6)

#define TIM2_CR1         REG(0x40000000u)
#define TIM2_DIER        REG(0x4000000Cu)
#define TIM2_SR          REG(0x40000010u)
#define TIM2_PSC         REG(0x40000028u)
#define TIM2_ARR         REG(0x4000002Cu)
#define TIM2_IRQn        28u

#define ADC1_SR          REG(0x40012000u)
#define ADC1_CR2         REG(0x40012008u)
#define ADC1_SMPR2       REG(0x40012010u)
#define ADC1_SQR1        REG(0x4001202Cu)
#define ADC1_SQR3        REG(0x40012034u)
#define ADC1_DR          REG(0x4001204Cu)
#define ADC_SR_EOC         (1u << 1)

#define NVIC_ISER0       REG(0xE000E100u)
#define NVIC_IPR(n)      (*(volatile uint8_t *)(0xE000E400u + (n)))

#define UART_BAUD        115200u

static void pin_mode(uint32_t pin, uint32_t mode)          /* 0 in, 1 out, 2 alternate, 3 analog */
{
    GPIOA_MODER = (GPIOA_MODER & ~(3u << (2 * pin))) | (mode << (2 * pin));
}

void bsp_init(void)
{
    RCC_AHB1ENR |= 1u << 0;                                 /* GPIOA */
    RCC_APB1ENR |= (1u << 17) | (1u << 0);                  /* USART2, TIM2 */
    RCC_APB2ENR |= 1u << 8;                                 /* ADC1 */
    (void)RCC_APB2ENR;                                      /* let the clocks settle */

    pin_mode(5, 1);                                         /* LD2 */
    pin_mode(2, 2);                                         /* USART2 TX */
    pin_mode(3, 2);                                         /* USART2 RX */
    GPIOA_AFRL = (GPIOA_AFRL & ~(0xFFu << 8)) | (7u << 8) | (7u << 12);
    USART2_BRR = (BOARD_CPU_CLOCK_HZ + UART_BAUD / 2) / UART_BAUD;   /* 16x oversampling */
    USART2_CR1 = (1u << 13) | (1u << 3);                    /* UE, TE */

    pin_mode(0, 3);                                         /* PA0 analog */
    ADC1_SMPR2 = 7u;                                        /* channel 0: 480-cycle sampling */
    ADC1_SQR1 = 0;                                          /* one conversion */
    ADC1_SQR3 = 0;                                          /* channel 0 */
    ADC1_CR2 = 1u;                                          /* ADON */
}

const char *bsp_board_name(void) { return "Nucleo-F401RE (Cortex-M4F)"; }

void bsp_uart_write(const char *s, size_t n)
{
    while (n--) {
        while (!(USART2_SR & USART_SR_TXE)) { }
        USART2_DR = (uint8_t)*s++;
    }
    while (!(USART2_SR & USART_SR_TC)) { }
}

void bsp_led_set(bool on)
{
    GPIOA_BSRR = on ? (1u << 5) : (1u << (5 + 16));
}

int32_t bsp_read_sensor_mv(void)
{
    ADC1_CR2 |= 1u << 30;                                   /* SWSTART */
    while (!(ADC1_SR & ADC_SR_EOC)) { }
    return (int32_t)((ADC1_DR & 0xFFFu) * 3300u / 4095u);
}

void TIM2_IRQHandler(void)
{
    TIM2_SR = 0;                                            /* clear the update flag */
    app_sample_tick_from_isr();
}

void bsp_start_sample_tick(uint32_t hz)
{
    TIM2_PSC = BOARD_CPU_CLOCK_HZ / 10000u - 1u;            /* 10 kHz count */
    TIM2_ARR = 10000u / hz - 1u;
    TIM2_DIER = 1u;                                         /* update interrupt */
    NVIC_IPR(TIM2_IRQn) = (uint8_t)(APP_SAMPLE_IRQ_PRIO << (8 - BOARD_PRIO_BITS));
    NVIC_ISER0 = 1u << TIM2_IRQn;
    TIM2_CR1 = 1u;                                          /* CEN */
}

void bsp_exit(int code)
{
    (void)code;                                             /* nothing to exit to on a board */
}
