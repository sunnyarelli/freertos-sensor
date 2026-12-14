/* Arm MPS2 with the AN385 FPGA image (Cortex-M3, 25 MHz), as emulated by QEMU (-M mps2-an385).
 *   UART0 (CMSDK)   0x40004000   console
 *   TIMER0 (CMSDK)  0x40000000   sample tick, IRQ 8
 *   FPGA IO LEDs    0x40028000   LED register
 * There is no analog input, so the sensor is simulated. */
#include <stdint.h>

#include "FreeRTOS.h"

#include "app.h"
#include "bsp.h"
#include "sim_sensor.h"

#define REG(addr)        (*(volatile uint32_t *)(addr))

#define UART0_DATA       REG(0x40004000u)
#define UART0_STATE      REG(0x40004004u)
#define UART0_CTRL       REG(0x40004008u)
#define UART0_BAUDDIV    REG(0x40004010u)
#define UART_STATE_TXFULL  (1u << 0)
#define UART_CTRL_TXEN     (1u << 0)

#define TIMER0_CTRL      REG(0x40000000u)
#define TIMER0_RELOAD    REG(0x40000008u)
#define TIMER0_INTCLEAR  REG(0x4000000Cu)
#define TIMER_CTRL_EN      (1u << 0)
#define TIMER_CTRL_IRQEN   (1u << 3)
#define TIMER0_IRQn      8u

#define FPGAIO_LED       REG(0x40028000u)

#define NVIC_ISER0       REG(0xE000E100u)
#define NVIC_IPR(n)      (*(volatile uint8_t *)(0xE000E400u + (n)))

void bsp_init(void)
{
    UART0_BAUDDIV = 16;                          /* any value >= 16; QEMU ignores the rate */
    UART0_CTRL = UART_CTRL_TXEN;
}

const char *bsp_board_name(void) { return "MPS2-AN385 (Cortex-M3, QEMU)"; }

void bsp_uart_write(const char *s, size_t n)
{
    while (n--) {
        while (UART0_STATE & UART_STATE_TXFULL) { }
        UART0_DATA = (uint8_t)*s++;
    }
}

void bsp_led_set(bool on)
{
    FPGAIO_LED = on ? 1u : 0u;
}

int32_t bsp_read_sensor_mv(void)
{
    static uint32_t n;
    return sim_sensor_mv(n++);
}

void TIMER0_Handler(void)
{
    TIMER0_INTCLEAR = 1;
    app_sample_tick_from_isr();
}

void bsp_start_sample_tick(uint32_t hz)
{
    TIMER0_RELOAD = BOARD_CPU_CLOCK_HZ / hz - 1u;
    NVIC_IPR(TIMER0_IRQn) = (uint8_t)(APP_SAMPLE_IRQ_PRIO << (8 - BOARD_PRIO_BITS));
    NVIC_ISER0 = 1u << TIMER0_IRQn;
    TIMER0_CTRL = TIMER_CTRL_EN | TIMER_CTRL_IRQEN;
}

/* Semihosting SYS_EXIT, so QEMU (run with -semihosting) exits with status 0 or 1. Without
 * semihosting the BKPT faults, which also stops the program. */
void bsp_exit(int code)
{
    register uint32_t op __asm__("r0") = 0x18u;                         /* SYS_EXIT */
    register uint32_t reason __asm__("r1") = code == 0 ? 0x20026u : 0x20024u;
    __asm__ volatile("bkpt 0xab" : : "r"(op), "r"(reason) : "memory");
    for (;;) { }
}
