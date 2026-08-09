#include "esc_soft_sensor.h"
#include "esc_config.h"

float esc_soft_estimate_i_out(const EscPlant *p)
{
    float duty;
    float vin;

    if (!p) {
        return 0.f;
    }
    duty = p->duty;
    if (duty < 0.f) {
        duty = 0.f;
    }
    if (duty > 1.f) {
        duty = 1.f;
    }
    vin = p->v_in_v;
    if (vin < 0.f) {
        vin = 0.f;
    }

    /* Placeholder plant model for lab — calibrate ESC_SOFT_K on hardware.
     * Future: i_hat = physics_baseline(...) + ml_residual(...). */
    return ESC_SOFT_K * duty * vin;
}
