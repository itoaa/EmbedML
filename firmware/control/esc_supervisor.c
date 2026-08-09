#include "esc_supervisor.h"
#include "esc_config.h"
#include "esc_sense.h"

void esc_supervisor_init(EscSupervisor *sup)
{
    if (!sup) {
        return;
    }
    sup->mode = ESC_MODE_INIT;
    esc_protect_init(&sup->protect);
    esc_loop_init(&sup->loop);
    sup->last_duty = 0.f;
    sup->last_ts_ms = 0u;
    sup->has_ts = false;
}

EscMode esc_supervisor_mode(const EscSupervisor *sup)
{
    return sup ? sup->mode : ESC_MODE_FAULT;
}

void esc_supervisor_clear_fault(EscSupervisor *sup)
{
    if (!sup) {
        return;
    }
    esc_protect_clear_fault(&sup->protect);
    if (sup->mode == ESC_MODE_FAULT) {
        sup->mode = ESC_MODE_INIT;
    }
}

void esc_supervisor_step(EscSupervisor *sup,
                         const EscLogInputs *raw,
                         uint32_t ts_ms,
                         EscControlOutput *out)
{
    EscPlant plant;
    EscProtectStatus prot;
    float dt_s;
    float duty;

    if (!sup || !raw || !out) {
        return;
    }

    if (!sup->has_ts) {
        dt_s = 1.0f / ESC_CTRL_HZ;
        sup->has_ts = true;
    } else {
        uint32_t dms = ts_ms - sup->last_ts_ms;
        if (dms == 0u || dms > 100u) {
            dt_s = 1.0f / ESC_CTRL_HZ;
        } else {
            dt_s = (float)dms * 0.001f;
        }
    }
    sup->last_ts_ms = ts_ms;

    esc_sense_update(&plant, raw, sup->last_duty, ts_ms);
    esc_protect_update(&sup->protect, &plant, &prot);

    /* Mode machine */
    if (prot.fault_latched) {
        sup->mode = ESC_MODE_FAULT;
    } else if (!raw->enable) {
        sup->mode = ESC_MODE_SAFE_STOP;
    } else if (plant.using_soft_i_out || plant.ood
               || (prot.power_scale < 0.99f && prot.power_scale > 0.f)) {
        sup->mode = ESC_MODE_DEGRADED;
    } else if (sup->mode == ESC_MODE_INIT) {
        sup->mode = ESC_MODE_NORMAL;
    } else if (sup->mode != ESC_MODE_FAULT) {
        sup->mode = ESC_MODE_NORMAL;
    }

    if (sup->mode == ESC_MODE_FAULT || sup->mode == ESC_MODE_SAFE_STOP) {
        duty = 0.f;
        esc_loop_init(&sup->loop);
    } else {
        duty = esc_loop_step(&sup->loop, dt_s, &plant, &prot);
    }

    sup->last_duty = duty;
    plant.duty = duty;

    out->duty = duty;
    out->i_ref_a = sup->loop.i_ref_a;
    out->enable = (sup->mode == ESC_MODE_NORMAL || sup->mode == ESC_MODE_DEGRADED)
        && raw->enable && !prot.fault_latched;
    out->dir = raw->dir;
    out->mode = sup->mode;
    out->protect = prot;
    out->plant = plant;
}
