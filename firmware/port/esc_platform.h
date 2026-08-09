/**
 * Board/port API — implement per target (Blue Pill M3, Nucleo M4, future M55).
 * Common smart-log code never includes CMSIS/HAL directly.
 */
#ifndef ESC_PLATFORM_H
#define ESC_PLATFORM_H

#include "esc_log_schema.h"
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Board clocks, UART, GPIO, ADC, SysTick. */
void esc_platform_init(void);

/** Milliseconds since boot (wraps at 2^32). */
uint32_t esc_millis(void);

/** Blocking or buffered UART write (JSONL bytes). */
void esc_uart_write(const char *data, size_t len);

/**
 * Fill live measurements. ts_ms may be set by caller after; board may set it.
 * DEMO boards may synthesize values when ESC hardware is not connected.
 */
void esc_read_sensors(EscLogInputs *in);

/** Stable identity for this binary/board. */
const char *esc_device_id(void);
const char *esc_hw_rev(void);
const char *esc_fw_rev(void);

/**
 * Apply power-stage duty cycle [0..1]. Board maps to TIM PWM.
 * Demo boards may only store the value for telemetry.
 */
void esc_pwm_set_duty(float duty_0_1);

/** Last commanded duty (optional mirror). */
float esc_pwm_get_duty(void);

#ifdef __cplusplus
}
#endif

#endif /* ESC_PLATFORM_H */
