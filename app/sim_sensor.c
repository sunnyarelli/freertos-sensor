#include "sim_sensor.h"

int32_t sim_sensor_mv(uint32_t n)
{
    const uint32_t half = SIM_SENSOR_PERIOD / 2;
    uint32_t p = n % SIM_SENSOR_PERIOD;
    int32_t ramp = (int32_t)(p < half ? p : SIM_SENSOR_PERIOD - p);
    int32_t mv = ramp * SIM_SENSOR_MAX_MV / (int32_t)half;

    uint32_t h = p * 2654435761u;             /* ripple of -20..+20 mV, the same in every period */
    mv += (int32_t)((h >> 16) % 41u) - 20;

    if (mv < 0) mv = 0;
    if (mv > SIM_SENSOR_MAX_MV) mv = SIM_SENSOR_MAX_MV;
    return mv;
}
