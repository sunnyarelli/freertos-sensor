#include <stdint.h>

extern uint32_t _estack;
void Reset_Handler(void), NMI_Handler(void), HardFault_Handler(void), MemManage_Handler(void),
     BusFault_Handler(void), UsageFault_Handler(void), Default_Handler(void), TIM2_IRQHandler(void);
void vPortSVCHandler(void), xPortPendSVHandler(void), xPortSysTickHandler(void);

typedef void (*vector_t)(void);

/* Up to IRQ 28 (TIM2); the STM32F401 has more, all unused here. */
__attribute__((section(".isr_vector"), used))
const vector_t vectors[16 + 29] = {
    (vector_t)&_estack, Reset_Handler, NMI_Handler, HardFault_Handler,
    MemManage_Handler, BusFault_Handler, UsageFault_Handler, 0, 0, 0, 0,
    vPortSVCHandler, Default_Handler, 0, xPortPendSVHandler, xPortSysTickHandler,
    [16 ... 16 + 27] = Default_Handler,
    [16 + 28] = TIM2_IRQHandler,
};
