/**
 * High-rate control + slower smart logging.
 */
#ifndef ESC_RUNTIME_H
#define ESC_RUNTIME_H

#include "esc_types.h"
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

void esc_runtime_init(void);

/**
 * Call at ESC_CTRL_HZ (e.g. 1 kHz) from timer IRQ or main loop.
 * Reads sensors, runs supervisor, applies PWM, optionally logs.
 */
void esc_runtime_tick(void);

/** Last control output (for debug UI / tests). */
const EscControlOutput *esc_runtime_last_output(void);

EscMode esc_runtime_mode(void);

void esc_runtime_clear_fault(void);

#ifdef __cplusplus
}
#endif

#endif /* ESC_RUNTIME_H */
