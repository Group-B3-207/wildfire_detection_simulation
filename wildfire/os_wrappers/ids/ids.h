#ifndef IDS_H
#define IDS_H

#include "contiki.h"
#include <stdint.h>

#define IDS_PORT 7878

struct ids_accusation_msg {
  uint16_t accuser_id;
  uint16_t suspect_id;
};

void ids_watchdog_on_sent_to_parent(uint16_t parent_id);
void ids_watchdog_on_overheard(uint16_t sender_id, uint16_t receiver_id);
uint16_t ids_watchdog_tick(void);

void ids_consensus_on_accusation(uint16_t accuser_id, uint16_t suspect_id);

#endif /* IDS_H */
