#include "esc_runtime.h"
#include "esc_platform.h"
#include "esc_smart_log.h"
#include "esc_supervisor.h"

#include <string.h>

static EscSupervisor g_sup;
static EscSmartLogState g_log;
static EscControlOutput g_last;
static char g_json[640];
static uint32_t g_log_div;

void esc_runtime_init(void)
{
    EscSmartLogConfig cfg;

    esc_platform_init();
    esc_supervisor_init(&g_sup);
    esc_smart_log_set_defaults(&cfg);
    cfg.evaluate_dt_ms = 10u;
    esc_smart_log_init(&g_log, &cfg);
    memset(&g_last, 0, sizeof(g_last));
    g_log_div = 0u;
}

const EscControlOutput *esc_runtime_last_output(void)
{
    return &g_last;
}

EscMode esc_runtime_mode(void)
{
    return esc_supervisor_mode(&g_sup);
}

void esc_runtime_clear_fault(void)
{
    esc_supervisor_clear_fault(&g_sup);
}

void esc_runtime_tick(void)
{
    EscLogInputs raw;
    EscLogSampleV1 sample;
    uint32_t now;
    int n;

    memset(&raw, 0, sizeof(raw));
    esc_read_sensors(&raw);
    now = esc_millis();
    raw.ts_ms = now;

    esc_supervisor_step(&g_sup, &raw, now, &g_last);

    /* Actuate */
    esc_pwm_set_duty(g_last.duty);

    /* Reflect control into log path */
    raw.duty = g_last.duty;
    raw.fault = g_last.protect.fault_latched;
    raw.limit_active = g_last.protect.limit_active;
    if (g_last.plant.using_soft_i_out) {
        raw.i_out_a = g_last.plant.i_out_a;
        /* measurement invalid already; keep flags from sense path */
    }
    if (g_last.plant.ood) {
        /* OOD surfaced via limit_active + future flag on sample */
        raw.limit_active = true;
    }

    /* Smart log ~100 Hz max when tick is 1 kHz */
    g_log_div++;
    if (g_log_div < 10u) {
        return;
    }
    g_log_div = 0u;

    raw.campaign_hit = false;
    raw.campaign_id = 0;
    if (!esc_smart_log_evaluate(&g_log, &raw, &sample,
                               esc_device_id(), esc_hw_rev(), esc_fw_rev())) {
        return;
    }
    if (g_last.plant.ood) {
        sample.flags |= ESC_FLAG_OOD;
    }
    if (g_last.plant.using_soft_i_out) {
        sample.flags |= ESC_FLAG_I_OUT_FAIL;
    }
    n = esc_log_format_jsonl(&sample, g_json, sizeof(g_json));
    if (n > 0) {
        esc_uart_write(g_json, (size_t)n);
    }
}
