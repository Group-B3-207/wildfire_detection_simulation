#include "contiki.h"
#include "helpers/common.h"
#include "helpers/crypto.h"
#include "helpers/logger.h"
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

#define SEEN_ROUTES_MAX 32
static route_t *seen_routes = NULL;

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

static bool central_route_seen(route_t const *r) {
  uint8_t i;
  for (i = 0; i < arrlen(seen_routes); i++) {
    if (route_equal(&seen_routes[i], r)) {
      return true;
    }
  }
  return false;
}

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

// build and send an ack for a received packet.
static void send_ack(const struct packet_header *rx_hdr, const route_t *path_in,
                     const uip_ipaddr_t *dest) {
  node_info_t info = registry_lookup(rx_hdr->node_id); /* the sensor's key */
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

  // one layer per node on the path, each wrapped with that node's key.
  for (i = 0; i < n; i++) {
    node_info_t hi = registry_lookup(path[i]);
    if (!hi.present) {
      return; /* unknown node on the path: cannot build the ack */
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
    send_ack(&header, NULL, sender_addr);
    break;
  case PACKET_TYPE_PROCESSED: {
    struct packet_processed_data packet;

    if (datalen != sizeof(packet)) {
      printf("invalid processed packet length: %u\n", datalen);
      break;
    }

    memcpy(&packet, data, sizeof(packet));
    node_info_t info = registry_lookup(packet.header.node_id);
    uint8_t *buf = (uint8_t *)&packet;
    uint16_t hoff = sizeof(struct packet_header);
    uint16_t aoff = offsetof(struct packet_processed_data, auth);
    /* route_type is first in the header and is left out of the tag */
    uint16_t skip = offsetof(struct packet_header, packet_type);

    if (!info.present ||
        crypto_tag(info.node_key, buf + skip, aoff - skip) != packet.auth) {
      printf("AUTH FAIL: dropped processed packet claiming node %u\n",
             packet.header.node_id);
      break;
    }

    crypto_xor(info.node_key, packet.header.package_id, buf + hoff,
               aoff - hoff);

    if (packet.route.len > ROUTE_MAX_LEN) {
      printf("bad route length from node %u\n", packet.header.node_id);
      break;
    }
    // log the route
    {
      uint8_t k;
      printf("[CROUTE]: node=%u route=[", packet.header.node_id);
      for (k = 0; k < packet.route.len; k++) {
        printf("%u%s", packet.route.ids[k],
               (k + 1 < packet.route.len) ? "," : "");
      }
      printf("]\n");
    }
    route_t temp_route;
    memcpy(temp_route.ids, packet.route.ids, packet.route.len);
    temp_route.len = packet.route.len;

    temp_route.ids[temp_route.len] = packet.header.node_id;
    temp_route.len += 1;

    central_route_store(packet.header.node_id, &temp_route);

        APP_LOG_INFO(log_base_package_received(node_type, &packet));
    send_ack(&packet.header, &packet.route, sender_addr);
    break;
  }
  case PACKET_TYPE_IDS_REPORT: {
    struct packet_ids_report rep;
    if (datalen < sizeof(rep)) {
      printf("invalid ids report\n");
      break;
    }
    memcpy(&rep, data, sizeof(rep));
    ids_store_update(&rep);
    APP_LOG_INFO(log_ids_report(node_type, &rep));
    send_ack(&rep.header, NULL, sender_addr);
    break;
  }
  default:
    printf("packet unkown\n");
  }
}

PROCESS_THREAD(wildfire_central_server, ev, data) {

  node_id = (linkaddr_node_addr.u8[LINKADDR_SIZE - 2] << 8) |
            linkaddr_node_addr.u8[LINKADDR_SIZE - 1];
  node_type = MOTE_TYPE_CENTRAL_SERVER;
  static struct etimer check_timer;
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
  }

  PROCESS_END();
}
/*---------------------------------------------------------------------------*/
