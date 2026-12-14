#include "filter.h"

void stats_init(stats_t *s)
{
    for (uint32_t i = 0; i < FILTER_WINDOW; i++)
        s->buf[i] = 0;
    s->fill = s->next = s->count = 0;
    s->sum = 0;
    s->min = INT32_MAX;
    s->max = INT32_MIN;
}

int32_t stats_add(stats_t *s, int32_t sample)
{
    if (s->fill == FILTER_WINDOW)
        s->sum -= s->buf[s->next];           /* drop the oldest sample */
    else
        s->fill++;
    s->buf[s->next] = sample;
    s->sum += sample;
    s->next = (s->next + 1) % FILTER_WINDOW;

    s->count++;
    if (sample < s->min) s->min = sample;
    if (sample > s->max) s->max = sample;

    int32_t n = (int32_t)s->fill;
    int32_t half = n / 2;
    return (s->sum >= 0 ? s->sum + half : s->sum - half) / n;
}

void alarm_init(alarm_t *a, int32_t high, int32_t low)
{
    a->high = high;
    a->low = low;
    a->active = false;
}

bool alarm_update(alarm_t *a, int32_t value)
{
    bool was = a->active;
    if (!a->active && value >= a->high)
        a->active = true;
    else if (a->active && value <= a->low)
        a->active = false;
    return a->active != was;
}
