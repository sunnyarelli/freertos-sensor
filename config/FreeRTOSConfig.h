/* FreeRTOS configuration shared by all boards. Board-specific values come from the Makefile:
 *   BOARD_CPU_CLOCK_HZ  core clock (ARM boards)
 *   BOARD_PRIO_BITS     NVIC priority bits implemented (ARM boards)
 *   BOARD_POSIX         defined for the host build (FreeRTOS POSIX port)
 */
#ifndef FREERTOS_CONFIG_H
#define FREERTOS_CONFIG_H

#define configUSE_PREEMPTION                    1
#define configUSE_TIME_SLICING                  1
#define configTICK_RATE_HZ                      1000
#define configMAX_PRIORITIES                    6
#define configMAX_TASK_NAME_LEN                 12
#define configTICK_TYPE_WIDTH_IN_BITS           TICK_TYPE_WIDTH_32_BITS
#define configIDLE_SHOULD_YIELD                 1
#define configUSE_TASK_NOTIFICATIONS            1
#define configUSE_MUTEXES                       1
#define configUSE_RECURSIVE_MUTEXES             0
#define configUSE_COUNTING_SEMAPHORES           0
#define configQUEUE_REGISTRY_SIZE               0
#define configUSE_IDLE_HOOK                     0
#define configUSE_TICK_HOOK                     0
#define configUSE_MALLOC_FAILED_HOOK            1
#define configSUPPORT_DYNAMIC_ALLOCATION        1
#define configSUPPORT_STATIC_ALLOCATION         0
#define configUSE_TRACE_FACILITY                0
#define configGENERATE_RUN_TIME_STATS           0

/* Software timers (the watchdog, and the sample tick on the host) */
#define configUSE_TIMERS                        1
#define configTIMER_TASK_PRIORITY               (configMAX_PRIORITIES - 1)
#define configTIMER_QUEUE_LENGTH                8
#define configTIMER_TASK_STACK_DEPTH            (configMINIMAL_STACK_SIZE * 3)

#define INCLUDE_vTaskDelay                      1
#define INCLUDE_xTaskDelayUntil                 1
#define INCLUDE_vTaskSuspend                    1
#define INCLUDE_uxTaskGetStackHighWaterMark     1
#define INCLUDE_xTaskGetSchedulerState          1

void vAssertCalled(const char *file, int line);
#define configASSERT(x) do { if (!(x)) vAssertCalled(__FILE__, __LINE__); } while (0)

#ifdef BOARD_POSIX
/* ---------------------------------------------------------------- host (POSIX port) */
#define configCPU_CLOCK_HZ                      1000000UL   /* not used by the POSIX port */
/* Tasks run on pthreads, whose stacks come from the FreeRTOS heap and must be at least
 * PTHREAD_STACK_MIN, so every task gets at least 64 KiB on the host. */
#define configMINIMAL_STACK_SIZE                (65536 / sizeof(StackType_t))
#define configTOTAL_HEAP_SIZE                   ((size_t)(2 * 1024 * 1024))
#define configCHECK_FOR_STACK_OVERFLOW          0
#define APP_STACK_WORDS(n)                      ((n) < configMINIMAL_STACK_SIZE ? configMINIMAL_STACK_SIZE : (n))
#else
/* ---------------------------------------------------------------- ARM Cortex-M */
#define configCPU_CLOCK_HZ                      BOARD_CPU_CLOCK_HZ
#define configMINIMAL_STACK_SIZE                128
#define configTOTAL_HEAP_SIZE                   ((size_t)(20 * 1024))
#define configCHECK_FOR_STACK_OVERFLOW          2
#define APP_STACK_WORDS(n)                      (n)

/* Interrupt priorities: 0 is the most urgent. The kernel runs at the lowest priority; interrupts
 * that call FromISR functions must be at APP_SYSCALL_PRIO or lower urgency (higher number). */
#define APP_LOWEST_PRIO                         ((1 << BOARD_PRIO_BITS) - 1)
#define APP_SYSCALL_PRIO                        5
#define APP_SAMPLE_IRQ_PRIO                     6
#define configKERNEL_INTERRUPT_PRIORITY         (APP_LOWEST_PRIO << (8 - BOARD_PRIO_BITS))
#define configMAX_SYSCALL_INTERRUPT_PRIORITY    (APP_SYSCALL_PRIO << (8 - BOARD_PRIO_BITS))
#endif

#endif
