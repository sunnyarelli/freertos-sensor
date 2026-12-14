/* Minimal Cortex-M start-up shared by the ARM boards: copy .data, clear .bss, enable the FPU
 * on Cortex-M4F, call main. The vector table is in each board's vectors.c. */
#include <stdint.h>
#include <string.h>

#include "bsp.h"

extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss;
int main(void);

void Reset_Handler(void)
{
    memcpy(&_sdata, &_sidata, (size_t)((char *)&_edata - (char *)&_sdata));
    memset(&_sbss, 0, (size_t)((char *)&_ebss - (char *)&_sbss));
#if defined(__ARM_FP)
    *(volatile uint32_t *)0xE000ED88u |= 0xFu << 20;    /* CPACR: full access to CP10, CP11 */
    __asm__ volatile("dsb\n isb");
#endif
    main();
    for (;;) { }
}

static void fault(const char *what)
{
    bsp_uart_write("\r\nFATAL: ", 9);
    bsp_uart_write(what, strlen(what));
    bsp_uart_write("\r\n", 2);
    bsp_exit(5);
}

void Default_Handler(void)   { fault("unexpected interrupt"); }
void NMI_Handler(void)       { fault("NMI"); }
void HardFault_Handler(void) { fault("HardFault"); }
void MemManage_Handler(void) { fault("MemManage fault"); }
void BusFault_Handler(void)  { fault("BusFault"); }
void UsageFault_Handler(void){ fault("UsageFault"); }
