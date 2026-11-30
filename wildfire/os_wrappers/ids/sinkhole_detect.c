#include "sinkhole_detect.h"
#include "ids_store.h"
#include "helpers/common.h"

#include <stdio.h>

static uint16_t suspect_ids[SINKHOLE_MAX_SUSPECTS];
static uint8_t suspect_count = 0;

// add a suspect to the list if not already present
static void suspect_add(uint16_t id) {
  if (id == 0) {
    return;
  }
  for (uint8_t i = 0; i < suspect_count; i++) {
    if (suspect_ids[i] == id) {
      return;
    }
  }
  if (suspect_count < SINKHOLE_MAX_SUSPECTS) {
    suspect_ids[suspect_count++] = id;
    printf("IDS sinkhole node identifed: node %u\n", id);
  }
}

// get the list of suspects and the total
uint8_t sinkhole_get_suspects(const uint16_t **ids_out) {
  if (ids_out != NULL) {
    *ids_out = suspect_ids;
  }
  return suspect_count;
}


static bool signal_impossible_rank(const struct svelte_record *rec,
                                   uint16_t *min_nbr_rank_out) {
  uint16_t min_nbr = 0xFFFF; // initialize to max value
  // find the minimum rank among nbrs
  for (uint8_t i = 0; i < rec->nbr_count; i++)  {
    if (rec->nbrs[i].rank < min_nbr) {
      min_nbr = rec->nbrs[i].rank;
    }
  }
  *min_nbr_rank_out = min_nbr;

  
  if (rec->nbr_count == 0) {
    return false;
  }
  // check if the node rank is significantly lower than the minimum nbr rank
  return (uint32_t)rec->own_rank + SINKHOLE_MARGIN < min_nbr;
}

static bool signal_impossible_parent(const struct svelte_record *rec,
                                     uint16_t *parent_rank_out) {
  
  const struct svelte_record *parent;
  *parent_rank_out = 0;
  if (rec->parent_id == 0) {
    return false;
  }
  // get the parent record from the store
  parent = ids_store_get(rec->parent_id);

  if (parent == NULL) {
    return false;
  }
  // check if the node rank is lower than the parent rank
  *parent_rank_out = parent->own_rank;
  return rec->own_rank < parent->own_rank;
}


static bool signal_crossvalidated_rank(const struct svelte_record *rec,
                                       uint16_t *min_nbr_rank_out) {
  uint16_t min_nbr = 0xFFFF;
  uint8_t checked = 0;
  
// find the minimum rank among nbrs that are valid and present in store
  for (uint8_t i = 0; i < rec->nbr_count; i++) {
    const struct svelte_record *nbr = ids_store_get(rec->nbrs[i].id);
    if (nbr == NULL || !nbr->valid) {
      continue;
    }
    checked++;
    if (nbr->own_rank < min_nbr) {
      min_nbr = nbr->own_rank;
    }
  }
  *min_nbr_rank_out = min_nbr;

  if (checked == 0) {
    return false;
  }
  // check if node rank is significantly lower than minimum nbr rank
  return (uint32_t)rec->own_rank + SINKHOLE_MARGIN < min_nbr;
}

void sinkhole_detect_run(void) {
  // reset suspects
  for (int i = 0; i < IDS_STORE_MAX; i++) {
    const struct svelte_record *rec = ids_store_at(i);
    if (rec == NULL || !rec->valid) {
      continue;
    }

    uint8_t score = 0;
    uint16_t self_min = 0xFFFF;
    uint16_t xval_min = 0xFFFF;
    uint16_t parent_rank = 0;

    bool bad_parent = signal_impossible_parent(rec, &parent_rank);
    bool bad_xval = signal_crossvalidated_rank(rec, &xval_min);
    bool bad_self = signal_impossible_rank(rec, &self_min);

    if (bad_parent) {
      score += SINKHOLE_WEIGHT_SIGNAL1;
    }
    if (bad_xval) {
      score += SINKHOLE_WEIGHT_SIGNAL3;
    }
    if (bad_self) {
      score += SINKHOLE_WEIGHT_SIGNAL2;
    }

    if (score >= SINKHOLE_SUSPICION_THRESHOLD) {
      uint16_t attacker =
          (bad_parent && !bad_xval && !bad_self) ? rec->parent_id
                                                 : rec->node_id;
      suspect_add(attacker);

      printf("IDS sinkhole-suspicious node %u score %u/%u rank %u parent %u "
             "parent_rank %u\n",
             rec->node_id, score, SINKHOLE_SUSPICION_THRESHOLD, rec->own_rank,
             rec->parent_id, parent_rank);
    }
  }

  if (suspect_count > 0) {
    printf("IDS sinkhole suspects (%u):", suspect_count);
    for (uint8_t i = 0; i < suspect_count; i++) {
      printf(" %u", suspect_ids[i]);
    }
    printf("\n");
  }
}
