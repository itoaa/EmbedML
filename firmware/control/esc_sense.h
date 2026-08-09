#ifndef ESC_SENSE_H
#define ESC_SENSE_H

#include "esc_log_schema.h"
#include "esc_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Build validated plant view from raw logger inputs + last duty.
 * Computes soft estimate and residual; decides if measurement is usable.
 */
void esc_sense_update(EscPlant *plant,
                      const EscLogInputs *raw,
                      float last_duty,
                      uint32_t ts_ms);

/** True if critical path allows closed-loop current control on measurement. */
bool esc_sense_i_out_usable(const EscPlant *plant);

#ifdef __cplusplus
}
#endif

#endif /* ESC_SENSE_H */
