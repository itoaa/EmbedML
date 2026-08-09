#include "esc_smart_log.h"

#include <stdio.h>
#include <string.h>

static float esc_fabsf(float x)
{
    return x < 0.f ? -x : x;
}

static bool esc_changed(float a, float b, float eps)
{
    return esc_fabsf(a - b) >= eps;
}

void esc_smart_log_set_defaults(EscSmartLogConfig *cfg)
{
    if (!cfg) {
        return;
    }
    cfg->duty_eps = 0.01f;
    cfg->setpoint_eps = 0.02f;
    cfg->i_out_eps_a = 0.15f;
    cfg->i_in_eps_a = 0.15f;
    cfg->v_in_eps_v = 0.05f;
    cfg->v_out_eps_v = 0.10f;
    cfg->rpm_eps = 30.f;
    cfg->temp_eps_c = 0.5f;

    cfg->quiet_i_out_a = 0.2f;
    cfg->quiet_duty = 0.02f;
    cfg->quiet_setpoint = 0.02f;

    cfg->heartbeat_ms = 1000u;
    cfg->burst_ms = 200u;
    cfg->evaluate_dt_ms = 10u;
}

void esc_smart_log_init(EscSmartLogState *st, const EscSmartLogConfig *cfg)
{
    if (!st) {
        return;
    }
    memset(st, 0, sizeof(*st));
    if (cfg) {
        st->cfg = *cfg;
    } else {
        esc_smart_log_set_defaults(&st->cfg);
    }
}

static bool delta_vs_last(const EscSmartLogState *st, const EscLogInputs *in)
{
    const EscSmartLogConfig *c = &st->cfg;
    const EscLogInputs *l = &st->last_logged;

    if (!st->has_last) {
        return true;
    }
    if (in->enable != l->enable || in->dir != l->dir) {
        return true;
    }
    if (in->fault != l->fault || in->limit_active != l->limit_active) {
        return true;
    }
    if (esc_changed(in->duty, l->duty, c->duty_eps)) {
        return true;
    }
    if (esc_changed(in->setpoint, l->setpoint, c->setpoint_eps)) {
        return true;
    }
    if (esc_changed(in->i_out_a, l->i_out_a, c->i_out_eps_a)) {
        return true;
    }
    if (esc_changed(in->v_in_v, l->v_in_v, c->v_in_eps_v)) {
        return true;
    }
    if (esc_changed(in->rpm, l->rpm, c->rpm_eps)) {
        return true;
    }
    if (esc_changed(in->t_mosfet_c, l->t_mosfet_c, c->temp_eps_c)) {
        return true;
    }
    if (esc_changed(in->t_inductor_c, l->t_inductor_c, c->temp_eps_c)) {
        return true;
    }
    if (in->i_in_valid && l->i_in_valid
        && esc_changed(in->i_in_a, l->i_in_a, c->i_in_eps_a)) {
        return true;
    }
    if (in->v_out_valid && l->v_out_valid
        && esc_changed(in->v_out_v, l->v_out_v, c->v_out_eps_v)) {
        return true;
    }
    if (in->t_ambient_valid && l->t_ambient_valid
        && esc_changed(in->t_ambient_c, l->t_ambient_c, c->temp_eps_c)) {
        return true;
    }
    return false;
}

static void fill_sample(const EscLogInputs *in,
                        uint8_t reason,
                        EscLogSampleV1 *out,
                        const char *device_id,
                        const char *hw_rev,
                        const char *fw_rev)
{
    memset(out, 0, sizeof(*out));
    out->schema = ESC_LOG_SCHEMA_VERSION;
    out->campaign_id = in->campaign_id;
    out->ts_ms = in->ts_ms;
    out->i_out_sensor = in->i_out_sensor;
    out->log_reason = reason;
    out->dir = in->dir;
    out->enable = in->enable ? 1u : 0u;
    out->v_in_v = in->v_in_v;
    out->i_out_a = in->i_out_a;
    out->duty = in->duty;
    out->rpm = in->rpm;
    out->setpoint = in->setpoint;
    out->t_mosfet_c = in->t_mosfet_c;
    out->t_inductor_c = in->t_inductor_c;

    out->flags = 0u;
    if (in->fault) {
        out->flags |= ESC_FLAG_FAULT;
    }
    if (in->limit_active) {
        out->flags |= ESC_FLAG_LIMIT_ACTIVE;
    }
    if (!in->i_out_valid) {
        out->flags |= ESC_FLAG_I_OUT_FAIL;
    }
    if (in->i_in_valid) {
        out->flags |= ESC_FLAG_I_IN_PRESENT;
        out->i_in_a = in->i_in_a;
    }
    if (in->v_out_valid) {
        out->flags |= ESC_FLAG_V_OUT_PRESENT;
        out->v_out_v = in->v_out_v;
    }
    if (in->t_ambient_valid) {
        out->flags |= ESC_FLAG_T_AMBIENT_PRESENT;
        out->t_ambient_c = in->t_ambient_c;
    }

    if (device_id) {
        strncpy(out->device_id, device_id, ESC_LOG_ID_MAX - 1);
    }
    if (hw_rev) {
        strncpy(out->hw_rev, hw_rev, ESC_LOG_ID_MAX - 1);
    }
    if (fw_rev) {
        strncpy(out->fw_rev, fw_rev, ESC_LOG_ID_MAX - 1);
    }
}

bool esc_smart_log_evaluate(EscSmartLogState *st,
                            const EscLogInputs *in,
                            EscLogSampleV1 *out,
                            const char *device_id,
                            const char *hw_rev,
                            const char *fw_rev)
{
    uint8_t reason = ESC_LOG_REASON_DELTA;
    bool emit = false;

    if (!st || !in || !out) {
        return false;
    }

    if (in->fault && !st->prev_fault) {
        emit = true;
        reason = ESC_LOG_REASON_FAULT;
        st->burst_until_ms = in->ts_ms + st->cfg.burst_ms;
    } else if (in->fault) {
        emit = true;
        reason = ESC_LOG_REASON_FAULT;
    }
    st->prev_fault = in->fault;

    if (st->has_prev_setpoint
        && esc_changed(in->setpoint, st->prev_setpoint, st->cfg.setpoint_eps)) {
        st->burst_until_ms = in->ts_ms + st->cfg.burst_ms;
        if (!emit) {
            emit = true;
            reason = ESC_LOG_REASON_BURST;
        }
    }
    st->prev_setpoint = in->setpoint;
    st->has_prev_setpoint = true;

    if (!emit && in->ts_ms < st->burst_until_ms) {
        emit = true;
        reason = ESC_LOG_REASON_BURST;
    }

    if (!emit && in->campaign_hit) {
        emit = true;
        reason = ESC_LOG_REASON_TRIGGER;
    }

    if (!emit && delta_vs_last(st, in)) {
        emit = true;
        reason = ESC_LOG_REASON_DELTA;
    }

    if (!emit) {
        if (!st->has_last
            || (in->ts_ms - st->last_log_ts_ms) >= st->cfg.heartbeat_ms) {
            emit = true;
            reason = ESC_LOG_REASON_HEARTBEAT;
        }
    }

    if (!emit) {
        return false;
    }

    fill_sample(in, reason, out, device_id, hw_rev, fw_rev);
    st->last_logged = *in;
    st->has_last = true;
    st->last_log_ts_ms = in->ts_ms;
    return true;
}

static const char *reason_str(uint8_t r)
{
    switch (r) {
    case ESC_LOG_REASON_HEARTBEAT: return "heartbeat";
    case ESC_LOG_REASON_DELTA:     return "delta";
    case ESC_LOG_REASON_BURST:     return "burst";
    case ESC_LOG_REASON_TRIGGER:   return "trigger";
    case ESC_LOG_REASON_FAULT:     return "fault";
    default:                       return "unknown";
    }
}

static const char *sensor_str(uint8_t s)
{
    switch (s) {
    case ESC_I_OUT_SENSOR_HALL: return "hall";
    case ESC_I_OUT_SENSOR_SHUNT:
    default:                    return "shunt";
    }
}

int esc_log_format_jsonl(const EscLogSampleV1 *s, char *buf, size_t buf_len)
{
    char i_in_buf[32];
    char v_out_buf[32];
    char t_amb_buf[32];
    int n;

    if (!s || !buf || buf_len < 32) {
        return -1;
    }

    if (s->flags & ESC_FLAG_I_IN_PRESENT) {
        snprintf(i_in_buf, sizeof(i_in_buf), "%.4f", (double)s->i_in_a);
    } else {
        strncpy(i_in_buf, "null", sizeof(i_in_buf));
        i_in_buf[sizeof(i_in_buf) - 1] = '\0';
    }
    if (s->flags & ESC_FLAG_V_OUT_PRESENT) {
        snprintf(v_out_buf, sizeof(v_out_buf), "%.4f", (double)s->v_out_v);
    } else {
        strncpy(v_out_buf, "null", sizeof(v_out_buf));
        v_out_buf[sizeof(v_out_buf) - 1] = '\0';
    }
    if (s->flags & ESC_FLAG_T_AMBIENT_PRESENT) {
        snprintf(t_amb_buf, sizeof(t_amb_buf), "%.2f", (double)s->t_ambient_c);
    } else {
        strncpy(t_amb_buf, "null", sizeof(t_amb_buf));
        t_amb_buf[sizeof(t_amb_buf) - 1] = '\0';
    }

    n = snprintf(
        buf,
        buf_len,
        "{\"schema\":%u,\"ts_ms\":%lu,\"device_id\":\"%s\",\"hw_rev\":\"%s\","
        "\"fw_rev\":\"%s\",\"v_in_v\":%.4f,\"i_in_a\":%s,\"v_out_v\":%s,"
        "\"i_out_a\":%.4f,\"i_out_sensor\":\"%s\",\"duty\":%.4f,\"rpm\":%.2f,"
        "\"setpoint\":%.4f,\"enable\":%s,\"dir\":%d,\"t_mosfet_c\":%.2f,"
        "\"t_inductor_c\":%.2f,\"t_ambient_c\":%s,\"flags\":%lu,"
        "\"log_reason\":\"%s\",\"campaign_id\":%u}\n",
        (unsigned)s->schema,
        (unsigned long)s->ts_ms,
        s->device_id,
        s->hw_rev,
        s->fw_rev,
        (double)s->v_in_v,
        i_in_buf,
        v_out_buf,
        (double)s->i_out_a,
        sensor_str(s->i_out_sensor),
        (double)s->duty,
        (double)s->rpm,
        (double)s->setpoint,
        s->enable ? "true" : "false",
        (int)s->dir,
        (double)s->t_mosfet_c,
        (double)s->t_inductor_c,
        t_amb_buf,
        (unsigned long)s->flags,
        reason_str(s->log_reason),
        (unsigned)s->campaign_id);

    if (n < 0 || (size_t)n >= buf_len) {
        return -1;
    }
    return n;
}
