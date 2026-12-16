#include "contiki.h"
#include "dev/serial-line.h"
#include "etimer.h"
#include "helpers/logger.h"
#include "helpers/serial_parser.h"
#include "net/routing/routing.h"
#include "netstack.h"
#include "os_wrappers/ids/ids_report.h"
#include "os_wrappers/rpl_dag/dio_info.h"
#include "os_wrappers/udp_package_forwarding/package_forward_callbacks.h"
#include "process.h"
#include "simple-udp.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "helpers/ack_logger.h"
#include "helpers/ack_route.h"

PROCESS(wildfire_base_station, "Base station process");
AUTOSTART_PROCESSES(&wildfire_base_station);
static struct simple_udp_connection udp_conn;
static struct simple_udp_connection ack_conn;

extern void (*forward_callback)(const struct packet_sensor_data *payload,
                                uint16_t len);
static uip_ipaddr_t root_addr;
static uint16_t node_id = 0;

static struct base_station_callback_ctxt_t callback_ctxt;

static void ack_rx_callback(struct simple_udp_connection *c,
                            const uip_ipaddr_t *sender_addr,
                            uint16_t sender_port,
                            const uip_ipaddr_t *receiver_addr,
                            uint16_t receiver_port, const uint8_t *data,
                            uint16_t datalen) {
  struct packet_acknowledgement ack;

  if (datalen != sizeof(ack)) {
    return;
  }
  memcpy(&ack, data, sizeof(ack));
  if (ack.header.packet_type != PACKET_TYPE_ACKNOWLEDGEMENT) {
    return;
  }
  (void)ack_process_hop(&ack_conn, &ack, node_key);
}

PROCESS_THREAD(wildfire_base_station, ev, data) {

  node_type = MOTE_TYPE_BASE_STATION;
  static struct etimer timer;
  static struct etimer ids_timer;
  static bool joined_dag = false;

  node_id = (linkaddr_node_addr.u8[LINKADDR_SIZE - 2] << 8) |
            linkaddr_node_addr.u8[LINKADDR_SIZE - 1];

  PROCESS_BEGIN();
  set_package_forwarding_callback(default_package_forward_callback);

  simple_udp_register(&udp_conn, UDP_CLIENT_PORT, NULL, UDP_SERVER_PORT, NULL);
  simple_udp_register(&ack_conn, ACK_PORT, NULL, 0, ack_rx_callback);

  etimer_set(&timer, CLOCK_SECOND * 10);
  etimer_set(&ids_timer, CLOCK_SECOND * IDS_REPORT_INTERVAL_S);

  while (1){
    PROCESS_WAIT_EVENT();
    if(ev == PROCESS_EVENT_TIMER && etimer_expired(&timer)){
      etimer_reset(&timer);
    }

    if (attack_mode_updated) {
      APP_LOG_DEBUG(log_updated_modes(node_type, attack_modes))
      set_package_forwarding_callback(default_package_forward_callback);
      set_sinkhole(false);
      set_version_attack(false);
      if (attack_modes[AttackModeBlackhole]) {
        set_package_forwarding_callback(black_hole_package_forward_callback);
      }
      if (attack_modes[AttackModeSelectiveForwarding]) {
        set_package_forwarding_callback(
            selective_forwarding_package_forward_callback_sensor);
      }
      if (attack_modes[AttackModeSinkhole]) {
        set_sinkhole(true);
      }
      if (attack_modes[AttackModeVersion]) {
        set_version_attack(true);
      }
      attack_mode_updated = false;
    }

    if (!(NETSTACK_ROUTING.node_is_reachable() &&
          NETSTACK_ROUTING.get_root_ipaddr(&root_addr))) {
      if (joined_dag) {
        joined_dag = false;
        APP_LOG_INFO(log_left_dag(node_type))
      }
      continue;

    } else if (!joined_dag) {
      joined_dag = true;
      APP_LOG_INFO(log_joined_dag(node_type))
    }

    if (callback_ctxt.data_ready) {
      callback_ctxt.data_ready = false;
      APP_LOG_INFO(log_base_package_sent(node_type, &callback_ctxt.out_packet));
      simple_udp_sendto(&udp_conn, &callback_ctxt.out_packet,
                        sizeof(callback_ctxt.out_packet), &root_addr);
    }

    if (etimer_expired(&ids_timer)) {
      etimer_reset(&ids_timer);
      ids_send_report(&udp_conn); // Send IDS rank nbr report to root
    }
  }

  PROCESS_END();
}