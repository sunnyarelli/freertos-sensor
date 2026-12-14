/* Host unit tests for app/filter.c and app/sim_sensor.c (no RTOS needed).
 *   make test */
#include <stdio.h>

#include "filter.h"
#include "sim_sensor.h"

static int failures;

#define CHECK_EQ(got, want) do { long g_ = (long)(got), w_ = (long)(want);                        \
    if (g_ != w_) { failures++; printf("FAIL %s:%d: %s = %ld, want %ld\n", __FILE__, __LINE__, #got, g_, w_); } \
} while (0)

static void test_average_while_filling_and_full(void)
{
    stats_t s;
    stats_init(&s);
    CHECK_EQ(stats_add(&s, 10), 10);
    CHECK_EQ(stats_add(&s, 20), 15);
    CHECK_EQ(stats_add(&s, 30), 20);
    for (int i = 0; i < 20; i++)
        stats_add(&s, 100);
    CHECK_EQ(stats_add(&s, 100), 100);              /* only the last FILTER_WINDOW samples count */
    CHECK_EQ(s.fill, FILTER_WINDOW);
    CHECK_EQ(s.count, 24);
    CHECK_EQ(s.min, 10);
    CHECK_EQ(s.max, 100);
}

static void test_average_rounds_to_nearest(void)
{
    stats_t s;
    stats_init(&s);
    stats_add(&s, 1);
    CHECK_EQ(stats_add(&s, 2), 2);                  /* 1.5 rounds up */
    stats_init(&s);
    stats_add(&s, -1);
    CHECK_EQ(stats_add(&s, -2), -2);                /* -1.5 rounds away from zero */
    stats_init(&s);
    stats_add(&s, 0);
    stats_add(&s, 0);
    CHECK_EQ(stats_add(&s, 1), 0);                  /* 0.33 rounds down */
}

static void test_window_drops_the_oldest_sample(void)
{
    stats_t s;
    stats_init(&s);
    for (int i = 0; i < (int)FILTER_WINDOW; i++)
        stats_add(&s, 0);
    CHECK_EQ(stats_add(&s, 800), 800 / (int)FILTER_WINDOW);
    for (int i = 1; i < (int)FILTER_WINDOW; i++)
        stats_add(&s, 0);
    CHECK_EQ(stats_add(&s, 0), 0);                  /* the 800 has left the window */
    CHECK_EQ(s.max, 800);                           /* but stays the running maximum */
}

static void test_alarm_hysteresis(void)
{
    alarm_t a;
    alarm_init(&a, 2500, 2000);
    CHECK_EQ(alarm_update(&a, 2499), 0);
    CHECK_EQ(a.active, 0);
    CHECK_EQ(alarm_update(&a, 2500), 1);            /* turns on at the high threshold */
    CHECK_EQ(a.active, 1);
    CHECK_EQ(alarm_update(&a, 3000), 0);            /* no change while on */
    CHECK_EQ(alarm_update(&a, 2001), 0);            /* stays on inside the band */
    CHECK_EQ(a.active, 1);
    CHECK_EQ(alarm_update(&a, 2000), 1);            /* turns off at the low threshold */
    CHECK_EQ(a.active, 0);
    CHECK_EQ(alarm_update(&a, 2400), 0);            /* stays off inside the band */
}

static void test_sim_sensor_shape(void)
{
    int32_t lo = 100000, hi = -100000;
    for (uint32_t n = 0; n < SIM_SENSOR_PERIOD; n++) {
        int32_t v = sim_sensor_mv(n);
        if (v < lo) lo = v;
        if (v > hi) hi = v;
        CHECK_EQ(sim_sensor_mv(n + SIM_SENSOR_PERIOD), v);       /* periodic */
    }
    CHECK_EQ(lo <= 20, 1);
    CHECK_EQ(hi >= SIM_SENSOR_MAX_MV - 20, 1);
    CHECK_EQ(hi <= SIM_SENSOR_MAX_MV, 1);
}

static void test_pipeline_alarm_cycles_on_simulated_sensor(void)
{
    /* What the processor task does: average the simulated sensor and drive the alarm.
     * Over two periods the alarm must turn on and off exactly twice each. */
    stats_t s;
    alarm_t a;
    stats_init(&s);
    alarm_init(&a, 2500, 2000);
    int on = 0, off = 0;
    for (uint32_t n = 0; n < 2 * SIM_SENSOR_PERIOD; n++)
        if (alarm_update(&a, stats_add(&s, sim_sensor_mv(n))))
            a.active ? on++ : off++;
    CHECK_EQ(on, 2);
    CHECK_EQ(off, 2);
}

int main(void)
{
    test_average_while_filling_and_full();
    test_average_rounds_to_nearest();
    test_window_drops_the_oldest_sample();
    test_alarm_hysteresis();
    test_sim_sensor_shape();
    test_pipeline_alarm_cycles_on_simulated_sensor();
    puts(failures ? "FAILED" : "PASS");
    return failures != 0;
}
