# STM32 target roadmap

Shared code (`firmware/common`, `shared/`, `firmware/port/esc_platform.h`) stays
core-agnostic. Each board implements `esc_platform_*` only.

| Target | Core | Board folder | Status |
|--------|------|--------------|--------|
| STM32F103C8 Blue Pill | **M3** | `boards/bluepill_f103` | Active baseline |
| STM32F4 / G4 Nucleo | **M4/M4F** | `boards/nucleo_f4` (planned) | Same port API + FPU optional |
| STM32N6 / Cortex-M55 | **M55** | `boards/*_m55` (future) | Same schema; more RAM for buffers/ML |

## Rules for new cores

1. Do **not** put HAL includes in `firmware/common`.
2. Keep JSONL schema v1 identical across cores.
3. Prefer larger UART DMA TX ring on M4/M55; Blue Pill may block on TX.
4. Soft-sensor / Edge Impulse deploy belongs on M4F/M55 first; M3 = collection + light estimate.
5. `device_id` / `hw_rev` must identify board so multi-device datasets stay clean.

## Blue Pill bring-up

- 3.3 V USB-TTL: TX←PA9, RX→PA10, GND common
- ST-Link on SWDIO/SWCLK for flash
- Default `DEMO_SENSORS=1` streams synthetic ESC data
- Set `-DDEMO_SENSORS=0` in `platformio.ini` when real ADC is wired
