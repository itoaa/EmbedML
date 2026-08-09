/**
 * ESC logging schema v1 — shared between STM32, ESP32, and host tools.
 * DC chopper data collection contract.
 */
#ifndef ESC_LOG_SCHEMA_H
#define ESC_LOG_SCHEMA_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ESC_LOG_SCHEMA_VERSION 1u

/* ---- i_out_sensor ---- */
#define ESC_I_OUT_SENSOR_SHUNT 0u
#define ESC_I_OUT_SENSOR_HALL  1u

/* ---- log_reason ---- */
#define ESC_LOG_REASON_HEARTBEAT 0u
#define ESC_LOG_REASON_DELTA     1u
#define ESC_LOG_REASON_BURST     2u
#define ESC_LOG_REASON_TRIGGER   3u
#define ESC_LOG_REASON_FAULT     4u

/* ---- flags ---- */
#define ESC_FLAG_FAULT            (1u << 0)
#define ESC_FLAG_LIMIT_ACTIVE     (1u << 1)
#define ESC_FLAG_I_OUT_FAIL       (1u << 2)
#define ESC_FLAG_I_IN_FAIL        (1u << 3)
#define ESC_FLAG_V_IN_FAIL        (1u << 4)
#define ESC_FLAG_TEMP_FAIL        (1u << 5)
#define ESC_FLAG_OOD              (1u << 6)
#define ESC_FLAG_I_IN_PRESENT     (1u << 7)
#define ESC_FLAG_V_OUT_PRESENT    (1u << 8)
#define ESC_FLAG_T_AMBIENT_PRESENT (1u << 9)

/* String IDs capped for JSONL / simple buffers */
#define ESC_LOG_ID_MAX 32

/**
 * One log sample. Floats that are "not present" must clear the matching
 * PRESENT flag; host treats them as null.
 */
typedef struct EscLogSampleV1 {
    uint16_t schema;          /* ESC_LOG_SCHEMA_VERSION */
    uint16_t campaign_id;     /* 0 = none */
    uint32_t ts_ms;
    uint32_t flags;
    uint8_t  i_out_sensor;    /* ESC_I_OUT_SENSOR_* */
    uint8_t  log_reason;      /* ESC_LOG_REASON_* */
    int8_t   dir;             /* -1, 0, +1 */
    uint8_t  enable;          /* 0/1 */
    float    v_in_v;
    float    i_in_a;
    float    v_out_v;
    float    i_out_a;
    float    duty;            /* 0..1 */
    float    rpm;
    float    setpoint;        /* 0..1 */
    float    t_mosfet_c;
    float    t_inductor_c;
    float    t_ambient_c;
    char     device_id[ESC_LOG_ID_MAX];
    char     hw_rev[ESC_LOG_ID_MAX];
    char     fw_rev[ESC_LOG_ID_MAX];
} EscLogSampleV1;

/** Live measurements fed into the smart logger (no metadata). */
typedef struct EscLogInputs {
    uint32_t ts_ms;
    float    v_in_v;
    float    i_in_a;
    float    v_out_v;
    float    i_out_a;
    float    duty;
    float    rpm;
    float    setpoint;
    float    t_mosfet_c;
    float    t_inductor_c;
    float    t_ambient_c;
    int8_t   dir;
    bool     enable;
    bool     i_in_valid;
    bool     v_out_valid;
    bool     t_ambient_valid;
    bool     i_out_valid;
    bool     fault;
    bool     limit_active;
    uint8_t  i_out_sensor;    /* ESC_I_OUT_SENSOR_* */
    uint16_t campaign_id;     /* set by trigger engine; 0 if none */
    bool     campaign_hit;    /* true this cycle if campaign wants a sample */
} EscLogInputs;

#ifdef __cplusplus
}
#endif

#endif /* ESC_LOG_SCHEMA_H */
