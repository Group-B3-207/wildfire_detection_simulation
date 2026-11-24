#ifndef BLACKHOLE_WATCHDOG_H
#define BLACKHOLE_WATCHDOG_H

#include "contiki.h"
#include <stdint.h>

void ids_watchdog_on_sent_to_parent(uint16_t parent_id);
void ids_watchdog_on_overheard(uint16_t sender_id, uint16_t receiver_id);
uint16_t ids_watchdog_tick(void);
uint8_t ids_watchdog_sampling_active(void);

#endif /* BLACKHOLE_WATCHDOG_H */
