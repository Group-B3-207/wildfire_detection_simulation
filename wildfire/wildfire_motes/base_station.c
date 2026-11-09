#include "common.h"
#include "contiki.h"
#include "etimer.h"
#include "net/routing/routing.h"
#include "netstack.h"
#include "process.h"
#include "simple-udp.h"
#include "sniffer-csv.h"
#include <stdint.h>
#include <stdio.h>

PROCESS(wildfire_base_station, "Base station process");
AUTOSTART_PROCESSES(&wildfire_base_station);
static struct simple_udp_connection udp_conn;

extern uint8_t is_base_station;
static volatile float x_cordinates = 0;
static volatile float y_cordinates = 0;
static uint16_t my_short_id = 0;
extern void (*forward_callback)(const struct packet_sensor_data *payload,
                                uint16_t len);

static uint64_t total_humidity_value = 0;
static uint64_t total_temperature_value = 0;

static uint64_t stored_data_amount = 0;
static uint64_t extra_temp = 0;
static uint64_t extra_hum = 0;
static uip_ipaddr_t root_addr;
static volatile uint8_t data_ready = 0;

static struct etimer base_station_send_timer;

static struct packet_processed_data packet_copy = {.min_humidity_value =
                                                       UINT8_MAX};

static struct packet_processed_data out_packet;
static void forward_callback_nice(const struct packet_sensor_data *payload,
                                  uint16_t len) {

  printf("Forward payload, hum %u, temp %u, min hum %u, max temp %u\n",
         payload->humidity_value, payload->temperature_value,
         payload->min_humidity_value, payload->max_temperature_value);
  total_humidity_value += payload->humidity_value;
  if (payload->humidity_value != payload->min_humidity_value) {
    total_humidity_value += payload->min_humidity_value;
    extra_hum += 1;
  }
  total_temperature_value += payload->temperature_value;
  if (payload->temperature_value != payload->max_temperature_value) {
    total_temperature_value += payload->max_temperature_value;
    extra_temp += 1;
  }
  if (packet_copy.max_temperature_value < payload->max_temperature_value) {
    packet_copy.max_temperature_value = payload->max_temperature_value;
  }
  if (packet_copy.min_humidity_value > payload->min_humidity_value) {
    packet_copy.min_humidity_value = payload->min_humidity_value;
  }

  stored_data_amount += 1;

  if (payload->emergency_code != SENSOR_EMERGENCY_CODE_NONE) {
    packet_copy.emergency_code = payload->emergency_code;
  }
  if (!(x_cordinates && y_cordinates)) {
    return;
  }
  if (!etimer_expired(&base_station_send_timer)) {
    if (payload->emergency_code == SENSOR_EMERGENCY_CODE_NONE) {
      return;
    }
    printf("payload has error: %u\n", payload->emergency_code);
  }
  if (data_ready) {
    return;
  }
  etimer_reset(&base_station_send_timer);
  packet_copy.avg_humidity_value =
      total_humidity_value / (stored_data_amount + extra_hum);
  packet_copy.avg_temperature_value =
      total_temperature_value / (stored_data_amount + extra_temp);
  total_temperature_value = 0;
  total_humidity_value = 0;

  packet_copy.data_amount = stored_data_amount;
  stored_data_amount = 0;
  extra_hum = 0;
  extra_temp = 0;
  packet_copy.jump_counter = 0;
  packet_copy.header.packet_type = PACKET_TYPE_PROCESSED;
  packet_copy.header.node_id = my_short_id;

  packet_copy.longitude_data = y_cordinates;
  packet_copy.lattitude_data = x_cordinates;

  memcpy(&out_packet, &packet_copy, sizeof(packet_copy));

  memset(&packet_copy, 0, sizeof(packet_copy));
  packet_copy.min_humidity_value = UINT8_MAX;

  data_ready = true;
  process_poll(&wildfire_base_station);
}

PROCESS_THREAD(wildfire_base_station, ev, data) {
  static struct etimer timer;

  my_short_id = (linkaddr_node_addr.u8[LINKADDR_SIZE - 2] << 8) |
                linkaddr_node_addr.u8[LINKADDR_SIZE - 1];
  forward_callback = forward_callback_nice;

  PROCESS_BEGIN();
  is_base_station = 1;
  sniffer_csv_init();
  simple_udp_register(&udp_conn, UDP_CLIENT_PORT, NULL, UDP_SERVER_PORT, NULL);

  etimer_set(&timer, CLOCK_SECOND * 10);
  etimer_set(&base_station_send_timer,
             CLOCK_SECOND * TIMEOUT_BASE_STATION_SEND_S);

  // uint16_t out_data = 720;
  while (1) {
    PROCESS_WAIT_EVENT();
    if (ev == PROCESS_EVENT_TIMER && etimer_expired(&timer)) {
      etimer_reset(&timer);
    }

    if (!(NETSTACK_ROUTING.node_is_reachable() &&
          NETSTACK_ROUTING.get_root_ipaddr(&root_addr))) {
      continue;
    }
    if (data_ready) {
      printf("sending data, avg temp %u, avg hum %u, min hum %u, max temp %u\n",
             out_packet.avg_temperature_value, out_packet.avg_humidity_value,
             out_packet.min_humidity_value, out_packet.max_temperature_value);
      simple_udp_sendto(&udp_conn, &out_packet, sizeof(out_packet), &root_addr);
      data_ready = false;
    }
  }

  PROCESS_END();
}
