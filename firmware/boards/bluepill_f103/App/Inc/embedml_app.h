#ifndef EMBEDML_APP_H
#define EMBEDML_APP_H

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Call once after MX_*_Init() in main (USER CODE BEGIN 2).
 * Does not call HAL_Init / SystemClock — CubeMX main owns that.
 */
void EmbedML_Init(void);

/**
 * Call periodically from the main superloop (e.g. every 10 ms).
 */
void EmbedML_Poll(void);

#ifdef __cplusplus
}
#endif

#endif /* EMBEDML_APP_H */
