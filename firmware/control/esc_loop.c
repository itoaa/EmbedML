#include "esc_loop.h"
#include "esc_config.h"

void esc_loop_init(EscLoopState *st)
{
    if (!st) {
        return;
    }
    st->setpoint_slew = 0.f;
    st->integr = 0.f;
    st->i_ref_a = 0.f;
}

static float clampf(float x, float lo, float hi)
{
    if (x < lo) {
        return lo;
    }
    if (x > hi) {
        return hi;
    }
    return x;
}

float esc_loop_step(EscLoopState *st,
                    float dt_s,
                    const EscPlant *plant,
                    const EscProtectStatus *prot)
{
    float sp;
    float max_step;
    float err;
    float duty;
    float i_max;
    float duty_max;

    if (!st || !plant || !prot) {
        return 0.f;
    }
    if (dt_s <= 0.f) {
        dt_s = 1.0f / ESC_CTRL_HZ;
    }

    i_max = prot->i_max_a;
    duty_max = prot->duty_max;
    if (i_max < 0.f) {
        i_max = 0.f;
    }
    if (duty_max < 0.f) {
        duty_max = 0.f;
    }

    /* Command path: enable & fault */
    sp = plant->enable_cmd ? clampf(plant->setpoint, 0.f, 1.f) : 0.f;
    if (prot->fault_latched || prot->power_scale <= 0.f) {
        sp = 0.f;
        st->integr = 0.f;
    }

    /* Slew limit */
    max_step = ESC_SLEW_PER_S * dt_s;
    if (sp > st->setpoint_slew + max_step) {
        st->setpoint_slew += max_step;
    } else if (sp < st->setpoint_slew - max_step) {
        st->setpoint_slew -= max_step;
    } else {
        st->setpoint_slew = sp;
    }

    st->i_ref_a = st->setpoint_slew * i_max;

    /* PI on current error → duty */
    err = st->i_ref_a - plant->i_out_a;
    st->integr += ESC_PI_KI * err * dt_s;
    st->integr = clampf(st->integr, -ESC_PI_I_LIMIT, ESC_PI_I_LIMIT);

    duty = ESC_PI_KP * err + st->integr;
    duty = clampf(duty, 0.f, duty_max);

    /* Anti-windup: if saturated, freeze integrator growth outward */
    if ((duty >= duty_max - 1e-4f && err > 0.f)
        || (duty <= 1e-4f && err < 0.f)) {
        st->integr -= ESC_PI_KI * err * dt_s;
        st->integr = clampf(st->integr, -ESC_PI_I_LIMIT, ESC_PI_I_LIMIT);
    }

    return duty;
}
