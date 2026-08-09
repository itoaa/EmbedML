#ifndef ESC_LOOP_H
#define ESC_LOOP_H

#include "esc_types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct EscLoopState {
    float setpoint_slew; /* filtered command 0..1 */
    float integr;        /* PI integrator on duty */
    float i_ref_a;
} EscLoopState;

void esc_loop_init(EscLoopState *st);

/**
 * Current-mode DC chopper step.
 * @param dt_s control period seconds
 * @param prot effective limits from protect
 * @param plant validated plant (i_out is feedback)
 * @return duty command 0..1
 */
float esc_loop_step(EscLoopState *st,
                    float dt_s,
                    const EscPlant *plant,
                    const EscProtectStatus *prot);

#ifdef __cplusplus
}
#endif

#endif /* ESC_LOOP_H */
