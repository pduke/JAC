/* JAC - Paul Duke - MIT. No GPIO, delays or dynamic allocation. */
#include "status-led.h"
void led_status_set(led_status *status, led_mode mode, uint64_t now) {
    status->mode=mode;
    status->since_ms=now;
    status->activity=false;
}
uint16_t led_status_progress(led_status *status) {
    if (status->mode!=LED_BUSY) return 0;
    status->activity=!status->activity;
    return status->activity?128:0;
}
led_output led_status_sample(led_status *status, uint64_t now) {
    uint64_t elapsed=now-status->since_ms;
    if (status->mode==LED_SUCCESS && elapsed>=2000) {
        led_status_set(status,LED_IDLE,status->since_ms+2000);
        elapsed=now-status->since_ms;
    }
    switch (status->mode) {
    case LED_BUSY: return (led_output){true,false,status->activity?128:0};
    case LED_ERROR: return (led_output){false,true,0};
    case LED_SUCCESS: return (led_output){false,false,256};
    default: {
        /* Two-second breathing cycle, gentle 1..25% brightness. */
        uint32_t phase=(uint32_t)(elapsed%2000u);
        uint32_t ramp=phase<=1000u?phase:2000u-phase;
        return (led_output){false,false,(uint16_t)(2u+62u*ramp*ramp/1000000u)};
    }
    }
}
