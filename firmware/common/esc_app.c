/**
 * Portable app loop: platform sensors → smart log → UART JSONL.
 */
#include "esc_smart_log.h"
#include "esc_platform.h"

#include <string.h>

static EscSmartLogState g_log;
static char g_json_buf[640];

void esc_app_init(void)
{
    EscSmartLogConfig cfg;

    esc_platform_init();
    esc_smart_log_set_defaults(&cfg);
    cfg.evaluate_dt_ms = 10u;
    esc_smart_log_init(&g_log, &cfg);
}

void esc_app_poll(void)
{
    EscLogInputs in;
    EscLogSampleV1 sample;
    int n;

    memset(&in, 0, sizeof(in));
    esc_read_sensors(&in);
    in.ts_ms = esc_millis();
    in.campaign_hit = false;
    in.campaign_id = 0;

    if (!esc_smart_log_evaluate(&g_log, &in, &sample,
                               esc_device_id(), esc_hw_rev(), esc_fw_rev())) {
        return;
    }

    n = esc_log_format_jsonl(&sample, g_json_buf, sizeof(g_json_buf));
    if (n > 0) {
        esc_uart_write(g_json_buf, (size_t)n);
    }
}
