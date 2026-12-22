#include "status-led.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    led_status s;
    led_status_set(&s,LED_IDLE,100);
    led_output o=led_status_sample(&s,100);
    assert(!o.blue && !o.red && o.green==2);
    assert(led_status_sample(&s,600).green==17);
    assert(led_status_sample(&s,1100).green==64);
    assert(led_status_sample(&s,1600).green==17);
    assert(led_status_sample(&s,2100).green==2);
    led_status_set(&s,LED_BUSY,2300);
    o=led_status_sample(&s,9000);
    assert(o.blue && !o.red && o.green==0);
    led_status_set(&s,LED_SUCCESS,9000);
    o=led_status_sample(&s,10999);
    assert(!o.blue && !o.red && o.green==256);
    assert(led_status_sample(&s,11000).green==2 && s.mode==LED_IDLE);
    assert(led_status_sample(&s,12000).green==64);
    led_status_set(&s,LED_ERROR,13000);
    o=led_status_sample(&s,2000000);
    assert(!o.blue && o.red && o.green==0);
    led_status_set(&s,LED_BUSY,2000001);
    assert(led_status_sample(&s,2000001).blue);
    puts("jpic: status heartbeat, busy, success timeout and error latch passed");
}
