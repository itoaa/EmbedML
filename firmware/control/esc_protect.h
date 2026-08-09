#ifndef ESC_PROTECT_H
#define ESC_PROTECT_H

#include "esc_types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct EscProtectState {
    bool uvlo_active;
    bool fault_latched;
    uint32_t latched_reasons;
} EscProtectState;

void esc_protect_init(EscProtectState *st);

/**
 * Evaluate protections and effective limits.
 * Does not clear latched fault unless esc_protect_clear_fault() is called.
 */
void esc_protect_update(EscProtectState *st,
                        const EscPlant *plant,
                        EscProtectStatus *out);

void esc_protect_clear_fault(EscProtectState *st);

#ifdef __cplusplus
}
#endif

#endif /* ESC_PROTECT_H */
