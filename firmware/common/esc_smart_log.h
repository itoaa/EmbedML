/**
 * Smart logging policy for ESC data collection (schema v1).
 * Platform-agnostic: call esc_smart_log_evaluate() on a fixed period (e.g. 100 Hz).
 */
#ifndef ESC_SMART_LOG_H
#define ESC_SMART_LOG_H

#include "esc_log_schema.h"
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct EscSmartLogConfig {
    float duty_eps;
    float setpoint_eps;
    float i_out_eps_a;
    float i_in_eps_a;
    float v_in_eps_v;
    float v_out_eps_v;
    float rpm_eps;
    float temp_eps_c;

    float quiet_i_out_a;
    float quiet_duty;
    float quiet_setpoint;

    uint32_t heartbeat_ms;
    uint32_t burst_ms;
    uint32_t evaluate_dt_ms; /* period between evaluate calls */
} EscSmartLogConfig;

typedef struct EscSmartLogState {
    EscSmartLogConfig cfg;
    EscLogInputs last_logged;
    bool has_last;
    uint32_t last_log_ts_ms;
    uint32_t burst_until_ms;
    bool prev_fault;
    float prev_setpoint;
    bool has_prev_setpoint;
} EscSmartLogState;

/** Lab defaults from docs/logging_schema_v1.md */
void esc_smart_log_set_defaults(EscSmartLogConfig *cfg);

void esc_smart_log_init(EscSmartLogState *st, const EscSmartLogConfig *cfg);

/**
 * Decide whether to emit a sample. If true, fills *out (metadata device/hw/fw
 * must be filled by caller after, or pass via separate identity API).
 *
 * identity strings: pass NULL to leave device_id/hw_rev/fw_rev empty.
 */
bool esc_smart_log_evaluate(EscSmartLogState *st,
                            const EscLogInputs *in,
                            EscLogSampleV1 *out,
                            const char *device_id,
                            const char *hw_rev,
                            const char *fw_rev);

/** Format one JSONL line into buf. Returns bytes written (no NUL in count) or -1. */
int esc_log_format_jsonl(const EscLogSampleV1 *s, char *buf, size_t buf_len);

#ifdef __cplusplus
}
#endif

#endif /* ESC_SMART_LOG_H */
