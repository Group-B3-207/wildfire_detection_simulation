#include "ids_store.h"

#include <assert.h>
#include <string.h>

static struct svelte_record
    records[IDS_STORE_MAX]; // Array to hold the IDS ranks, nbrs, parents
                            // records

// Find a slot for the given id
static struct svelte_record *find_slot(uint16_t node_id) {
  struct svelte_record *free_slot = NULL;
  for (int i = 0; i < IDS_STORE_MAX; i++) {
    if (records[i].valid && records[i].node_id == node_id) {
      return &records[i];
    }
    if (free_slot == NULL && !records[i].valid) {
      free_slot = &records[i];
    }
  }
  return free_slot;
}

// Update for a given id with the new data
void ids_store_update(const struct packet_ids_report *rep) {
  struct svelte_record *rec;

  if (rep == NULL) {
    return;
  }

  rec = find_slot(rep->header.node_id);
  if (rec == NULL) {
    return;
  }

  rec->valid = true;
  rec->node_id = rep->header.node_id;
  rec->own_rank = rep->own_rank;
  rec->parent_id = rep->parent_id;
  assert(rep->nbr_count <= IDS_MAX_NBRS);
  memcpy(rec->nbrs, rep->nbrs,
         sizeof(rec->nbrs)); // Copy the neighbor information
  rec->last_seen = clock_time();
}

// Get the record for a given id
const struct svelte_record *ids_store_get(uint16_t node_id) {
  for (int i = 0; i < IDS_STORE_MAX; i++) {
    if (records[i].valid && records[i].node_id == node_id) {
      return &records[i];
    }
  }
  return NULL;
}

int ids_store_count(void) {
  int count = 0;
  for (int i = 0; i < IDS_STORE_MAX; i++) {
    if (records[i].valid) {
      count++;
    }
  }
  return count;
}

const struct svelte_record *ids_store_at(int index) {
  if (index < 0 || index >= IDS_STORE_MAX) {
    return NULL;
  }
  return &records[index];
}
