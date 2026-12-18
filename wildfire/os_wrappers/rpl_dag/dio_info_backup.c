
#include "common.h"
#include "dio_info.h"
#include "logger.h"
#include "sys/ctimer.h"
#include <stdio.h>
#include <string.h>

void rpl_timers_dio_reset(const char *str);
int get_neighbor_id(rpl_nbr_t *parent);
static uint8_t route_has_dup(const route_t *r);

static route_score_wrapper own_route;
static route_score_wrapper own_backup_route;

static nbr_route_entry_t nbr_route_table[NBR_ROUTE_TABLE_SIZE];

uint16_t neighbor_route_amount = 0;

nbr_route_entry_t nbr_route_table_index(uint8_t index) {
  return nbr_route_table[index];
}

// Lookup the route of a neighbor with the given id
nbr_route_entry_t *nbr_route_lookup(uint8_t id) {
  uint8_t i;
  for (i = 0; i < NBR_ROUTE_TABLE_SIZE; i++) {
    if (nbr_route_table[i].id == id) {
      return &nbr_route_table[i];
    }
  }
  return NULL;
}

static uint8_t id_in_route(const route_t *r, uint8_t id) {
  uint8_t i;
  for (i = 0; i < r->len; i++) {
    if (r->ids[i] == id) {
      return 1;
    }
  }
  return 0;
}

// save or update the route of a neighbor with the given id
static void nbr_route_store(uint8_t id, const uint8_t *ids, uint8_t len) {
  nbr_route_entry_t *e;

  uint8_t i;

  if (id == 0) {
    return;
  }

  route_t r;
  memcpy(r.ids, ids, len);
  r.len = len;

  if (route_has_dup(&r) || id_in_route(&r, node_id)) {
    return;
  }
  // check if the neighbor already has a route entry
  e = nbr_route_lookup(id);
  // if not found, find an empty slot to store the new route
  if (e == NULL) {
    neighbor_route_amount += 1;
    for (i = 0; i < NBR_ROUTE_TABLE_SIZE; i++) {
      if (nbr_route_table[i].id == 0) {

        e = &nbr_route_table[i];
        break;
      }
    }
  }
  if (e == NULL) {
    return;
  }
  if (len > ROUTE_MAX_LEN) {
    len = ROUTE_MAX_LEN;
  }
  e->id = id;
  memcpy(e->route.route.ids, ids, len);
  e->route.route.len = len;
  e->route.route.backup = ROUTE_PREF;
}

static void route_print(void) {
  uint8_t k;
  printf("[ROUTE]: len=%u route=[", own_route.route.len);
  for (k = 0; k < own_route.route.len; k++) {
    printf("%u%s", own_route.route.ids[k],
           (k + 1 < own_route.route.len) ? "," : "");
  }

  printf("]\n");
}

#define BASE_PENALTY 10

static uint8_t backup_parent_id;

// check if the id is in the route
// check how much nodes are in both routes
static uint16_t route_overlap(const route_t *a, const route_t *b) {
  uint16_t score = 0;
  uint8_t i;
  for (i = 0; i < a->len; i++) {
    if (id_in_route(b, a->ids[i])) {
      score += (i == 0) ? BASE_PENALTY : 1;
    }
  }
  return score;
}

static void route_update_backup(void) {
  uint8_t i;
  uint8_t best_id = 0;
  uint8_t pref_id;
  uint16_t best_ov = 0xffff;
  route_t best_route;
  uint8_t self_id = linkaddr_node_addr.u8[LINKADDR_SIZE - 1];

  best_route.len = 0;

  if (own_route.route.len > 0) {
    pref_id = own_route.route.ids[own_route.route.len - 1];

    for (i = 0; i < NBR_ROUTE_TABLE_SIZE; i++) {
      uint8_t s;
      uint8_t id = nbr_route_table[i].id;
      if (id == 0 || id == pref_id) {
        continue;
      }
      for (s = 0; s < 2; s++) {
        route_t cand;
        uint16_t ov;
        const route_t *src = (s == 0) ? &nbr_route_table[i].route.route
                                      : &nbr_route_table[i].backup_route.route;
        if (src->len >= ROUTE_MAX_LEN) {
          continue;
        }
        if (src->len == 0) {
          continue;
        }
        cand = *src;
        cand.ids[cand.len] = id;
        cand.len++;
        if (route_has_dup(&cand) || id_in_route(&cand, self_id)) {
          continue;
        }
        ov = route_overlap(&cand, &own_route.route);
        if (ov < best_ov ||
            (ov == best_ov && best_id != 0 && cand.len < best_route.len)) {
          best_ov = ov;
          best_id = id;
          best_route = cand;
        }
      }
    }
  }
  if (best_id == 0) {
    own_backup_route.route.len = 0;
    memset(own_backup_route.route.ids, 0, sizeof(own_backup_route.route.ids));
    return;
  }

  if (memcmp(&own_backup_route.route.ids, &best_route.ids, ROUTE_MAX_LEN)) {
    uint8_t k;
    backup_parent_id = best_id;
    printf("[ROUTE_BACKUP]: parent=%u route=[", backup_parent_id);
    for (k = 0; k < best_route.len; k++) {
      printf("%u%s", best_route.ids[k], (k + 1 < best_route.len) ? "," : "");
    }
    printf("]\n");
  }

  own_backup_route.route = best_route;
}

static uint8_t route_has_dup(const route_t *r) {
  uint8_t i, j;
  for (i = 0; i < r->len; i++) {
    for (j = i + 1; j < r->len; j++) {
      if (r->ids[i] == r->ids[j]) {
        return 1;
      }
    }
  }
  return 0;
}

//
void route_note_parent_dio(uint8_t sender_id, const uint8_t *ids, uint8_t len) {
  rpl_nbr_t *parent;
  route_t nr;
  uint8_t n;

  if (node_type != MOTE_TYPE_SENSOR_NODE) {
    return;
  }

  nbr_route_store(sender_id, ids, len);
  route_update_backup();

  // check if the sender is our parent
  parent = curr_instance.dag.preferred_parent;
  if (parent == NULL || sender_id != (uint8_t)get_neighbor_id(parent)) {
    return;
  }

  n = len;
  if (n > ROUTE_MAX_LEN - 1) {
    n = ROUTE_MAX_LEN - 1;
  }

  memcpy(nr.ids, ids, n);
  nr.ids[n] = sender_id;
  nr.len = n + 1;

  if (route_has_dup(&nr)) {
    return;
  }

  // check if the new route is different from our current route
  if (nr.len != own_route.route.len ||
      memcmp(nr.ids, own_route.route.ids, nr.len) != 0) {
    memcpy(own_route.route.ids, nr.ids, nr.len);
    own_route.route.len = nr.len;
    route_print();
  }
}

route_score_wrapper *route_get_own(void) { return &own_route; }

uint8_t route_get_backup_id(void) { return backup_parent_id; }

// get the IP address of the backup parent, if it exists
uip_ipaddr_t const *ipaddr_from_id(uint8_t id) {
  rpl_nbr_t *nbr;
  if (backup_parent_id == 0) {
    return NULL;
  }
  for (nbr = nbr_table_head(rpl_neighbors); nbr != NULL;
       nbr = nbr_table_next(rpl_neighbors, nbr)) {
    const linkaddr_t *ll = rpl_neighbor_get_lladdr(nbr);
    if (ll != NULL && (uint8_t)ll->u8[LINKADDR_SIZE - 1] == id) {
      return rpl_neighbor_get_ipaddr(nbr);
    }
  }
  return NULL;
}
uip_ipaddr_t const *route_get_backup_ipaddr(void) {
  return ipaddr_from_id(backup_parent_id);
}

route_t const *route_get_backup_route(void) { return &own_backup_route.route; }

void route_note_neighbor_backup(uint8_t sender_id, const uint8_t *ids,
                                uint8_t len) {
  nbr_route_entry_t *e;
  if (node_type != MOTE_TYPE_SENSOR_NODE || sender_id == 0) {
    return;
  }

  route_t r;
  memcpy(r.ids, ids, len);
  r.len = len;

  if (route_has_dup(&r) || id_in_route(&r, node_id)) {
    return;
  }
  e = nbr_route_lookup(sender_id);
  if (e == NULL) {
    return;
  }
  if (len > ROUTE_MAX_LEN) {
    len = ROUTE_MAX_LEN;
  }
  memcpy(e->backup_route.route.ids, ids, len);
  e->backup_route.route.len = len;
  e->backup_route.route.backup = ROUTE_BACKUP;
}

const route_t *route_of_neighbor(uint8_t id) {
  nbr_route_entry_t *e = nbr_route_lookup(id);
  return e != NULL ? &e->route.route : NULL;
}

uint8_t neighbor_parent_count(uint8_t id) {
  uint8_t i;
  uint8_t count = 0;
  for (i = 0; i < NBR_ROUTE_TABLE_SIZE; i++) {
    if (nbr_route_table[i].id != 0 && nbr_route_table[i].route.route.len > 0 &&
        nbr_route_table[i].route.route.ids[nbr_route_table[i].route.route.len -
                                           1] == id) {
      count++;
    }
  }
  return count;
}

#define SINKHOLE_INSIST_INTERVAL (5 * 60 * CLOCK_SECOND) /* 5 min */

static struct ctimer insist_timer;

bool version_attack_active = false;

void set_dag_rank(uint16_t _dag_rank) { node_rank = _dag_rank; }

static void insist_cb(void *ptr) {
  if (sinkhole_active) {
    rpl_timers_dio_reset("Sinkhole insist");
    ctimer_reset(&insist_timer);
  }
}

void set_sinkhole(bool _sinkhole_active) {
  sinkhole_active = _sinkhole_active;

  if (_sinkhole_active) {
    set_dag_rank(128);
    rpl_timers_dio_reset("Sinkhole activated");
    ctimer_set(&insist_timer, SINKHOLE_INSIST_INTERVAL, insist_cb, NULL);
  } else {
    ctimer_stop(&insist_timer);
    rpl_timers_dio_reset("Sinkhole deactivated");
  }
}

void set_version_attack(bool _active) {
  version_attack_active = _active;
  rpl_timers_dio_reset("Version attack");
}
