#include "contiki.h"
#include "helpers/common.h"
#include "net/ipv6/simple-udp.h"
#include "net/netstack.h"
#include "net/routing/routing.h"
#include "uip.h"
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

enum MOTE_TYPE node_type = MOTE_TYPE_CENTRAL_SERVER;

static bool base_station_known = false;
static uip_ipaddr_t base_station_addr;
static clock_time_t last_response_time;

static void udp_rx_callback(struct simple_udp_connection *c,
                            const uip_ipaddr_t *sender_addr,
                            uint16_t sender_port,
                            const uip_ipaddr_t *receiver_addr,
                            uint16_t receiver_port, const uint8_t *data,
                            uint16_t datalen) {
  struct packet_header header;

  printf("central server received packet (%u bytes)\n", datalen);

  if (datalen < sizeof(struct packet_header)) {
    printf("invalid packet\n");
    return;
  }

  memcpy(&header, data, sizeof(header));

  switch (header.packet_type) {
  case PACKET_TYPE_SENSOR:
    printf("received sensor packet\n");
    // dont know what to do here, cemtral server even receives these?
    break;
  case PACKET_TYPE_PROCESSED:
    struct packet_processed_data packet;

    if (datalen != sizeof(struct packet_processed_data)) {
      printf("incompllete packet information, breaking processing and sending "
             "data request\n");

      struct data_request request;
      request.header.packet_type = PACKET_TYPE_DATA_REQUEST;
      simple_udp_sendto(&udp_conn, &request, sizeof(request), sender_addr);
      break;
    }

    memcpy(&packet, data, sizeof(packet));

    // copy base station address
    uip_ipaddr_copy(&base_station_addr, sender_addr);
    base_station_known = true;
    last_response_time = clock_time();

    printf("Processed sensor package received:\n");
    printf("--Source: %u\n", packet.header.node_id);
    printf("--Data amount: %lu\n", packet.data_amount);
    printf("--Emergency code: %u\n", packet.emergency_code);
    printf("--Longitude: %f\n", (double)packet.longitude_data);
    printf("--Latitude: %f\n", (double)packet.lattitude_data);
    printf("--Average humidity: %u\n", packet.avg_humidity_value);
    printf("--Average temperature: %u\n", packet.avg_temperature_value);
    printf("--Low humidity: %u\n", packet.min_humidity_value);
    printf("--Maximum temperature: %u\n", packet.max_temperature_value);
    printf("--Jump counter: %u\n", packet.jump_counter);
    break;
  case PACKET_TYPE_DATA_REQUEST:
    printf("received data request packet\n");
    // dont know what to do here, cemtral server even receives these?
    break;
  default:
    printf("packet unkown\n");
  }
}

PROCESS_THREAD(wildfire_central_server, ev, data) {
  static struct etimer check_timer;
  PROCESS_BEGIN();

  NETSTACK_ROUTING.root_start();
  simple_udp_register(&udp_conn, UDP_SERVER_PORT, NULL, UDP_CLIENT_PORT,
                      udp_rx_callback);

  etimer_set(&check_timer, CLOCK_SECOND * 10);
  while (1) {
    PROCESS_WAIT_EVENT_UNTIL(etimer_expired(&check_timer));
    etimer_reset(&check_timer);

    if (base_station_known &&
        clock_time() - last_response_time >=
            CLOCK_SECOND * TIMEOUT_CENTRAL_SERVER_WAIT_S) {
      struct data_request request;

      request.header.packet_type = PACKET_TYPE_DATA_REQUEST;

      simple_udp_sendto(&udp_conn, &request, sizeof(request),
                        &base_station_addr);
      last_response_time = clock_time();
    }
  }

  PROCESS_END();
}
/*---------------------------------------------------------------------------*/
