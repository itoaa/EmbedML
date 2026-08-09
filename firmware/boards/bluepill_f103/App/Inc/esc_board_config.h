/**
 * Board compile-time options (CubeIDE: add App/Inc to include path).
 */
#ifndef ESC_BOARD_CONFIG_H
#define ESC_BOARD_CONFIG_H

/* 1 = synthetic ESC signals for pipeline bring-up (default).
 * 0 = use real measurements (fill esc_read_sensors for hardware). */
#ifndef DEMO_SENSORS
#define DEMO_SENSORS 1
#endif

#define ESC_DEVICE_ID "esc-bluepill-01"
#define ESC_HW_REV    "bluepill-f103"
#define ESC_FW_REV    "0.3.0-cube"

/** Active-low LED on Blue Pill PC13 */
#define ESC_LED_GPIO_Port GPIOC
#define ESC_LED_Pin       GPIO_PIN_13

#endif /* ESC_BOARD_CONFIG_H */
