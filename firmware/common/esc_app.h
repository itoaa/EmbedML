#ifndef ESC_APP_H
#define ESC_APP_H

#ifdef __cplusplus
extern "C" {
#endif

void esc_app_init(void);

/** Call ~every 10 ms from main loop or timer. */
void esc_app_poll(void);

#ifdef __cplusplus
}
#endif

#endif /* ESC_APP_H */
