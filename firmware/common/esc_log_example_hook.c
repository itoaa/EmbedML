/**
 * Example integration hook — copy pattern into STM32/ESP32 main loop.
 * Not a complete firmware project; shows call order only.
 *
 * Include paths:
 *   -I firmware/common -I shared
 *   (or keep relative include as in esc_smart_log.h)
 */
#include "esc_smart_log.h"

/* Platform provides these */
extern uint32_t platform_millis(void);
extern void platform_uart_write(const char *data, int len);
extern void platform_read_sensors(EscLogInputs *in);

static EscSmartLogState g_log;
static char g_json_buf[512];

void esc_log_app_init(void)
{
    EscSmartLogConfig cfg;
    esc_smart_log_set_defaults(&cfg);
    /* cfg.heartbeat_ms = 1000; */
    esc_smart_log_init(&g_log, &cfg);
}

/**
 * Call every cfg.evaluate_dt_ms (default 10 ms) from a timer or superloop.
 */
void esc_log_app_poll(void)
{
    EscLogInputs in;
    EscLogSampleV1 sample;
    int n;

    platform_read_sensors(&in);
    in.ts_ms = platform_millis();
    /* in.campaign_hit / campaign_id set by future trigger engine */
    in.campaign_hit = false;
    in.campaign_id = 0;

    if (!esc_smart_log_evaluate(&g_log, &in, &sample,
                               "esc-lab-01", "a0", "0.1.0")) {
        return;
    }

    n = esc_log_format_jsonl(&sample, g_json_buf, sizeof(g_json_buf));
    if (n > 0) {
        platform_uart_write(g_json_buf, n);
    }
}
