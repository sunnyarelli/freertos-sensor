/* Board support interface. Each folder under boards/ implements it for one target. */
#ifndef BSP_H
#define BSP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

void        bsp_init(void);
const char *bsp_board_name(void);
void        bsp_uart_write(const char *s, size_t n);   /* blocking, polled */
void        bsp_led_set(bool on);
int32_t     bsp_read_sensor_mv(void);                   /* sensor input in millivolts */
/* Start a periodic sample tick at `hz`. On hardware targets it calls app_sample_tick_from_isr()
 * from a timer interrupt; on the host it calls app_sample_tick() from a software timer. */
void        bsp_start_sample_tick(uint32_t hz);
/* End of a self-test run: exit the emulator or host process with `code`. On real hardware it
 * only stops (the scheduler keeps the LED and logs alive until reset). */
void        bsp_exit(int code);

#endif
