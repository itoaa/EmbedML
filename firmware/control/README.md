# Control core (DC chopper)

Portable C — no HAL. See [docs/architecture/control_system.md](../../docs/architecture/control_system.md).

| Module | Role |
|--------|------|
| `esc_supervisor` | Modes + step orchestration |
| `esc_sense` | Validate sensors, residual, OOD |
| `esc_soft_sensor` | `i_out` estimate (physics placeholder → ML later) |
| `esc_protect` | OCP, UVLO, OT, derate, soft/OOD scale |
| `esc_loop` | Setpoint slew + current PI → duty |
| `esc_config.h` | Limits and gains |

Host entry: `firmware/common/esc_runtime.c` (`esc_runtime_tick`).
