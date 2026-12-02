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

#define ACK_TIMEOUT_S  3
#define MAX_ATTEMPTS   3

PROCESS(wildfire_base_station, "Base station process");
AUTOSTART_PROCESSES(&wildfire_base_station);
static struct simple_udp_connection udp_conn;

extern void (*forward_callback)(const struct packet_sensor_data *payload,
                                uint16_t len);
static uip_ipaddr_t root_addr;
static uint16_t node_id = 0;

static struct base_station_callback_ctxt_t callback_ctxt;

static __typeof__(callback_ctxt.out_packet) pending_packet;
static bool waiting_for_ack = false;
static volatile bool ack_received = false;
static uint8_t attempts = 0;
static struct etimer ack_timer;
static uint16_t next_seq = 0;

static void udp_rx_callback(struct simple_udp_connection *c,
                            const uip_ipaddr_t *sender_addr,
                            uint16_t sender_port,
                            const uip_ipaddr_t *receiver_addr,
                            uint16_t receiver_port, const uint8_t *data,
                            uint16_t datalen){
  struct packet_header header;
  struct packet_sensor_data sensor;
  
  if(datalen < sizeof(struct packet_header)){
    printf("invalid packet\n");
    return;
  }
  
  memcpy(&header, data, sizeof(header)); 
  
  //receiving ack from central server
  if(header.packet_type == PACKET_TYPE_ACKNOWLEDGEMENT){
    struct packet_acknowledgement ack;
    if(datalen == sizeof(ack)){
      memcpy(&ack, data, sizeof(ack));
      if(waiting_for_ack && ack.acked_seq == pending_packet.header.package_id){
        printf("2 acknowledgement received\n");
        ack_received = true;
        process_poll(&wildfire_base_station);
      }
    }
  }

  //sending ack to sensor node IF emergency code
  if(header.packet_type == PACKET_TYPE_SENSOR && datalen == sizeof(struct packet_sensor_data)){
    struct packet_acknowledgement ack;
    memcpy(&sensor, data, sizeof(sensor));
    if(sensor.emergency_code != SENSOR_EMERGENCY_CODE_NONE){
      memset(&ack, 0, sizeof(ack));
      ack.header.packet_type = PACKET_TYPE_ACKNOWLEDGEMENT;
      ack.header.node_id = node_id;
      ack.acked_seq = sensor.header.package_id;

      printf("2 sent acknowledge\n");
      simple_udp_sendto_port(&udp_conn, &ack, sizeof(ack), sender_addr, sender_port);
    }
  }
}

PROCESS_THREAD(wildfire_base_station, ev, data) {

  node_type = MOTE_TYPE_BASE_STATION;
  static struct etimer timer;
  static struct etimer ids_timer;
  static bool joined_dag = false;

  node_id = (linkaddr_node_addr.u8[LINKADDR_SIZE - 2] << 8) |
            linkaddr_node_addr.u8[LINKADDR_SIZE - 1];

  PROCESS_BEGIN();
  set_package_forwarding_ctxt(&callback_ctxt);
  set_package_forwarding_callback(base_station_package_forward_callback);

  callback_ctxt.name = &wildfire_base_station;
  callback_ctxt.mote_id = &node_id;

  simple_udp_register(&udp_conn, UDP_CLIENT_PORT, NULL, UDP_SERVER_PORT, udp_rx_callback);

  etimer_set(&timer, CLOCK_SECOND * 10);
  etimer_set(&callback_ctxt.timer, CLOCK_SECOND * TIMEOUT_BASE_STATION_SEND_S);
  etimer_set(&ids_timer, CLOCK_SECOND * IDS_REPORT_INTERVAL_S);

  while (1){
    PROCESS_WAIT_EVENT();
    if(ev == PROCESS_EVENT_TIMER && etimer_expired(&timer)){
      etimer_reset(&timer);
    }

    if (attack_mode_updated) {
      APP_LOG_DEBUG(log_updated_modes(node_type, attack_modes))
      set_package_forwarding_callback(base_station_package_forward_callback);
      set_sinkhole(false);
      set_version_attack(false);
      if (attack_modes[AttackModeBlackhole]) {
        callback_ctxt.data_ready = false;
        set_package_forwarding_callback(black_hole_package_forward_callback);
      }
      if (attack_modes[AttackModeSelectiveForwarding]) {
        callback_ctxt.data_ready = false;
        set_package_forwarding_callback(
            selective_forwarding_package_forward_callback_base);
      }
      if (attack_modes[AttackModeSinkhole]) {
        set_sinkhole(true);
      }
      if (attack_modes[AttackModeVersion]) {
        set_version_attack(true);
      }
      attack_mode_updated = false;
    }

    while (callback_ctxt.ack_count > 0) {
      struct pending_ack *a = &callback_ctxt.ack_queue[callback_ctxt.ack_head];
      struct packet_acknowledgement ack;

      memset(&ack, 0, sizeof(ack));
      ack.header.packet_type = PACKET_TYPE_ACKNOWLEDGEMENT;
      ack.header.node_id = node_id;
      ack.acked_seq = a->package_id;

      printf("2 sent acknowledge\n");
      simple_udp_sendto_port(&udp_conn, &ack, sizeof(ack), &a->addr, a->port);

      callback_ctxt.ack_head = (callback_ctxt.ack_head + 1) % ACK_QUEUE_LEN;
      callback_ctxt.ack_count--;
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

    if(waiting_for_ack){
      if(ack_received){
        waiting_for_ack = false;
        etimer_stop(&ack_timer);
      } else if(etimer_expired(&ack_timer)){
        if(attempts < MAX_ATTEMPTS){
          attempts++;
          printf("2 package retry: %u\n", attempts);
          simple_udp_sendto(&udp_conn, &pending_packet,
                            sizeof(pending_packet), &root_addr);
          etimer_set(&ack_timer, CLOCK_SECOND * ACK_TIMEOUT_S);
        } else {
          printf("2 package lost attempts: %u\n", attempts);
          waiting_for_ack = false;
        }
      } 
    }

    if(!waiting_for_ack && callback_ctxt.data_ready){
      pending_packet = callback_ctxt.out_packet; /* snapshot */
      pending_packet.header.package_id = next_seq++;
      callback_ctxt.data_ready = false;
      ack_received = false;
      attempts = 1;

      printf("2 sent package avg temp: %u, max temp: %u\n",
             callback_ctxt.out_packet.avg_temperature_value,
             callback_ctxt.out_packet.max_temperature_value);
      APP_LOG_INFO(log_base_package_sent(node_type, &callback_ctxt.out_packet));
      
      simple_udp_sendto(&udp_conn, &callback_ctxt.out_packet,
                        sizeof(callback_ctxt.out_packet), &root_addr);
      etimer_set(&ack_timer, CLOCK_SECOND * ACK_TIMEOUT_S);
      waiting_for_ack = true;
    }

    if (etimer_expired(&ids_timer)) {
      etimer_reset(&ids_timer);
      ids_send_report(&udp_conn); // Send IDS rank nbr report to root
    }
  }

  PROCESS_END();
}