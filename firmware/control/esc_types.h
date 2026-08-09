/**
 * Shared types for EmbedML control core (DC chopper).
 */
#ifndef ESC_TYPES_H
#define ESC_TYPES_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum EscMode {
    ESC_MODE_INIT = 0,
    ESC_MODE_NORMAL,
    ESC_MODE_DEGRADED,
    ESC_MODE_FAULT,
    ESC_MODE_SAFE_STOP
} EscMode;

typedef enum EscProtectReason {
    ESC_PROT_NONE = 0,
    ESC_PROT_OCP = 1u << 0,
    ESC_PROT_UVLO = 1u << 1,
    ESC_PROT_OT_MOSFET = 1u << 2,
    ESC_PROT_OT_INDUCTOR = 1u << 3,
    ESC_PROT_SENSOR = 1u << 4,
    ESC_PROT_OOD = 1u << 5,
    ESC_PROT_CMD_TIMEOUT = 1u << 6
} EscProtectReason;

/** Validated plant snapshot used by control/protect (SI-ish units). */
typedef struct EscPlant {
    float v_in_v;
    float i_in_a;
    float v_out_v;
    float i_out_a;       /* measured or soft, see flags */
    float i_out_meas_a;  /* raw measurement if valid */
    float i_out_hat_a;   /* soft estimate always computed when possible */
    float duty;          /* last applied 0..1 */
    float rpm;
    float setpoint;      /* operator command 0..1 */
    float t_mosfet_c;
    float t_inductor_c;
    float t_ambient_c;

    bool i_out_meas_valid;
    bool i_in_valid;
    bool v_out_valid;
    bool t_ambient_valid;
    bool using_soft_i_out;
    bool ood;
    float i_residual_a;  /* meas - hat when both available */

    int8_t dir;
    bool enable_cmd;
    uint32_t ts_ms;
} EscPlant;

typedef struct EscProtectStatus {
    uint32_t reasons;     /* EscProtectReason bits */
    float i_max_a;        /* effective current ceiling */
    float duty_max;       /* effective duty ceiling 0..1 */
    float power_scale;    /* 0..1 overall derate */
    bool limit_active;
    bool fault_latched;
} EscProtectStatus;

typedef struct EscControlOutput {
    float duty;           /* 0..1 to apply */
    float i_ref_a;
    bool enable;
    int8_t dir;
    EscMode mode;
    EscProtectStatus protect;
    EscPlant plant;
} EscControlOutput;

#ifdef __cplusplus
}
#endif

#endif /* ESC_TYPES_H */
