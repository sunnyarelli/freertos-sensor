#include <stdint.h>

extern uint32_t _estack;
void Reset_Handler(void), NMI_Handler(void), HardFault_Handler(void), MemManage_Handler(void),
     BusFault_Handler(void), UsageFault_Handler(void), Default_Handler(void), TIMER0_Handler(void);
void vPortSVCHandler(void), xPortPendSVHandler(void), xPortSysTickHandler(void);

typedef void (*vector_t)(void);

__attribute__((section(".isr_vector"), used))
const vector_t vectors[16 + 32] = {
    (vector_t)&_estack, Reset_Handler, NMI_Handler, HardFault_Handler,
    MemManage_Handler, BusFault_Handler, UsageFault_Handler, 0, 0, 0, 0,
    vPortSVCHandler, Default_Handler, 0, xPortPendSVHandler, xPortSysTickHandler,
    /* IRQ 0-7: UARTs and others */
    Default_Handler, Default_Handler, Default_Handler, Default_Handler,
    Default_Handler, Default_Handler, Default_Handler, Default_Handler,
    TIMER0_Handler,                                   /* IRQ 8: TIMER0 */
    [16 + 9 ... 16 + 31] = Default_Handler,
};
