// AI generated
#include "dio_info.h"
#include "common.h"
#include "lib/random.h"
#include "logger.h"
#include "sys/clock.h"
#include "sys/ctimer.h"
#include <stdio.h>
#include <string.h>

void rpl_timers_dio_reset(const char *str);
int get_neighbor_id(rpl_nbr_t *parent);
static uint8_t route_has_dup(const route_t *r);

#define SCORE_NEUTRAL 50
#define VERIFIED_MAX 8
#define VR_DECAY_PERIOD_S 600
#define VR_MAX_FAILS 3
#define BASE_PENALTY 10

static route_score_wrapper own_route;
static route_score_wrapper own_backup_route;

static nbr_route_entry_t nbr_route_table[NBR_ROUTE_TABLE_SIZE];

static route_blacklist_entry_t route_blacklist[ROUTE_BLACKLIST_MAX];

uint16_t neighbor_route_amount = 0;

static uint8_t backup_parent_id;

/* ---------- small helpers ---------- */

static uint8_t self_id8(void) {
  return linkaddr_node_addr.u8[LINKADDR_SIZE - 1];
}
#define NBR_COOLDOWN_BASE_S 60
#define NBR_COOLDOWN_MAX_S 1800

static bool w_blocked(const route_score_wrapper *w) {
  return (int32_t)(w->blocked_until - clock_seconds()) > 0;
}

static void w_penalize(route_score_wrapper *w) {
  uint32_t cd;
  uint8_t shift;
  if (w->fails < 255) {
    w->fails++;
  }
  shift = (w->fails - 1 > 5) ? 5 : (w->fails - 1);
  cd = (uint32_t)NBR_COOLDOWN_BASE_S << shift; /* 60, 120, 240, ... */
  if (cd > NBR_COOLDOWN_MAX_S) {
    cd = NBR_COOLDOWN_MAX_S;
  }
  w->blocked_until = clock_seconds() + cd;
}

static void w_reward(route_score_wrapper *w) {
  w->fails = 0;
  w->blocked_until = 0;
}

static uint8_t score_ema(uint8_t s, uint8_t reward) {
  return (uint8_t)((8 * (uint16_t)s + 2 * (uint16_t)reward) / 10);
}

static void nbr_invalidate(uint8_t id, bool backup) {
  nbr_route_entry_t *e = nbr_route_lookup(id);
  if (e == NULL) {
    return;
  }
  if (backup) {
    e->backup_route.route.len = 0;
  } else {
    e->route.route.len = 0;
    e->is_valid = false;
  }
}
static bool route_equal(const route_t *a, const route_t *b) {
  return a->len == b->len && memcmp(a->ids, b->ids, a->len) == 0;
}
static bool route_is_blacklisted(const route_t *r) {
  uint8_t i;
  uint32_t now = clock_seconds();

  for (i = 0; i < ROUTE_BLACKLIST_MAX; i++) {
    route_blacklist_entry_t *e = &route_blacklist[i];

    if (!e->used) {
      continue;
    }

    if ((int32_t)(e->expires - now) <= 0) {
      e->used = false;
      continue;
    }

    if (route_equal(&e->route, r)) {
      return true;
    }
  }

  return false;
}
static void route_blacklist_add(const route_t *r) {
  uint8_t i;
  uint8_t slot = 0;
  uint32_t oldest = 0xffffffff;
  uint32_t now = clock_seconds();

  for (i = 0; i < ROUTE_BLACKLIST_MAX; i++) {
    if (!route_blacklist[i].used ||
        (int32_t)(route_blacklist[i].expires - now) <= 0) {
      slot = i;
      goto insert;
    }

    if (route_blacklist[i].expires < oldest) {
      oldest = route_blacklist[i].expires;
      slot = i;
    }
  }

insert:
  route_blacklist[slot].route = *r;
  route_blacklist[slot].expires = now + ROUTE_QUARANTINE_S;
  route_blacklist[slot].used = true;
}

/* routes are stored as sent: ids[len-1] is the first hop */
static uint8_t first_hop(const route_t *r) { return r->ids[r->len - 1]; }

static uint8_t id_in_route(const route_t *r, uint8_t id) {
  uint8_t i;
  for (i = 0; i < r->len; i++) {
    if (r->ids[i] == id) {
      return 1;
    }
  }
  return 0;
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

/* ---------- neighbor route table ---------- */

nbr_route_entry_t nbr_route_table_index(uint8_t index) {
  return nbr_route_table[index];
}

// Lookup the route of a neighbor with the given id
nbr_route_entry_t *nbr_route_lookup(uint8_t id) {
  uint8_t i;
  if (id == 0) {
    return NULL;
  }
  for (i = 0; i < NBR_ROUTE_TABLE_SIZE; i++) {
    if (nbr_route_table[i].id == id) {
      return &nbr_route_table[i];
    }
  }
  return NULL;
}

// save or update the route of a neighbor with the given id
static void nbr_route_store(uint8_t id, const uint8_t *ids, uint8_t len) {
  nbr_route_entry_t *e;
  route_t r;
  uint8_t i;

  if (id == 0) {
    return;
  }
  if (len >= ROUTE_MAX_LEN) { /* receiver adds one more hop */
    nbr_invalidate(id, false);
    return;
  }
  memset(&r, 0, sizeof(r));
  memcpy(r.ids, ids, len);
  r.len = len;
  r.backup = ROUTE_PREF;

  if (route_has_dup(&r) || id_in_route(&r, self_id8())) {

    nbr_invalidate(id, false);
    return;
  }
  e = nbr_route_lookup(id);
  if (e == NULL) {
    for (i = 0; i < NBR_ROUTE_TABLE_SIZE; i++) {
      if (nbr_route_table[i].id == 0) {
        e = &nbr_route_table[i];
        break;
      }
    }
    if (e == NULL) {

      nbr_invalidate(id, false);
      return;
    }

    memset(e, 0, sizeof(*e));
    e->is_valid = true;
    e->id = id;
    e->route.score = SCORE_NEUTRAL;
    e->route.fails = 0; /* in route_note_neighbor_backup: backup_route */
    e->route.blocked_until = 0;
    e->backup_route.score = SCORE_NEUTRAL;
    neighbor_route_amount++;
  }
  if (!route_equal(&e->route.route, &r)) { /* new route => new score */
    e->route.route = r;
    e->route.score = SCORE_NEUTRAL;
    e->is_valid = true;
  }
}
void route_note_no_route(uint8_t sender_id) {
  nbr_route_entry_t *e = nbr_route_lookup(sender_id);
  if (e != NULL) {
    e->is_valid = false;
    e->route.route.len = 0;
  }
}

void route_note_no_backup(uint8_t sender_id) {
  nbr_route_entry_t *e = nbr_route_lookup(sender_id);
  if (e != NULL) {
    e->backup_route.route.len = 0;
  }
}

void route_note_neighbor_backup(uint8_t sender_id, const uint8_t *ids,
                                uint8_t len) {
  nbr_route_entry_t *e;
  route_t r;

  if (node_type != MOTE_TYPE_SENSOR_NODE || sender_id == 0) {
    nbr_invalidate(sender_id, true);
    return;
  }
  if (len >= ROUTE_MAX_LEN) { /* receiver adds one more hop */
    nbr_invalidate(sender_id, true);
    return;
  }
  memset(&r, 0, sizeof(r));
  memcpy(r.ids, ids, len);
  r.len = len;
  r.backup = ROUTE_BACKUP;

  if (route_has_dup(&r) || id_in_route(&r, self_id8())) {
    nbr_invalidate(sender_id, true);
    return;
  }
  e = nbr_route_lookup(sender_id);
  if (e == NULL) {
    nbr_invalidate(sender_id, true);
    return;
  }
  if (!route_equal(&e->backup_route.route, &r)) {
    e->backup_route.route = r;
    e->backup_route.score = SCORE_NEUTRAL;
    e->is_valid = true;
    w_reward(&e->backup_route);
  }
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

typedef struct {
  route_t route; /* as sent: ids[len-1] is the first hop */
  uint8_t score; /* 0..100 */
  uint8_t fails; /* consecutive failures */
  uint32_t last_update;
  bool used;
} verified_route_t;
static verified_route_t *vr_find(const route_t *r);
static void route_update_backup(void) {
  uint8_t i;
  uint8_t best_id = 0;
  uint8_t pref_id;
  uint16_t best_ov = 0xffff;
  route_t best_route;

  memset(&best_route, 0, sizeof(best_route));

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
        if ((src->len == 0 && !(s == 0 && nbr_route_table[i].is_valid)) ||
            src->len >= ROUTE_MAX_LEN) {
          continue;
        }
        cand = *src;
        cand.ids[cand.len++] = id;
        if (route_has_dup(&cand) || id_in_route(&cand, self_id8()) ||
            route_is_blacklisted(&cand) || vr_find(&cand) != NULL) {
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
    backup_parent_id = 0;
    return;
  }

  if (!route_equal(&own_backup_route.route, &best_route)) {
    uint8_t k;
    backup_parent_id = best_id;
    own_backup_route.score = SCORE_NEUTRAL;
    printf("[ROUTE_BACKUP]: parent=%u route=[", backup_parent_id);
    for (k = 0; k < best_route.len; k++) {
      printf("%u%s", best_route.ids[k], (k + 1 < best_route.len) ? "," : "");
    }
    printf("]\n");
  }

  own_backup_route.route = best_route;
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
  if (len >= ROUTE_MAX_LEN) {
    nbr_invalidate(sender_id, true);
    return;
  }

  memset(&nr, 0, sizeof(nr));
  memcpy(nr.ids, ids, n);
  nr.ids[n] = sender_id;
  nr.len = n + 1;
  nr.backup = ROUTE_PREF;

  if (route_has_dup(&nr) || id_in_route(&nr, self_id8())) {
    return;
  }

  // check if the new route is different from our current route
  if (!route_equal(&nr, &own_route.route)) {
    own_route.route = nr;
    own_route.score = SCORE_NEUTRAL;
    route_print();
  }
}

route_score_wrapper *route_get_own(void) { return &own_route; }

uint8_t route_get_backup_id(void) { return backup_parent_id; }

// get the IP address of the neighbor with the given id, if it exists
uip_ipaddr_t const *ipaddr_from_id(uint8_t id) {
  rpl_nbr_t *nbr;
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
  if (backup_parent_id == 0) {
    return NULL;
  }
  return ipaddr_from_id(backup_parent_id);
}

route_t const *route_get_backup_route(void) { return &own_backup_route.route; }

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

/* ---------- verified route store ---------- */

static verified_route_t verified[VERIFIED_MAX];
static route_t last_critical[2]; /* protected from eviction */
static uint8_t last_critical_n = 0;

/* score with time decay applied, drifting toward neutral */
static uint8_t vr_effective(const verified_route_t *e) {
  int16_t s = e->score;
  uint32_t steps;
  if (s <= SCORE_NEUTRAL) {
    return (uint8_t)s; /* bad evidence doesn't fade */
  }

  steps = (clock_seconds() - e->last_update) / VR_DECAY_PERIOD_S;
  if (steps > 16) {
    steps = 16;
  }
  while (steps--) {
    s = s + (SCORE_NEUTRAL - s) / 10;
  }
  return (uint8_t)s;
}

static bool vr_usable(const verified_route_t *e) {
  return e->used && e->fails < VR_MAX_FAILS &&
         !route_is_blacklisted(&e->route) &&
         ipaddr_from_id(first_hop(&e->route)) != NULL;
}

static verified_route_t *vr_find(const route_t *r) {
  uint8_t i;
  for (i = 0; i < VERIFIED_MAX; i++) {
    if (verified[i].used && route_equal(&verified[i].route, r)) {
      return &verified[i];
    }
  }
  return NULL;
}

static bool vr_protected(const verified_route_t *e) {
  uint8_t i;
  for (i = 0; i < last_critical_n; i++) {
    if (route_equal(&e->route, &last_critical[i])) {
      return true;
    }
  }
  return false;
}

static verified_route_t *vr_alloc(void) {
  verified_route_t *worst = NULL;
  uint8_t i, worst_s = 255;
  for (i = 0; i < VERIFIED_MAX; i++) {
    if (!verified[i].used) {
      return &verified[i];
    }
  }
  for (i = 0; i < VERIFIED_MAX; i++) {
    uint8_t s = vr_effective(&verified[i]);
    if (!vr_protected(&verified[i]) && s < worst_s) {
      worst_s = s;
      worst = &verified[i];
    }
  }
  return worst; /* NULL if everything is protected */
}

static route_t adv_main, adv_backup;
/* Report the outcome of sending a packet over route r.
 * attempts: 0 for the first transmission, 1 for the first retry, ... */
void route_report_result(const route_t *r, bool success, uint8_t attempts) {
  uint8_t reward = success ? (uint8_t)(100 / (attempts + 1)) : 0;
  verified_route_t *v;
  uint8_t i, s;

  if (r->len == 0 || r->len > ROUTE_MAX_LEN) {
    return;
  }

  /* own / backup / neighbor routes keep a score too */
  if (route_equal(&own_route.route, r)) {
    own_route.score = score_ema(own_route.score, reward);
  }
  if (route_equal(&own_backup_route.route, r)) {
    own_backup_route.score = score_ema(own_backup_route.score, reward);
  }
  for (i = 0; i < NBR_ROUTE_TABLE_SIZE; i++) {
    nbr_route_entry_t *e = &nbr_route_table[i];
    if (e->id == 0 || e->id != first_hop(r)) {
      continue;
    }
    for (s = 0; s < 2; s++) {
      route_score_wrapper *w = s == 0 ? &e->route : &e->backup_route;
      bool valid = (s == 0) ? e->is_valid : (w->route.len > 0);

      if (valid && w->route.len + 1 == r->len &&
          memcmp(w->route.ids, r->ids, w->route.len) == 0) {
        w->score = score_ema(w->score, reward);
        if (success) {
          w_reward(w); /* clears fails and cooldown */
        } else {
          w_penalize(w); /* longer cooldown after each failure */
        }
      }
    }
  }

  /* verified store: only a success can add a route */
  v = vr_find(r);
  bool first_verified = true;
  if (v == NULL && success) {
    if (v == NULL && success && !route_is_blacklisted(r)) {
      for (i = 0; i < VERIFIED_MAX; i++) {
        if (verified[i].used) {
          first_verified = false;
        }
      }
      v = vr_alloc();
    }
    if (v != NULL) {
      printf("new verifired route=[");
      for (int u = 0; u < r->len; u++) {
        if (u + 1 == r->len) {
          printf("%u", r->ids[u]);
        } else {
          printf("%u,", r->ids[u]);
        }
      }
      printf("]\n");
      memset(v, 0, sizeof(*v));
      v->route = *r;
      v->score = SCORE_NEUTRAL;
      v->used = true;
      if (first_verified) {
        rpl_timers_dio_reset("First verified route");
      }
    }
  }
  if (v != NULL) {
    v->score = score_ema(vr_effective(v), reward);
    v->last_update = clock_seconds();
    if (success) {
      v->fails = 0;
    } else if (v->fails < 255) {
      v->fails++;
      if (v->fails >= VR_MAX_FAILS) {
        v->used = false;
        route_blacklist_add(&v->route);
        printf("Removed route:[");
        for (int u = 0; u < v->route.len; u++) {
          if (u + 1 == v->route.len) {
            printf("%u", v->route.ids[u]);
          } else {
            printf("%u,", v->route.ids[u]);
          }
        }
        printf("], score=%u\n", v->score);
        if (route_equal(&v->route, &adv_main) ||
            route_equal(&v->route, &adv_backup)) {
          rpl_timers_dio_reset("Advertised route removed");
        }
        return;
      }
    }
  }

  printf("verified routes:\n");
  for (i = 0; i < VERIFIED_MAX; i++) {
    if (verified[i].used) {
      verified_route_t route = verified[i];
      printf("route %u=[", i);
      for (int u = 0; u < route.route.len; u++) {
        if (u + 1 == route.route.len) {
          printf("%u", route.route.ids[u]);
        } else {
          printf("%u,", route.route.ids[u]);
        }
      }
      printf("], score=%u\n", route.score);
    }
  }
}

/* Walks all candidates (verified + neighbor routes). Returns the count; if
 * want >= 0 and out != NULL, the want-th candidate is copied to *out. */
static int route_pool_walk(int want, route_t *out) {
  int count = 0;
  uint8_t i, s;

  for (i = 0; i < VERIFIED_MAX; i++) {
    if (verified[i].used && !route_is_blacklisted(&verified[i].route) &&
        ipaddr_from_id(first_hop(&verified[i].route)) != NULL) {
      if (count == want && out != NULL) {
        *out = verified[i].route;
      }
      count++;
    }
  }
  for (i = 0; i < NBR_ROUTE_TABLE_SIZE; i++) {
    uint8_t id = nbr_route_table[i].id;
    if (id == 0 || ipaddr_from_id(id) == NULL) {
      continue;
    }
    for (s = 0; s < 2; s++) {
      const route_t *src = s == 0 ? &nbr_route_table[i].route.route
                                  : &nbr_route_table[i].backup_route.route;
      route_t cand;
      if ((src->len == 0 && !(s == 0 && nbr_route_table[i].is_valid)) ||
          src->len >= ROUTE_MAX_LEN) {
        continue;
      }
      const route_score_wrapper *w =
          s == 0 ? &nbr_route_table[i].route : &nbr_route_table[i].backup_route;
      if (w_blocked(w)) {
        continue;
      }
      cand = *src;
      cand.ids[cand.len++] = id; /* include the first hop */
      if (route_has_dup(&cand) || id_in_route(&cand, self_id8()) ||
          route_is_blacklisted(&cand) || vr_find(&cand) != NULL) {
        continue;
      }
      if (count == want && out != NULL) {
        *out = cand;
      }
      count++;
    }
  }
  return count;
}

/* Regular packets: two random different routes (or one if only one exists).
 * Returns how many were written to out[]. */
uint8_t route_select_regular(route_t out[2]) {
  int total = route_pool_walk(-1, NULL);
  int a, b;
  uint8_t n = 0;

  if (total == 0) {
    return 0;
  }
  a = random_rand() % total;
  route_pool_walk(a, &out[n++]);
  if (total > 1) {
    b = random_rand() % (total - 1);
    if (b >= a) {
      b++;
    }
    route_pool_walk(b, &out[n]);
    if (!route_equal(&out[0], &out[1])) {
      n++;
    }
  }
  return n;
}

/* Critical packets: best verified route plus the verified route that
 * overlaps least with it. Falls back to own/backup route if needed. */
uint8_t route_select_critical(route_t out[2]) {
  int bi = -1, si = -1;
  int i;
  uint8_t best = 0, bs = 0;
  uint16_t bov = 0xffff;
  uint8_t n = 0;

  for (i = 0; i < VERIFIED_MAX; i++) {
    if (vr_usable(&verified[i])) {
      uint8_t s = vr_effective(&verified[i]);
      if (bi < 0 || s > best) {
        bi = i;
        best = s;
      }
    }
  }
  if (bi >= 0) {
    out[n++] = verified[bi].route;
    for (i = 0; i < VERIFIED_MAX; i++) {
      uint16_t ov;
      uint8_t s;
      if (i == bi || !vr_usable(&verified[i])) {
        continue;
      }
      ov = route_overlap(&verified[i].route, &verified[bi].route);
      s = vr_effective(&verified[i]);
      if (si < 0 || ov < bov || (ov == bov && s > bs)) {
        si = i;
        bov = ov;
        bs = s;
      }
    }
    if (si >= 0) {
      out[n++] = verified[si].route;
    }
  }

  /* fallbacks while fewer than two verified routes exist */
  if (n < 2 && own_route.route.len > 0 &&
      !route_is_blacklisted(&own_route.route) &&
      ipaddr_from_id(first_hop(&own_route.route)) != NULL &&
      (n == 0 || !route_equal(&out[0], &own_route.route))) {
    out[n++] = own_route.route;
  }
  if (n < 2 && own_backup_route.route.len > 0 &&
      !route_is_blacklisted(&own_backup_route.route) &&
      ipaddr_from_id(first_hop(&own_backup_route.route)) != NULL &&
      (n == 0 || !route_equal(&out[0], &own_backup_route.route))) {
    out[n++] = own_backup_route.route;
  }

  last_critical_n = n;
  for (i = 0; i < n; i++) {
    last_critical[i] = out[i];
  }
  return n;
}
#define ADV_REFRESH_S                                                          \
  300 /* keep adverts stable; neighbors reset scores on change */

// static uint32_t adv_time;
// static bool adv_set = false;

/*
static bool adv_still_ok(const route_t *r) {
  verified_route_t *v;
  if (r->len == 0) {
    return true;
  }
  v = vr_find(r);
  if (v != NULL) {
    return vr_usable(v);
  }
  return (route_equal(r, &own_route.route) ||
          route_equal(r, &own_backup_route.route)) &&
         !route_is_blacklisted(r) && ipaddr_from_id(first_hop(r)) != NULL;
}
*/
#define ADV_BOOT_S 1200

static void adv_refresh(void) {
  int cand[VERIFIED_MAX];
  int n = 0, i, k, m = -1, b = -1;
  uint16_t bov = 0xffff;
  bool bsame = true;
  uint8_t floor = SCORE_NEUTRAL;

  for (;;) { /* good routes first, then any */
    n = 0;
    for (i = 0; i < VERIFIED_MAX; i++) {
      if (vr_usable(&verified[i]) && vr_effective(&verified[i]) >= floor) {
        cand[n++] = i;
      }
    }
    if (n > 0 || floor == 0) {
      break;
    }
    floor = 0;
  }

  memset(&adv_main, 0, sizeof(adv_main));
  memset(&adv_backup, 0, sizeof(adv_backup));

  if (n > 0) {
    m = cand[random_rand() % n];
    adv_main = verified[m].route;
    for (k = 0; k < n; k++) {
      uint16_t ov;
      bool same_gw;
      i = cand[k];
      if (i == m) {
        continue;
      }
      same_gw = verified[i].route.ids[0] == verified[m].route.ids[0];
      ov = route_overlap(&verified[i].route, &verified[m].route);
      if (b < 0 || (bsame && !same_gw) || (same_gw == bsame && ov < bov)) {
        b = i;
        bov = ov;
        bsame = same_gw;
      }
    }
    if (b >= 0) {
      adv_backup = verified[b].route;
    }
  } else if (clock_seconds() < ADV_BOOT_S) { /* warm-up only */
    adv_main = own_route.route;
    adv_backup = own_backup_route.route;
  }
}
const route_t *route_get_adv_main(void) {
  adv_refresh();
  return &adv_main;
}

const route_t *route_get_adv_backup(void) {
  adv_refresh();
  return &adv_backup;
}

/* ---------- attack helpers ---------- */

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
