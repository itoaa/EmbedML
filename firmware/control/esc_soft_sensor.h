#ifndef ESC_SOFT_SENSOR_H
#define ESC_SOFT_SENSOR_H

#include "esc_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Estimate output current from other channels.
 * v1: simple physics-ish model (replace with ML residual later).
 */
float esc_soft_estimate_i_out(const EscPlant *p);

#ifdef __cplusplus
}
#endif

#endif /* ESC_SOFT_SENSOR_H */
