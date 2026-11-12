#include "contiki.h"
#include "dev/serial-line.h"
#include "etimer.h"
#include "helpers/common.h"
#include "helpers/serial_parser.h"
#include "net/routing/routing.h"
#include "netstack.h"
#include "os_wrappers/rpl_dag/dio_info.h"
#include "os_wrappers/udp_package_forwarding/package_forward_callbacks.h"
#include "process.h"
#include "simple-udp.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>

PROCESS(wildfire_base_station, "Base station process");
AUTOSTART_PROCESSES(&wildfire_base_station);
enum MOTE_TYPE node_type = MOTE_TYPE_BASE_STATION;
bool attack_mode_updated = false;
bool attack_modes[AttackModeAmount] = {0};
static struct simple_udp_connection udp_conn;

static uint16_t my_short_id = 0;
extern void (*forward_callback)(const struct packet_sensor_data *payload,
                                uint16_t len);
static uip_ipaddr_t root_addr;

static struct base_station_callback_ctxt_t callback_ctxt;

PROCESS_THREAD(wildfire_base_station, ev, data) {
  static struct etimer timer;

  my_short_id = (linkaddr_node_addr.u8[LINKADDR_SIZE - 2] << 8) |
                linkaddr_node_addr.u8[LINKADDR_SIZE - 1];

  PROCESS_BEGIN();
  set_package_forwarding_ctxt(&callback_ctxt);
  set_package_forwarding_callback(base_station_package_forward_callback);

  callback_ctxt.name = &wildfire_base_station;
  callback_ctxt.mote_id = &my_short_id;

  simple_udp_register(&udp_conn, UDP_CLIENT_PORT, NULL, UDP_SERVER_PORT, NULL);

  etimer_set(&timer, CLOCK_SECOND * 10);
  etimer_set(&callback_ctxt.timer, CLOCK_SECOND * TIMEOUT_BASE_STATION_SEND_S);

  while (1) {
    PROCESS_WAIT_EVENT();
    if (ev == PROCESS_EVENT_TIMER && etimer_expired(&timer)) {
      etimer_reset(&timer);
    }

    if (attack_mode_updated) {
      printf("Updating attack modes\n");
      set_package_forwarding_callback(base_station_package_forward_callback);
      set_sinkhole(false);
      set_version_attack(false);
      if (attack_modes[AttackModeBlackhole]) {
        printf("Attack mode blackhole\n");
        callback_ctxt.data_ready = false;
        set_package_forwarding_callback(black_hole_package_forward_callback);
      }
      if (attack_modes[AttackModeSelectiveForwarding]) {
        printf("Attack mode selective forwarding\n");
        callback_ctxt.data_ready = false;
        set_package_forwarding_callback(
            selective_forwarding_package_forward_callback_sensor);
      }
      if (attack_modes[AttackModeSinkhole]) {
        printf("Attack mode sinkhole\n");
        set_sinkhole(true);
      }
      if (attack_modes[AttackModeVersion]) {
        printf("Attack mode version\n");
        set_version_attack(true);
      }
      attack_mode_updated = false;
    }

    if (!(NETSTACK_ROUTING.node_is_reachable() &&
          NETSTACK_ROUTING.get_root_ipaddr(&root_addr))) {
      continue;
    }
    if (callback_ctxt.data_ready) {
      printf("2 sent package avg temp: %u, avg hum: %u, min hum: %u, max temp: "
             "%u\n",
             callback_ctxt.out_packet.avg_temperature_value,
             callback_ctxt.out_packet.avg_humidity_value,
             callback_ctxt.out_packet.min_humidity_value,
             callback_ctxt.out_packet.max_temperature_value);
      simple_udp_sendto(&udp_conn, &callback_ctxt.out_packet,
                        sizeof(callback_ctxt.out_packet), &root_addr);
      callback_ctxt.data_ready = false;
    }
  }

  PROCESS_END();
}
