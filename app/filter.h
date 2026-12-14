/* Signal processing for the sensor pipeline: moving average, running min/max and a threshold
 * alarm with hysteresis. Plain C with no RTOS calls, so it is unit-tested on the host. */
#ifndef FILTER_H
#define FILTER_H

#include <stdbool.h>
#include <stdint.h>

#define FILTER_WINDOW 8u

typedef struct {
    int32_t  buf[FILTER_WINDOW];
    uint32_t fill;     /* samples in buf, up to FILTER_WINDOW */
    uint32_t next;     /* slot for the next sample */
    int32_t  sum;
    int32_t  min, max; /* over all samples since stats_init */
    uint32_t count;
} stats_t;

void    stats_init(stats_t *s);
/* Adds a sample and returns the moving average over the last FILTER_WINDOW samples
 * (fewer while the window fills), rounded to the nearest integer. */
int32_t stats_add(stats_t *s, int32_t sample);

typedef struct {
    int32_t high;      /* alarm turns on at or above this value */
    int32_t low;       /* and off again at or below this value (low < high) */
    bool    active;
} alarm_t;

void alarm_init(alarm_t *a, int32_t high, int32_t low);
/* Updates the alarm with a new value. Returns true if the state changed. */
bool alarm_update(alarm_t *a, int32_t value);

#endif
