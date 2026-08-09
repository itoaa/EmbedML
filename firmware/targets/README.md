# STM32 target roadmap (ST toolchain)

Shared code (`firmware/common`, `shared/`, `firmware/port/esc_platform.h`) stays
core-agnostic. Each board is an **STM32CubeMX `.ioc` + App port**.

| Target | Core | Board folder | Status |
|--------|------|--------------|--------|
| STM32F103C8 Blue Pill | **M3** | `boards/bluepill_f103` | Active — CubeMX/CubeIDE |
| STM32F4 / G4 Nucleo | **M4/M4F** | `boards/nucleo_*` (planned) | New `.ioc` + `esc_platform` |
| STM32N6 / Cortex-M55 | **M55** | `boards/*_m55` (future) | Same schema; more RAM for ML |

## Toolchain (all targets)

- **STM32CubeMX** — pinout, clocks, Generate Code  
- **STM32CubeIDE** — build / debug / flash  
- Optional: **STM32CubeProgrammer**

Do **not** use PlatformIO for these board packages.

## Rules for new cores

1. No HAL includes in `firmware/common`.
2. JSONL schema v1 identical across cores.
3. Board code uses Cube-generated handles (`extern UART_HandleTypeDef huartX`).
4. Keep user logic in `App/` + `USER CODE` sections so Cube regenerate is safe.
5. Soft-sensor / Edge Impulse: prefer M4F/M55; M3 = collection + light demo.
