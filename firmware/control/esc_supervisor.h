#ifndef ESC_SUPERVISOR_H
#define ESC_SUPERVISOR_H

#include "esc_log_schema.h"
#include "esc_loop.h"
#include "esc_protect.h"
#include "esc_types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct EscSupervisor {
    EscMode mode;
    EscProtectState protect;
    EscLoopState loop;
    float last_duty;
    uint32_t last_ts_ms;
    bool has_ts;
} EscSupervisor;

void esc_supervisor_init(EscSupervisor *sup);

/**
 * One control tick: sense → protect → mode → loop → output.
 * @param raw sensor/command snapshot (from platform)
 * @param ts_ms timebase
 * @param out filled with duty/mode/plant for actuators + logging
 */
void esc_supervisor_step(EscSupervisor *sup,
                         const EscLogInputs *raw,
                         uint32_t ts_ms,
                         EscControlOutput *out);

EscMode esc_supervisor_mode(const EscSupervisor *sup);

/** Operator/service clear after fault resolved. */
void esc_supervisor_clear_fault(EscSupervisor *sup);

#ifdef __cplusplus
}
#endif

#endif /* ESC_SUPERVISOR_H */
