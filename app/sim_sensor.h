/* Simulated sensor for targets without an analog input (QEMU and the host): a triangle wave
 * from 0 to 3300 mV over 80 samples (8 s at 10 Hz) with a small deterministic ripple, so the
 * alarm turns on and off in every period. */
#ifndef SIM_SENSOR_H
#define SIM_SENSOR_H

#include <stdint.h>

#define SIM_SENSOR_PERIOD 80u
#define SIM_SENSOR_MAX_MV 3300

int32_t sim_sensor_mv(uint32_t n);   /* value of sample number n */

#endif
