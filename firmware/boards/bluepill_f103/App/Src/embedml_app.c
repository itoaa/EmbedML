/**
 * EmbedML entry points for CubeMX-generated main.c
 *
 * Uses control runtime (1 kHz-class tick + smart log).
 */
#include "embedml_app.h"
#include "esc_runtime.h"

void EmbedML_Init(void)
{
    esc_runtime_init();
}

void EmbedML_Poll(void)
{
    /* Until a 1 kHz timer is wired, poll as fast as main allows.
     * Prefer TIM interrupt → esc_runtime_tick() at ESC_CTRL_HZ. */
    esc_runtime_tick();
}
