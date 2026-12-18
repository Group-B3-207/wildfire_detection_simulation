#include "contiki.h"
#include "helpers/common.h"
#include "helpers/crypto.h"
#include "helpers/logger.h"
#include "helpers/packet_auth.h"
#include "helpers/stb_ds.h"
#include "net/ipv6/simple-udp.h"
#include "net/ipv6/uip.h"
#include "net/netstack.h"
#include "net/routing/routing.h"
#include "os_wrappers/ids/ids_store.h"
#include "os_wrappers/registry/node_registry.h"
#include "uip.h"
#include <assert.h>
#include <stdint.h>

#include "helpers/ack_logger.h"
#include "helpers/ack_route.h"
#include "net/ipv6/uip-ds6-route.h"
#include "sys/clock.h"
#include "sys/etimer.h"
#include <stdbool.h>
#include <string.h>

#include <stdio.h> /* For printf() */
/*---------------------------------------------------------------------------*/
PROCESS(wildfire_central_server, "Central server process");
AUTOSTART_PROCESSES(&wildfire_central_server);
/*---------------------------------------------------------------------------*/

static struct simple_udp_connection udp_conn;
static struct simple_udp_connection ack_conn;

static route_t *seen_routes = NULL;

#define SEEN_IDS_PER_NODE 16 /* recent package IDs kept per node */

typedef struct {
  uint16_t node;
  uint16_t ids[SEEN_IDS_PER_NODE];
  uint8_t count; /* valid entries in ids[] */
  uint8_t head;  /* next slot to overwrite */
} seen_entry_t;

static seen_entry_t *seen_nodes = NULL; /* stb_ds dynamic array */

static seen_entry_t *seen_find(uint16_t node) {
  ptrdiff_t i;
  for (i = 0; i < arrlen(seen_nodes); i++) {
    if (seen_nodes[i].node == node) {
      return &seen_nodes[i];
    }
  }
  return NULL;
}

__attribute__((unused)) static bool seen_recently(uint16_t node, uint16_t package_id) {
  seen_entry_t *e = seen_find(node);
  uint8_t i;

  if (e == NULL) {
    return false;
  }
  for (i = 0; i < e->count; i++) {
    if (e->ids[i] == package_id) {
      return true;
    }
  }
  return false;
}

__attribute__((unused)) static void remember(uint16_t node, uint16_t package_id) {
  seen_entry_t *e = seen_find(node);
  uint8_t i;

  if (e == NULL) {
    seen_entry_t fresh;
    memset(&fresh, 0, sizeof(fresh));
    fresh.node = node;
    arrput(seen_nodes, fresh);
    e = &seen_nodes[arrlen(seen_nodes) -
                    1]; /* pointer valid until next arrput */
  }

  for (i = 0; i < e->count; i++) {
    if (e->ids[i] == package_id) { /* already stored */
      return;
    }
  }
  e->ids[e->head] = package_id;
  e->head = (e->head + 1) % SEEN_IDS_PER_NODE;
  if (e->count < SEEN_IDS_PER_NODE) {
    e->count++;
  }
}

static bool route_equal(route_t const *a, route_t const *b) {
  uint8_t i;
  if (a->len != b->len) {
    return false;
  }
  for (i = 0; i < a->len; i++) {
    if (a->ids[i] != b->ids[i]) {
      return false;
    }
  }
  return true;
}

__attribute__((unused)) static bool central_route_seen(route_t const *r) {
  ptrdiff_t i;
  for (i = 0; i < arrlen(seen_routes); i++) {
    if (route_equal(&seen_routes[i], r)) {
      return true;
    }
  }
  return false;
}

/*
static void central_route_store(uint8_t src_node, route_t const *r) {
  uint8_t k;
  if (r->len == 0 || central_route_seen(r)) {
    return;
  }
  arrput(seen_routes, *r);
  printf("[CNEWROUTE]: node=%u route=[", src_node);
  for (k = 0; k < r->len; k++) {
    printf("%u%s", r->ids[k], (k + 1 < r->len) ? "," : "");
  }
  printf("] total=%lu\n", arrlen(seen_routes));
}
*/

// build and send an ack for a received packet.
/*
static void send_ack(const struct packet_header *rx_hdr, const route_t *path_in,
                     const uip_ipaddr_t *dest) {
  node_info_t info = registry_lookup(rx_hdr->node_id); // the sensor's key 
  struct packet_acknowledgement ack;
  uint8_t path[ROUTE_MAX_LEN + 1];
  uint8_t n = 0, i;

  if (!info.present) {
    return;
  }

  // path = reported route (minus the server itself), then the sensor.
  if (path_in != NULL) {
    for (i = 0; i < path_in->len && n < ROUTE_MAX_LEN; i++) {
      if (path_in->ids[i] != (uint8_t)node_id) {
        path[n++] = path_in->ids[i];
      }
    }
  }
  path[n++] = (uint8_t)rx_hdr->node_id;

  // fixed part of the ack.
  memset(&ack, 0, sizeof(ack));
  ack.header.packet_type = PACKET_TYPE_ACKNOWLEDGEMENT;
  ack.header.node_id = node_id;
  ack.header.package_id = rx_hdr->package_id;
  ack.acked_seq = rx_hdr->package_id;
  if (path_in != NULL) {
    ack.org_route = *path_in;
  }

  // one layer per node on the path, each wrapped with that node's key.
  for (i = 0; i < n; i++) {
    node_info_t hi = registry_lookup(path[i]);
    if (!hi.present) {
      return; // unknown node on the path: cannot build the ack 
    }
    ack_hop_build(&ack.hops[i], hi.node_key, rx_hdr->package_id, i,
                  (i + 1 < n) ? path[i + 1] : 0);
  }
  ack.hop = 0;

  // end-to-end protection with the sensor's key.
  {
    uint8_t *abuf = (uint8_t *)&ack;
    uint16_t ahoff = sizeof(struct packet_header);
    uint16_t aaoff = offsetof(struct packet_acknowledgement, auth);
    crypto_xor(info.node_key, ack.header.package_id, abuf + ahoff,
               aaoff - ahoff);
    uint16_t askip = offsetof(struct packet_header, packet_type);
    ack.auth = crypto_tag(info.node_key, abuf + askip, aaoff - askip);
  }

  // send to the first node on the path, or fall back to normal RPL.
  {
    uip_ipaddr_t first;
    if (!addr_of_id(path[0], &first)) {
      APP_LOG_INFO(
          log_ack_dropped(node_type, rx_hdr->package_id, "no_route_to_first"));
      return;
    }
    APP_LOG_INFO(log_ack_sent(node_type, rx_hdr->package_id, &first));
    simple_udp_sendto_port(&ack_conn, &ack, sizeof(ack), &first, ACK_PORT);
  }
  (void)dest;
}
#include <stddef.h>

#define PROVEN_WINDOW_S 300  /* a success this recent counts as "proof" */
#define OK_CAP 10000         /* cap on forwarding evidence per node */
#define PENDING_WINDOW_S 10  /* how long to wait for the second copy */
#define SUSPECT_THRESHOLD 40 /* suspicion (0..99) that is flagged */

/* ---- per node statistics ---- */
typedef struct {
  uint8_t id;
  uint8_t s;
  uint32_t fail_w; /* blame; 1000 = one failure fully blamed on the node */
  uint32_t ok_w;   /* forwarding evidence; 1000 per success, capped */
  uint16_t ok_events;
  uint16_t fail_events;
  uint32_t last_ok; /* clock_seconds() of last proof, 0 = never */
} node_stat_t;

static node_stat_t *node_stats = NULL;

/* The pointer is only valid until the next call that can add a node. */
static node_stat_t *node_stat_get(uint8_t id) {
  ptrdiff_t i;
  node_stat_t fresh;

  for (i = 0; i < arrlen(node_stats); i++) {
    if (node_stats[i].id == id) {
      return &node_stats[i];
    }
  }
  memset(&fresh, 0, sizeof(fresh));
  fresh.id = id;
  arrput(node_stats, fresh);
  return &node_stats[arrlen(node_stats) - 1];
}

/* ---- per route statistics (keyed by source + route as sent) ---- */
typedef struct {
  uint8_t src;
  route_t route;
  uint16_t ok;
  uint16_t fail;
  uint32_t last_seen;
} route_stat_t;

static route_stat_t *route_stats = NULL;

static route_stat_t *route_stat_get(uint8_t src, const route_t *r) {
  ptrdiff_t i;
  route_stat_t fresh;

  for (i = 0; i < arrlen(route_stats); i++) {
    if (route_stats[i].src == src && route_equal(&route_stats[i].route, r)) {
      return &route_stats[i];
    }
  }
  memset(&fresh, 0, sizeof(fresh));
  fresh.src = src;
  fresh.route = *r;
  arrput(route_stats, fresh);
  return &route_stats[arrlen(route_stats) - 1];
}

/* One outcome for one route.
 * Success: every node on the route forwarded the packet, so all of them get
 *          evidence of innocence and some of their old blame is forgiven.
 * Failure: one node on the route probably dropped it. The blame is shared
 *          between the nodes on the route, and nodes that proved themselves
 *          recently get a smaller share. The source itself is never blamed. */

/* 0..99: share of the evidence about a node that points to failure */
static uint8_t node_suspicion(const node_stat_t *n) {
  uint32_t denom = n->fail_w + n->ok_w + 1000;
  return (uint8_t)(100 * n->fail_w / denom);
}
static void route_event(uint8_t src, const route_t *r, bool ok) {
  uint32_t now = clock_seconds();
  route_stat_t *rs = route_stat_get(src, r);
  uint8_t i;

  if (ok) {
    rs->ok++;
  } else {
    rs->fail++;
  }
  rs->last_seen = now;

  if (ok) {
    for (i = 0; i < r->len; i++) {
      node_stat_t *n;
      if (r->ids[i] == src) {
        continue;
      }
      n = node_stat_get(r->ids[i]);
      n->ok_events++;
      n->last_ok = now;
      n->ok_w += 1000;
      if (n->ok_w > OK_CAP) {
        n->ok_w = OK_CAP;
      }
      n->fail_w -= n->fail_w / 10;
    }
  } else {
    uint32_t w[ROUTE_MAX_LEN];
    uint32_t total = 0;
    int top = -1;
    uint8_t top_s = 0;

    for (i = 0; i < r->len; i++) {
      w[i] = 0;
      if (r->ids[i] != src) {
        node_stat_t *n = node_stat_get(r->ids[i]);
        uint8_t s = node_suspicion(n);
        w[i] = (n->last_ok != 0 && (now - n->last_ok) < PROVEN_WINDOW_S) ? 20
                                                                         : 100;
        if (s > top_s) {
          top_s = s;
          top = i;
        }
      }
    }
    /* a confirmed suspect on the route explains the failure */
    if (top >= 0 && top_s >= SUSPECT_THRESHOLD) {
      w[top] *= 10;
    }
    for (i = 0; i < r->len; i++) {
      total += w[i];
    }
    if (total == 0) {
      return;
    }
    for (i = 0; i < r->len; i++) {
      node_stat_t *n;
      uint32_t share;
      if (w[i] == 0) {
        continue;
      }
      share = 1000 * w[i] / total;
      n = node_stat_get(r->ids[i]);
      n->fail_w += share;
      n->fail_events++;
      n->ok_w -= n->ok_w * share / 8000; /* scaled by the blame it got */
    }
  }
}

/* ---- pairing the copies of one transmission ----
 * Each copy carries its own route and the route of the other copy. When one
 * copy arrives and the other does not within PENDING_WINDOW_S, the missing
 * route gets a failure. */
typedef struct {
  uint16_t node;
  uint16_t pkt;
  route_t exp[2];
  bool arrived[2];
  uint8_t n;
  uint32_t deadline;
} pending_t;

static pending_t *pending = NULL;

static void on_processed_arrival(uint16_t node, uint16_t pkt,
                                 const route_t *route, const route_t *alt) {
  ptrdiff_t i;
  pending_t p;

  for (i = 0; i < arrlen(pending); i++) {
    pending_t *q = &pending[i];
    uint8_t k;
    if (q->node != node || q->pkt != pkt) {
      continue;
    }
    for (k = 0; k < q->n; k++) {
      if (route_equal(&q->exp[k], route)) {
        if (!q->arrived[k]) {
          q->arrived[k] = true;
          route_event((uint8_t)node, route, true);
        }
        return;
      }
    }
  }

  /* first copy of a transmission */
  memset(&p, 0, sizeof(p));
  p.node = node;
  p.pkt = pkt;
  p.exp[0] = *route;
  p.arrived[0] = true;
  p.n = 1;
  if (alt != NULL && alt->len > 0 && !route_equal(alt, route)) {
    p.exp[1] = *alt;
    p.n = 2;
  }
  p.deadline = clock_seconds() + PENDING_WINDOW_S;
  arrput(pending, p);
  route_event((uint8_t)node, route, true);
}

/* call periodically */
static void check_pending(void) {
  uint32_t now = clock_seconds();
  ptrdiff_t i;

  for (i = arrlen(pending) - 1; i >= 0; i--) {
    pending_t *q = &pending[i];
    uint8_t k;
    if ((int32_t)(now - q->deadline) < 0) {
      continue;
    }
    for (k = 0; k < q->n; k++) {
      if (!q->arrived[k]) {
        printf("[MISSING]: node=%u pkt=%u route len=%u\n", q->node, q->pkt,
               q->exp[k].len);
        route_event((uint8_t)q->node, &q->exp[k], false);
      }
    }
    arrdel(pending, i);
  }
}

static void sort_node_stats() {
  bool swapped = true;

  node_stat_t a;
  node_stat_t b;
  while (swapped) {
    swapped = false;
    for (int i = 0; i < arrlen(node_stats) - 1; i++) {
      a = node_stats[i];
      b = node_stats[i + 1];
      if (a.s < b.s) {
        swapped = true;
        node_stats[i] = b;
        node_stats[i + 1] = a;
      }
    }
  }
}

#define REPORT_MIN_LINES 5
static void suspicion_report(void) {
  ptrdiff_t i;
  uint32_t now = clock_seconds();
  int printed = 0;

  for (i = 0; i < arrlen(node_stats); i++) {
    node_stats[i].s = node_suspicion(&node_stats[i]);
  }
  sort_node_stats();

  for (i = 0; i < arrlen(node_stats); i++) {
    const node_stat_t *n = &node_stats[i];
    bool flagged = n->s >= SUSPECT_THRESHOLD;

    if (!flagged) {
      break; /* sorted, so nothing further down is flagged either */
    }
    printf("[SUSPECT]: node=%u suspicion=%u ok=%u fail=%u last_ok_age=%lus%s\n",
           n->id, n->s, n->ok_events, n->fail_events,
           n->last_ok ? (unsigned long)(now - n->last_ok) : 0UL,
           flagged ? " FLAGGED" : "");
    printed++;
  }

  for (i = printed; i < printed + REPORT_MIN_LINES; i++) {
    const node_stat_t *n = &node_stats[i];
    bool flagged = n->s >= SUSPECT_THRESHOLD;

    printf("[SUSPECT]: node=%u suspicion=%u ok=%u fail=%u last_ok_age=%lus%s\n",
           n->id, n->s, n->ok_events, n->fail_events,
           n->last_ok ? (unsigned long)(now - n->last_ok) : 0UL,
           flagged ? " FLAGGED" : "");
  }
  /*
  for (i = 0; i < arrlen(route_stats); i++) {
    const route_stat_t *r = &route_stats[i];
    uint8_t k;
    if (r->fail == 0) {
      continue;
    }
    printf("[RSTAT]: src=%u route=[", r->src);
    for (k = 0; k < r->route.len; k++) {
      printf("%u%s", r->route.ids[k], (k + 1 < r->route.len) ? "," : "");
    }
    printf("] ok=%u fail=%u idle=%lus\n", r->ok, r->fail,
           (unsigned long)(now - r->last_seen));
  }
  */
}


static void udp_rx_callback(struct simple_udp_connection *c,
                            const uip_ipaddr_t *sender_addr,
                            uint16_t sender_port,
                            const uip_ipaddr_t *receiver_addr,
                            uint16_t receiver_port, const uint8_t *data,
                            uint16_t datalen) {
  struct packet_header header;

  if (datalen < sizeof(struct packet_header)) {
    printf("invalid packet\n");
    return;
  }

  memcpy(&header, data, sizeof(header));

  switch (header.packet_type) {
  case PACKET_TYPE_SENSOR:
    if (datalen != sizeof(struct packet_sensor_data)) {
      printf("invalid sensor packet length: %u\n", datalen);
      break;
    }
    //send_ack(&header, NULL, sender_addr);
    break;
  case PACKET_TYPE_PROCESSED: {
    struct packet_processed_data packet;

    if (datalen != sizeof(packet)) {
      printf("invalid processed packet length: %u\n", datalen);
      break;
    }
    memcpy(&packet, data, sizeof(packet));
    APP_LOG_INFO(log_base_package_received(node_type, &packet))
    break;
    
    /*
    route_t temp_route;


    node_info_t info = registry_lookup(packet.header.node_id);
    //|| !packet_auth_open(info.node_key, &packet)
    if (!info.present ) {
      printf("AUTH FAIL: dropped processed packet claiming node %u\n",
             packet.header.node_id);
      break;
    }

    // the route is authentic now, but still validate its shape 
    if (packet.header.route.len == 0 ||
        packet.header.route.len > ROUTE_MAX_LEN) {
      printf("bad route length from node %u\n", packet.header.node_id);
      break;
    }

    {
      uint8_t k;
      printf("[CROUTE]: node=%u route=[", packet.header.node_id);
      for (k = 0; k < packet.header.route.len; k++) {
        printf("%u%s", packet.header.route.ids[k],
               (k + 1 < packet.header.route.len) ? "," : "");
      }
      printf("]\n");
    }

    memset(&temp_route, 0, sizeof(temp_route));
    memcpy(temp_route.ids, packet.header.route.ids, packet.header.route.len);
    temp_route.len = packet.header.route.len;
    temp_route.ids[temp_route.len++] = (uint8_t)packet.header.node_id;

    // replay check: process data once, but ACK every copy 
    
    bool duplicate = seen_recently(packet.header.node_id, packet.header.package_id);
    if (!duplicate) {
      remember(packet.header.node_id, packet.header.package_id);
      APP_LOG_INFO(log_base_package_received(node_type, &packet));
    }
    {
      route_t alt;
      memset(&alt, 0, sizeof(alt));
      if (packet.alt_route.len > 0 && packet.alt_route.len <= ROUTE_MAX_LEN) {
        alt = packet.alt_route;
      }
      on_processed_arrival(packet.header.node_id, packet.header.package_id,
                           &packet.header.route, &alt);
    }
    central_route_store(packet.header.node_id, &temp_route);
    // central_route_store(packet.header.node_id, &temp_route); // every copy 
    send_ack(&packet.header, &packet.header.route, sender_addr);
    
    //central_route_store(packet.header.node_id, &temp_route); // every copy 
    //send_ack(&packet.header, &packet.header.route, sender_addr);
    break;
    */
  }
  /*
  case PACKET_TYPE_IDS_REPORT: {
    struct packet_ids_report rep;
    if (datalen < sizeof(rep)) {
      printf("invalid ids report\n");
      break;
    }
    memcpy(&rep, data, sizeof(rep));
    //ids_store_update(&rep);
    APP_LOG_INFO(log_ids_report(node_type, &rep));
    //send_ack(&rep.header, NULL, sender_addr);
    break;
  }
  */
  default:
    printf("packet unkown\n");
  }
}

PROCESS_THREAD(wildfire_central_server, ev, data) {

  node_id = (linkaddr_node_addr.u8[LINKADDR_SIZE - 2] << 8) |
            linkaddr_node_addr.u8[LINKADDR_SIZE - 1];
  node_type = MOTE_TYPE_CENTRAL_SERVER;
  static struct etimer check_timer;
  static uint8_t ticks = 0;
  PROCESS_BEGIN();

  registry_init();
  registry_print();

  NETSTACK_ROUTING.root_start();
  simple_udp_register(&udp_conn, UDP_SERVER_PORT, NULL, UDP_CLIENT_PORT,
                      udp_rx_callback);
  simple_udp_register(&ack_conn, ACK_PORT, NULL, 0, NULL);

  etimer_set(&check_timer, CLOCK_SECOND * 10);
  while (1) {
    PROCESS_WAIT_EVENT_UNTIL(etimer_expired(&check_timer));
    etimer_reset(&check_timer);
    check_pending();
    if (++ticks >= 6) {
      ticks = 0;
      suspicion_report();
    }
  }

  PROCESS_END();
}
/*---------------------------------------------------------------------------*/
