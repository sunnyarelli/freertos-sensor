/* Sensor pipeline on FreeRTOS.
 *
 *   sample timer IRQ --notify--> sampler --queue--> processor --event group--> led
 *                                                       |                      |
 *                                                    stats ---> reporter (UART, mutex)
 *   watchdog (software timer) checks that the sampler and processor keep running.
 */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "FreeRTOS.h"
#include "event_groups.h"
#include "queue.h"
#include "semphr.h"
#include "task.h"
#include "timers.h"

#include "app.h"
#include "bsp.h"
#include "filter.h"

#define EV_ALARM        (1u << 0)
#define QUEUE_LEN       16u
#define WATCHDOG_MS     2000u
#define REPORT_MS       1000u

#define PRIO_SAMPLER    (tskIDLE_PRIORITY + 4)
#define PRIO_PROCESSOR  (tskIDLE_PRIORITY + 3)
#define PRIO_REPORTER   (tskIDLE_PRIORITY + 2)
#define PRIO_LED        (tskIDLE_PRIORITY + 1)

typedef struct {
    uint32_t seq;
    int32_t  mv;
} sample_t;

static TaskHandle_t      sampler_task;
static QueueHandle_t     sample_queue;
static SemaphoreHandle_t log_mutex;
static SemaphoreHandle_t stats_mutex;
static EventGroupHandle_t events;

/* Shared statistics, written by the processor and read by the reporter under stats_mutex. */
static struct {
    stats_t  stats;
    int32_t  average;
    uint32_t alarms_on, alarms_off;
} shared;

static volatile uint32_t samples_taken, samples_processed, queue_overruns, watchdog_stalls;

/* ------------------------------------------------------------------ logging */

void app_log(const char *fmt, ...)
{
    char line[128];
    TickType_t now = xTaskGetTickCount();
    int n = snprintf(line, sizeof line, "[%6lu ms] ", (unsigned long)(now * portTICK_PERIOD_MS));
    va_list ap;
    va_start(ap, fmt);
    n += vsnprintf(line + n, sizeof line - (size_t)n - 2, fmt, ap);
    va_end(ap);
    if (n > (int)sizeof line - 3)          /* truncated: keep the text, drop its terminator */
        n = (int)sizeof line - 3;
    line[n++] = '\r';
    line[n++] = '\n';

    xSemaphoreTake(log_mutex, portMAX_DELAY);
    bsp_uart_write(line, (size_t)n);
    xSemaphoreGive(log_mutex);
}

static void log_raw(const char *s)               /* for fault hooks: no RTOS calls */
{
    bsp_uart_write(s, strlen(s));
}

/* ------------------------------------------------------------------ sample tick */

void app_sample_tick_from_isr(void)
{
    BaseType_t woken = pdFALSE;
    vTaskNotifyGiveFromISR(sampler_task, &woken);
    portYIELD_FROM_ISR(woken);
}

void app_sample_tick(void)
{
    xTaskNotifyGive(sampler_task);
}

/* ------------------------------------------------------------------ tasks */

static void sampler(void *arg)
{
    (void)arg;
    sample_t s = {0, 0};
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);     /* one tick, even if several were missed */
        s.mv = bsp_read_sensor_mv();
        s.seq++;
        samples_taken++;
        if (xQueueSend(sample_queue, &s, 0) != pdPASS)
            queue_overruns++;
    }
}

static void processor(void *arg)
{
    (void)arg;
    alarm_t alarm;
    alarm_init(&alarm, APP_ALARM_HIGH_MV, APP_ALARM_LOW_MV);
    sample_t s;
    for (;;) {
        xQueueReceive(sample_queue, &s, portMAX_DELAY);

        xSemaphoreTake(stats_mutex, portMAX_DELAY);
        int32_t avg = stats_add(&shared.stats, s.mv);
        shared.average = avg;
        xSemaphoreGive(stats_mutex);

        if (alarm_update(&alarm, avg)) {
            if (alarm.active) {
                xEventGroupSetBits(events, EV_ALARM);
                shared.alarms_on++;
                app_log("ALARM on   average %ld mV >= %d mV", (long)avg, APP_ALARM_HIGH_MV);
            } else {
                xEventGroupClearBits(events, EV_ALARM);
                shared.alarms_off++;
                app_log("ALARM off  average %ld mV <= %d mV", (long)avg, APP_ALARM_LOW_MV);
            }
        }
        samples_processed++;
    }
}

static void reporter(void *arg)
{
    (void)arg;
    TickType_t last = xTaskGetTickCount();
    for (;;) {
        vTaskDelayUntil(&last, pdMS_TO_TICKS(REPORT_MS));
        xSemaphoreTake(stats_mutex, portMAX_DELAY);
        uint32_t n = shared.stats.count;
        int32_t avg = shared.average, lo = shared.stats.min, hi = shared.stats.max;
        xSemaphoreGive(stats_mutex);
        app_log("samples %lu  avg %ld mV  min %ld  max %ld  alarm %s  overruns %lu  heap free %lu",
                (unsigned long)n, (long)avg, (long)(n ? lo : 0), (long)(n ? hi : 0),
                (xEventGroupGetBits(events) & EV_ALARM) ? "ON" : "off",
                (unsigned long)queue_overruns, (unsigned long)xPortGetFreeHeapSize());
    }
}

static void led(void *arg)
{
    (void)arg;
    bool on = false;
    for (;;) {
        on = !on;
        bsp_led_set(on);
        bool alarm = (xEventGroupGetBits(events) & EV_ALARM) != 0;
        vTaskDelay(pdMS_TO_TICKS(alarm ? 100 : 500));   /* fast blink while the alarm is on */
    }
}

static void watchdog(TimerHandle_t t)
{
    (void)t;
    static uint32_t last_taken, last_processed;
    if (samples_taken == last_taken || samples_processed == last_processed) {
        watchdog_stalls++;
        app_log("WATCHDOG: pipeline stalled (taken %lu, processed %lu)",
                (unsigned long)samples_taken, (unsigned long)samples_processed);
    }
    last_taken = samples_taken;
    last_processed = samples_processed;
}

#if APP_SELFTEST_SECONDS > 0
/* Runs the pipeline for APP_SELFTEST_SECONDS, checks it, prints PASS or FAIL and exits. */
static void selftest(void *arg)
{
    (void)arg;
    vTaskDelay(pdMS_TO_TICKS(APP_SELFTEST_SECONDS * 1000u));
    const uint32_t expected = APP_SELFTEST_SECONDS * APP_SAMPLE_HZ;
    int ok = 1;
#define CHECK(cond, what) do { if (!(cond)) { ok = 0; app_log("selftest FAIL: %s", what); } } while (0)
    CHECK(samples_taken >= expected * 9 / 10, "too few samples");
    CHECK(samples_processed + 1 >= samples_taken, "processor fell behind");
    CHECK(queue_overruns == 0, "queue overruns");
    CHECK(watchdog_stalls == 0, "watchdog reported a stall");
    CHECK(shared.alarms_on >= 1 && shared.alarms_off >= 1, "alarm did not turn on and off");
    app_log("selftest %s: %lu samples, %lu alarms on, %lu off, min stack left %lu words",
            ok ? "PASS" : "FAIL", (unsigned long)samples_taken, (unsigned long)shared.alarms_on,
            (unsigned long)shared.alarms_off, (unsigned long)uxTaskGetStackHighWaterMark(sampler_task));
    bsp_exit(ok ? 0 : 1);
    vTaskSuspend(NULL);
}
#endif

/* ------------------------------------------------------------------ start-up */

static void must(BaseType_t ok, const char *what)
{
    if (ok != pdPASS) {
        log_raw("start-up failed: ");
        log_raw(what);
        log_raw("\r\n");
        bsp_exit(3);
        for (;;) { }
    }
}

void app_start(void)
{
    stats_init(&shared.stats);
    log_mutex = xSemaphoreCreateMutex();
    stats_mutex = xSemaphoreCreateMutex();
    events = xEventGroupCreate();
    sample_queue = xQueueCreate(QUEUE_LEN, sizeof(sample_t));
    must(log_mutex && stats_mutex && events && sample_queue ? pdPASS : pdFAIL, "kernel objects");

    must(xTaskCreate(sampler, "sampler", APP_STACK_WORDS(256), NULL, PRIO_SAMPLER, &sampler_task), "sampler");
    must(xTaskCreate(processor, "processor", APP_STACK_WORDS(384), NULL, PRIO_PROCESSOR, NULL), "processor");
    must(xTaskCreate(reporter, "reporter", APP_STACK_WORDS(512), NULL, PRIO_REPORTER, NULL), "reporter");
    must(xTaskCreate(led, "led", APP_STACK_WORDS(192), NULL, PRIO_LED, NULL), "led");
#if APP_SELFTEST_SECONDS > 0
    must(xTaskCreate(selftest, "selftest", APP_STACK_WORDS(512), NULL, PRIO_REPORTER, NULL), "selftest");
#endif
    TimerHandle_t wd = xTimerCreate("watchdog", pdMS_TO_TICKS(WATCHDOG_MS), pdTRUE, NULL, watchdog);
    must(wd && xTimerStart(wd, 0) == pdPASS ? pdPASS : pdFAIL, "watchdog timer");

    bsp_start_sample_tick(APP_SAMPLE_HZ);

    char banner[96];
    snprintf(banner, sizeof banner, "\r\nfreertos-sensor-pipeline on %s, FreeRTOS %s\r\n",
             bsp_board_name(), tskKERNEL_VERSION_NUMBER);
    log_raw(banner);
}

/* ------------------------------------------------------------------ fault hooks */

void vApplicationStackOverflowHook(TaskHandle_t task, char *name)
{
    (void)task;
    log_raw("FATAL: stack overflow in task ");
    log_raw(name);
    log_raw("\r\n");
    bsp_exit(2);
    for (;;) { }
}

void vApplicationMallocFailedHook(void)
{
    log_raw("FATAL: out of heap\r\n");
    bsp_exit(2);
    for (;;) { }
}

void vAssertCalled(const char *file, int line)
{
    char msg[96];
    snprintf(msg, sizeof msg, "FATAL: assert at %s:%d\r\n", file, line);
    log_raw(msg);
    bsp_exit(2);
    for (;;) { }
}
