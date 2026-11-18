#include "contiki.h"
#include "helpers/common.h"
#include "helpers/logger.h"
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
  case PACKET_TYPE_PROCESSED:{
    struct packet_processed_data packet;

    memcpy(&packet, data, sizeof(packet));

    // copy base station address
    LOG_INFO(log_base_package_received(node_type, &packet));

    printf("3 received package source: %lu, data_amount: %lu, emergency_code: %lu, "
            "avg_humidity: %lu, avg_temperature: %lu, min_humidity: %lu, max_temperature: %lu, "
            "jump_counter: %lu\n",
          (unsigned long)packet.header.node_id, (unsigned long)packet.data_amount, (unsigned long)packet.emergency_code,
          (unsigned long)packet.avg_humidity_value, (unsigned long)packet.avg_temperature_value, (unsigned long)packet.min_humidity_value,
          (unsigned long)packet.max_temperature_value, (unsigned long)packet.jump_counter);

    //send acknowledgement of packet received
    struct packet_ack ack
    memset(&ack, 0, sizeof(ack));
    ack.header.packet_type = PACKET_TYPE_ACK;
    ack.acked_seq = packet.header.seq;
    simple_udp_sendto(&udp_conn, &ack, strlen(ack), sender_addr);
    break;
  }
  case PACKET_TYPE_DATA_REQUEST:
    printf("3 received data request\n");
    // dont know what to do here, cemtral server even receives these?
    break;
  default:
    printf("packet unkown\n");
  }
}

PROCESS_THREAD(wildfire_central_server, ev, data) {

  node_type = MOTE_TYPE_CENTRAL_SERVER;
  static struct etimer check_timer;
  PROCESS_BEGIN();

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
