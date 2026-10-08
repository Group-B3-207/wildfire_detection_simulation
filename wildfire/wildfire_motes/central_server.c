#include "common.h"
#include "contiki.h"
#include "net/ipv6/simple-udp.h"
#include "net/netstack.h"
#include "net/routing/routing.h"
#include "uip.h"
#include <stdint.h>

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
  printf("Received packet, len:%u\n", datalen);
  if (datalen != sizeof(struct packet_header)) {
    printf("Invalid packet\n");
    return;
  }
  struct packet_header *header = (struct packet_header *)data;
  printf("Packet type: %u, data: %u, node: %u\n", header->header_type,
         header->packet_data, header->node_id);
}
PROCESS_THREAD(wildfire_central_server, ev, data) {

  PROCESS_BEGIN();

  NETSTACK_ROUTING.root_start();
  simple_udp_register(&udp_conn, UDP_SERVER_PORT, NULL, UDP_CLIENT_PORT,
                      udp_rx_callback);

  PROCESS_END();
}
/*---------------------------------------------------------------------------*/
