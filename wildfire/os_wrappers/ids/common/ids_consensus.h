#ifndef IDS_CONSENSUS_H
#define IDS_CONSENSUS_H

#include "contiki.h"
#include <stdint.h>

#define IDS_PORT 7878

struct ids_accusation_msg {
  uint16_t accuser_id;
  uint16_t suspect_id;
};

void ids_consensus_on_accusation(uint16_t accuser_id, uint16_t suspect_id);

#endif /* IDS_CONSENSUS_H */
