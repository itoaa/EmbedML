/**
 * EmbedML ESC logger — Blue Pill entry point.
 */
#include "esc_app.h"
#include "esc_platform.h"

int main(void)
{
    uint32_t last_poll = 0;

    esc_app_init();

    for (;;) {
        uint32_t now = esc_millis();
        if ((now - last_poll) >= 10u) {
            last_poll = now;
            esc_app_poll();
        }
    }
}
