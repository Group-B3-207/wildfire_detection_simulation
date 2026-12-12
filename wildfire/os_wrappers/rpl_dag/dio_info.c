#include "dio_info.h"
#include "logger.h"
#include "sys/ctimer.h"
#include <string.h>

void rpl_timers_dio_reset(const char *str);
int get_neighbor_id(rpl_nbr_t *parent);

static route_t own_route;

static void route_print(void) {
  uint8_t k;
  printf("[ROUTE]: len=%u route=[", own_route.len);
  for (k = 0; k < own_route.len; k++) {
    printf("%u%s", own_route.ids[k], (k + 1 < own_route.len) ? "," : "");
  }
  printf("]\n");
}

void route_note_parent_dio(uint8_t sender_id, const uint8_t *ids, uint8_t len) {
  rpl_nbr_t *parent;
  route_t nr;
  uint8_t n;

  if (node_type != MOTE_TYPE_SENSOR_NODE) {
    return;
  }
  // check if the sender is our parent 
  parent = curr_instance.dag.preferred_parent;
  if (parent == NULL || sender_id != (uint8_t)get_neighbor_id(parent)) {
    return;
  }

  n = len;
  if (n > ROUTE_MAX_LEN - 1) {
    n = ROUTE_MAX_LEN - 1;
  }
  // add our own id to the end of the route
  memcpy(nr.ids, ids, n);
  nr.ids[n] = sender_id;
  nr.len = n + 1;

  // check if the new route is different from our current route
  if (nr.len != own_route.len ||
      memcmp(nr.ids, own_route.ids, nr.len) != 0) {
    memcpy(own_route.ids, nr.ids, nr.len);
    own_route.len = nr.len;
    route_print();
  }
}

const route_t *route_get_own(void) {
  return &own_route;
}

#define SINKHOLE_INSIST_INTERVAL (5 * 60 * CLOCK_SECOND)   /* 5 min */

static struct ctimer insist_timer;


bool version_attack_active = false;

void set_dag_rank(uint16_t _dag_rank) {
    node_rank = _dag_rank;
}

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
