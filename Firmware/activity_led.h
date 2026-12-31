#ifndef PROPELER_ACTIVITY_LED_H
#define PROPELER_ACTIVITY_LED_H
#include "pico/types.h"

void activity_led_init(uint cs_pin);
void activity_led_poll(void);

#endif
