
#include "common.h"
#include "contiki.h"
#include "net/ipv6/simple-udp.h"
#include "net/linkaddr.h"
#include "net/netstack.h"
#include "net/routing/routing.h"
#include "random.h"
#include <stdint.h>

#include <stdio.h> /* For printf() */
/*---------------------------------------------------------------------------*/
PROCESS(wildfire_sensor_node, "Sensor node process");
AUTOSTART_PROCESSES(&wildfire_sensor_node);
/*---------------------------------------------------------------------------*/

static struct simple_udp_connection udp_conn;

static void udp_rx_callback(struct simple_udp_connection *c,
                            const uip_ipaddr_t *sender_addr,
                            uint16_t sender_port,
                            const uip_ipaddr_t *receiver_addr,
                            uint16_t receiver_port, const uint8_t *data,
                            uint16_t datalen) {
  printf("Received packet, len:%u\n", datalen);
}

PROCESS_THREAD(wildfire_sensor_node, ev, data) {
  static struct etimer timer;
  uip_ipaddr_t dest_ipaddr;
  uint16_t my_short_id = (linkaddr_node_addr.u8[LINKADDR_SIZE - 2] << 8) |
                         linkaddr_node_addr.u8[LINKADDR_SIZE - 1];
  static struct packet_header out_data;
  out_data.node_id = my_short_id;
  out_data.header_type = PACKET_TYPE_SENSOR;
  out_data.packet_data = 32;
  static bool joined_dag = false;
  uint8_t random_output;

  PROCESS_BEGIN();

  etimer_set(&timer, CLOCK_SECOND * 1);
  simple_udp_register(&udp_conn, UDP_CLIENT_PORT, NULL, UDP_SERVER_PORT,
                      udp_rx_callback);

  while (1) {

    PROCESS_WAIT_EVENT_UNTIL(etimer_expired(&timer));
    etimer_reset(&timer);
    if (!(NETSTACK_ROUTING.node_is_reachable() &&
          NETSTACK_ROUTING.get_root_ipaddr(&dest_ipaddr))) {
      if (joined_dag) {
        joined_dag = false;
        printf("Left DODAG\n");
      }
      continue;
    }
    if (!joined_dag) {
      joined_dag = true;
      printf("Joined DODAG\n");
    }
    random_output = random_rand() % 256;
    out_data.packet_data = random_output;
    printf("Sending packet, type: %u, data: %u\n", out_data.header_type,
           out_data.packet_data);
    simple_udp_sendto(&udp_conn, &out_data, sizeof(out_data), &dest_ipaddr);
  }

  PROCESS_END();
}
/*---------------------------------------------------------------------------*/
