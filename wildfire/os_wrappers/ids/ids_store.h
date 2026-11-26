#ifndef IDS_STORE_H
#define IDS_STORE_H

#include "helpers/common.h"
#include "sys/clock.h"
#include <stdbool.h>
#include <stdint.h>

#define IDS_STORE_MAX 64

struct svelte_record {
  bool valid;
  uint16_t node_id;
  uint16_t own_rank;
  uint16_t parent_id;
  uint8_t nbr_count;
  struct ids_nbr nbrs[IDS_MAX_NBRS];
  clock_time_t last_seen;
};

void ids_store_update(const struct packet_ids_report *rep);

const struct svelte_record *ids_store_get(uint16_t node_id);

int ids_store_count(void);

const struct svelte_record *ids_store_at(int index);

#endif /* IDS_STORE_H */
