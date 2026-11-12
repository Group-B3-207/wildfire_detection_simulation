#ifndef IDS_H
#define IDS_H

#include "contiki.h"
#include <stdint.h>

void ids_watchdog_on_sent_to_parent(uint16_t parent_id);
void ids_watchdog_on_overheard(uint16_t sender_id);
void ids_watchdog_tick(void);

#endif /* IDS_H */
