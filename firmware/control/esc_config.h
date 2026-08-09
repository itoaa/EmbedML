/**
 * Tunable limits and gains for DC chopper control.
 * Calibrate per hardware; keep defaults conservative for lab bring-up.
 */
#ifndef ESC_CONFIG_H
#define ESC_CONFIG_H

#ifdef __cplusplus
extern "C" {
#endif

/* --- Electrical limits --- */
#ifndef ESC_I_MAX_A
#define ESC_I_MAX_A 40.0f
#endif
#ifndef ESC_I_OCP_A
#define ESC_I_OCP_A 48.0f /* hard trip above continuous max */
#endif
#ifndef ESC_V_UVLO_V
#define ESC_V_UVLO_V 9.5f
#endif
#ifndef ESC_V_UVLO_CLEAR_V
#define ESC_V_UVLO_CLEAR_V 10.5f
#endif
#ifndef ESC_DUTY_MAX
#define ESC_DUTY_MAX 0.95f
#endif

/* --- Thermal --- */
#ifndef ESC_T_MOSFET_DERATE_C
#define ESC_T_MOSFET_DERATE_C 80.0f
#endif
#ifndef ESC_T_MOSFET_FAULT_C
#define ESC_T_MOSFET_FAULT_C 100.0f
#endif
#ifndef ESC_T_INDUCTOR_FAULT_C
#define ESC_T_INDUCTOR_FAULT_C 110.0f
#endif

/* --- Soft sensor / residual --- */
#ifndef ESC_I_RESIDUAL_WARN_A
#define ESC_I_RESIDUAL_WARN_A 5.0f
#endif
#ifndef ESC_SOFT_POWER_SCALE
#define ESC_SOFT_POWER_SCALE 0.5f /* max power when on soft i_out */
#endif
#ifndef ESC_OOD_POWER_SCALE
#define ESC_OOD_POWER_SCALE 0.5f
#endif

/* Training/validation domain (OOD gates) — expand with real data */
#ifndef ESC_DOM_T_MOSFET_MIN_C
#define ESC_DOM_T_MOSFET_MIN_C -20.0f
#endif
#ifndef ESC_DOM_T_MOSFET_MAX_C
#define ESC_DOM_T_MOSFET_MAX_C 95.0f
#endif
#ifndef ESC_DOM_V_IN_MIN_V
#define ESC_DOM_V_IN_MIN_V 9.0f
#endif
#ifndef ESC_DOM_V_IN_MAX_V
#define ESC_DOM_V_IN_MAX_V 16.0f
#endif

/* --- Control loop --- */
#ifndef ESC_CTRL_HZ
#define ESC_CTRL_HZ 1000.0f
#endif
#ifndef ESC_SLEW_PER_S
#define ESC_SLEW_PER_S 2.0f /* setpoint units per second */
#endif
#ifndef ESC_PI_KP
#define ESC_PI_KP 0.02f
#endif
#ifndef ESC_PI_KI
#define ESC_PI_KI 15.0f
#endif
#ifndef ESC_PI_I_LIMIT
#define ESC_PI_I_LIMIT 0.9f
#endif

/* Soft model gain: i_hat ≈ ESC_SOFT_K * duty * v_in  (lab placeholder) */
#ifndef ESC_SOFT_K
#define ESC_SOFT_K 0.15f
#endif

#ifdef __cplusplus
}
#endif

#endif /* ESC_CONFIG_H */
