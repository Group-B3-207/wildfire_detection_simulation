#include "contiki.h"
#include "helpers/common.h"
#include "helpers/crypto.h"
#include "helpers/logger.h"
#include "net/ipv6/simple-udp.h"
#include "net/netstack.h"
#include "net/routing/routing.h"
#include "net/ipv6/uip.h"
#include "os_wrappers/ids/ids_store.h"
#include "os_wrappers/registry/node_registry.h"
#include "uip.h"
#include <assert.h>
#include <stdint.h>

#include "sys/clock.h"
#include "sys/etimer.h"
#include <stdbool.h>
#include <string.h>
#include "helpers/ack_logger.h"
#include "net/ipv6/uip-ds6-route.h"
#include "helpers/ack_route.h"

#include <stdio.h> /* For printf() */
/*---------------------------------------------------------------------------*/
PROCESS(wildfire_central_server, "Central server process");
AUTOSTART_PROCESSES(&wildfire_central_server);
/*---------------------------------------------------------------------------*/

static struct simple_udp_connection udp_conn;

static uint16_t node_id = 0;

/* Find the full IPv6 address of a node from the root's route table,
 * matching on the last byte (the 8-bit node id). */
static bool addr_of_id(uint8_t id, uip_ipaddr_t *out) {
  uip_ds6_route_t *r;
  for (r = uip_ds6_route_head(); r != NULL; r = uip_ds6_route_next(r)) {
    if (r->ipaddr.u8[15] == id) {
      uip_ipaddr_copy(out, &r->ipaddr);
      return true;
    }
  }
  return false;
}

static void send_ack(const struct packet_header *rx_hdr, const route_t *path,
                     const uip_ipaddr_t *dest) {
  node_info_t info = registry_lookup(rx_hdr->node_id);
  struct packet_acknowledgement ack;

  if (!info.present) {
    return; /* unknown node: no key to protect the ack with */
  }

  if (path_in != NULL) {
    for (i = 0; i < path_in->len && n < ROUTE_MAX_LEN; i++) {
      if (path_in->ids[i] != (uint8_t)node_id) {
        path[n++] = path_in->ids[i];
      }
    }
  }
  path[n++] = (uint8_t)rx_hdr->node_id;

  memset(&ack, 0, sizeof(ack));
  ack.header.packet_type = PACKET_TYPE_ACKNOWLEDGEMENT;
  ack.header.node_id = node_id;
  ack.header.package_id = rx_hdr->package_id;
  ack.acked_seq = rx_hdr->package_id;

  for (i = 0; i < n; i++) {
    node_info_t hi = registry_lookup(path[i]);
    if (!hi.present) {
      return; /* unknown node on the path: cannot build the ack */
    }
    ack_hop_build(&ack.hops[i], hi.node_key, rx_hdr->package_id, i, (i + 1 < n) ? path[i + 1] : 0);
   }
  ack.hop = 0;

  // End-to-end protection with the sensor's key
  {
    uint8_t *abuf = (uint8_t *)&ack;
    uint16_t ahoff = sizeof(struct packet_header);
    uint16_t aaoff = offsetof(struct packet_acknowledgement, auth);
    crypto_xor(info.node_key, ack.header.package_id, abuf + ahoff,
               aaoff - ahoff);
    ack.auth = crypto_tag(info.node_key, abuf, aaoff);
  }

  APP_LOG_INFO(log_ack_sent(node_type, rx_hdr->package_id, dest));
  // send to first node on path or trough normal rpl
  {
    uip_ipaddr_t first;
    if (addr_of_id(path[0], &first)) {
      simple_udp_sendto(&udp_conn, &ack, sizeof(ack), &first);
    } else {
      simple_udp_sendto(&udp_conn, &ack, sizeof(ack), dest);
    }
  }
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
  case PACKET_TYPE_PROCESSED:{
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
    printf("[RX] len=%u size=%u aoff=%u present=%u key=%lu rx_tag=%lu calc_tag=%lu\n",
       datalen, (unsigned)sizeof(packet), (unsigned)aoff,
       info.present, (unsigned long)info.node_key,
       (unsigned long)packet.auth,
       (unsigned long)crypto_tag(info.node_key, buf, aoff));
    if (!info.present || crypto_tag(info.node_key, buf, aoff) != packet.auth) {
      printf("AUTH FAIL: dropped processed packet claiming node %u\n",
             packet.header.node_id);
      break;
    }
    crypto_xor(info.node_key, packet.header.package_id, buf + hoff, aoff - hoff);
    if (packet.route.len > ROUTE_MAX_LEN) {
      printf("bad route length from node %u\n", packet.header.node_id);
      break;
    }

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

  etimer_set(&check_timer, CLOCK_SECOND * 10);
  while (1) {
    PROCESS_WAIT_EVENT_UNTIL(etimer_expired(&check_timer));
    etimer_reset(&check_timer);
  }

  PROCESS_END();
}
/*---------------------------------------------------------------------------*/