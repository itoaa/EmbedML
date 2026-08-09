#include "esc_protect.h"
#include "esc_config.h"

void esc_protect_init(EscProtectState *st)
{
    if (!st) {
        return;
    }
    st->uvlo_active = false;
    st->fault_latched = false;
    st->latched_reasons = 0u;
}

void esc_protect_clear_fault(EscProtectState *st)
{
    if (!st) {
        return;
    }
    st->fault_latched = false;
    st->latched_reasons = 0u;
}

void esc_protect_update(EscProtectState *st,
                        const EscPlant *plant,
                        EscProtectStatus *out)
{
    uint32_t reasons = 0u;
    float i_max = ESC_I_MAX_A;
    float duty_max = ESC_DUTY_MAX;
    float scale = 1.0f;
    float t;
    float i_use;

    if (!st || !plant || !out) {
        return;
    }

    i_use = plant->i_out_a;

    /* UVLO with hysteresis */
    if (st->uvlo_active) {
        if (plant->v_in_v >= ESC_V_UVLO_CLEAR_V) {
            st->uvlo_active = false;
        }
    } else if (plant->v_in_v < ESC_V_UVLO_V) {
        st->uvlo_active = true;
    }
    if (st->uvlo_active) {
        reasons |= ESC_PROT_UVLO;
        scale = 0.f;
    }

    /* Hard OCP */
    if (i_use > ESC_I_OCP_A) {
        reasons |= ESC_PROT_OCP;
        st->fault_latched = true;
        st->latched_reasons |= ESC_PROT_OCP;
        scale = 0.f;
    }

    /* Thermal MOSFET */
    t = plant->t_mosfet_c;
    if (t >= ESC_T_MOSFET_FAULT_C) {
        reasons |= ESC_PROT_OT_MOSFET;
        st->fault_latched = true;
        st->latched_reasons |= ESC_PROT_OT_MOSFET;
        scale = 0.f;
    } else if (t >= ESC_T_MOSFET_DERATE_C) {
        float span = ESC_T_MOSFET_FAULT_C - ESC_T_MOSFET_DERATE_C;
        float x = (t - ESC_T_MOSFET_DERATE_C) / (span > 0.1f ? span : 0.1f);
        if (x > 1.f) {
            x = 1.f;
        }
        /* linear derate 1 → 0.2 between derate and fault */
        float therm = 1.0f - 0.8f * x;
        if (therm < scale) {
            scale = therm;
        }
        reasons |= ESC_PROT_OT_MOSFET;
    }

    if (plant->t_inductor_c >= ESC_T_INDUCTOR_FAULT_C) {
        reasons |= ESC_PROT_OT_INDUCTOR;
        st->fault_latched = true;
        st->latched_reasons |= ESC_PROT_OT_INDUCTOR;
        scale = 0.f;
    }

    /* Sensor / soft / OOD policies */
    if (plant->using_soft_i_out) {
        reasons |= ESC_PROT_SENSOR;
        if (ESC_SOFT_POWER_SCALE < scale) {
            scale = ESC_SOFT_POWER_SCALE;
        }
    }
    if (plant->ood) {
        reasons |= ESC_PROT_OOD;
        if (ESC_OOD_POWER_SCALE < scale) {
            scale = ESC_OOD_POWER_SCALE;
        }
    }
    if (plant->i_out_meas_valid
        && !plant->using_soft_i_out
        && (plant->i_residual_a > ESC_I_RESIDUAL_WARN_A
            || plant->i_residual_a < -ESC_I_RESIDUAL_WARN_A)) {
        /* large residual: treat as degraded sensing trust */
        reasons |= ESC_PROT_SENSOR;
        if (0.7f < scale) {
            scale = 0.7f;
        }
    }

    if (st->fault_latched) {
        reasons |= st->latched_reasons;
        scale = 0.f;
    }

    if (scale < 0.f) {
        scale = 0.f;
    }
    if (scale > 1.f) {
        scale = 1.f;
    }

    i_max = ESC_I_MAX_A * scale;
    duty_max = ESC_DUTY_MAX * (scale > 0.f ? (scale < 1.f ? (0.3f + 0.7f * scale) : 1.f) : 0.f);
    if (duty_max > ESC_DUTY_MAX) {
        duty_max = ESC_DUTY_MAX;
    }

    out->reasons = reasons;
    out->i_max_a = i_max;
    out->duty_max = duty_max;
    out->power_scale = scale;
    out->limit_active = (scale < 0.999f) || (reasons != 0u);
    out->fault_latched = st->fault_latched;
}
