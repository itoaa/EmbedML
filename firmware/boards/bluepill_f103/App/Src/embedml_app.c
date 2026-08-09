/**
 * EmbedML entry points for CubeMX-generated main.c
 */
#include "embedml_app.h"
#include "esc_app.h"

void EmbedML_Init(void)
{
    esc_app_init();
}

void EmbedML_Poll(void)
{
    esc_app_poll();
}
