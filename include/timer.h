#ifndef BAREMETAL32_TIMER_H
#define BAREMETAL32_TIMER_H

#include <stdint.h>

void timer_init(uint32_t frequency_hz);
uint32_t timer_ticks(void);

#endif
