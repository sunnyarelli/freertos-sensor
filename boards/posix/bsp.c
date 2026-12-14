/* Host build on the FreeRTOS POSIX port (Linux or WSL): the same application and kernel, with
 * the console on stdout, a simulated sensor and a software timer as the sample tick. */
#include <stdio.h>
#include <unistd.h>

#include "FreeRTOS.h"
#include "timers.h"

#include "app.h"
#include "bsp.h"
#include "sim_sensor.h"

void bsp_init(void) { setvbuf(stdout, NULL, _IONBF, 0); }

const char *bsp_board_name(void) { return "host (FreeRTOS POSIX port)"; }

void bsp_uart_write(const char *s, size_t n)
{
    fwrite(s, 1, n, stdout);
}

void bsp_led_set(bool on) { (void)on; }

int32_t bsp_read_sensor_mv(void)
{
    static uint32_t n;
    return sim_sensor_mv(n++);
}

static void tick(TimerHandle_t t)
{
    (void)t;
    app_sample_tick();
}

void bsp_start_sample_tick(uint32_t hz)
{
    TimerHandle_t t = xTimerCreate("sample", pdMS_TO_TICKS(1000u / hz), pdTRUE, NULL, tick);
    configASSERT(t != NULL && xTimerStart(t, 0) == pdPASS);
}

void bsp_exit(int code)
{
    fflush(stdout);
    _exit(code);
}
