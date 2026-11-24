#include "contiki.h"
#include "helpers/common.h"
#include "helpers/logger.h"
#include "os_wrappers/registry/node_registry.h"
#include "net/ipv6/simple-udp.h"
#include "net/netstack.h"
#include "net/routing/routing.h"
#include "uip.h"
#include <assert.h>
#include <stdint.h>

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
    assert(false);
    break;
  case PACKET_TYPE_PROCESSED:
    struct packet_processed_data packet;

    memcpy(&packet, data, sizeof(packet));

    // copy base station address
    APP_LOG_INFO(log_base_package_received(node_type, &packet));

    break;
  default:
    printf("packet unkown\n");
  }
}

PROCESS_THREAD(wildfire_central_server, ev, data) {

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
