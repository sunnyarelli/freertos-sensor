#ifndef APP_H
#define APP_H

#include <stdint.h>

#define APP_SAMPLE_HZ      10u
#define APP_ALARM_HIGH_MV  2500
#define APP_ALARM_LOW_MV   2000

/* Self-test length in seconds; 0 runs forever. Set per board in the Makefile. */
#ifndef APP_SELFTEST_SECONDS
#define APP_SELFTEST_SECONDS 0
#endif

void app_start(void);                    /* create tasks, queue, timers; call before the scheduler */
void app_sample_tick_from_isr(void);     /* from the sample timer interrupt */
void app_sample_tick(void);              /* same, from task context (host build) */
void app_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

#endif
