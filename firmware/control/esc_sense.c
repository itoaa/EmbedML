#include "esc_sense.h"
#include "esc_config.h"
#include "esc_soft_sensor.h"

#include <string.h>

void esc_sense_update(EscPlant *plant,
                      const EscLogInputs *raw,
                      float last_duty,
                      uint32_t ts_ms)
{
    if (!plant || !raw) {
        return;
    }

    memset(plant, 0, sizeof(*plant));
    plant->ts_ms = ts_ms;
    plant->v_in_v = raw->v_in_v;
    plant->i_in_a = raw->i_in_a;
    plant->v_out_v = raw->v_out_v;
    plant->i_out_meas_a = raw->i_out_a;
    plant->duty = last_duty;
    plant->rpm = raw->rpm;
    plant->setpoint = raw->setpoint;
    plant->t_mosfet_c = raw->t_mosfet_c;
    plant->t_inductor_c = raw->t_inductor_c;
    plant->t_ambient_c = raw->t_ambient_c;
    plant->dir = raw->dir;
    plant->enable_cmd = raw->enable;
    plant->i_out_meas_valid = raw->i_out_valid;
    plant->i_in_valid = raw->i_in_valid;
    plant->v_out_valid = raw->v_out_valid;
    plant->t_ambient_valid = raw->t_ambient_valid;

    plant->i_out_hat_a = esc_soft_estimate_i_out(plant);

    if (plant->i_out_meas_valid) {
        plant->i_residual_a = plant->i_out_meas_a - plant->i_out_hat_a;
        plant->i_out_a = plant->i_out_meas_a;
        plant->using_soft_i_out = false;
    } else {
        plant->i_residual_a = 0.f;
        plant->i_out_a = plant->i_out_hat_a;
        plant->using_soft_i_out = true;
    }

    plant->ood = false;
    if (plant->t_mosfet_c < ESC_DOM_T_MOSFET_MIN_C
        || plant->t_mosfet_c > ESC_DOM_T_MOSFET_MAX_C) {
        plant->ood = true;
    }
    if (plant->v_in_v < ESC_DOM_V_IN_MIN_V || plant->v_in_v > ESC_DOM_V_IN_MAX_V) {
        plant->ood = true;
    }
}

bool esc_sense_i_out_usable(const EscPlant *plant)
{
    if (!plant) {
        return false;
    }
    return plant->i_out_meas_valid && !plant->using_soft_i_out;
}
