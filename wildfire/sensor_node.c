#include "contiki.h"
#include "dev/radio.h"
#include "dev/serial-line.h"
#include "helpers/common.h"
#include "helpers/serial_parser.h"
#include "net/ipv6/simple-udp.h"
#include "net/ipv6/uip-ds6-route.h"
#include "net/linkaddr.h"
#include "net/netstack.h"
#include "net/routing/routing.h"
#include "os_wrappers/ids/blackhole/blackhole_watchdog.h"
#include "os_wrappers/ids/common/ids_consensus.h"
#include "os_wrappers/rpl_dag/dio_info.h"
#include "os_wrappers/udp_package_forwarding/package_forward_callbacks.h"
#include "random.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

PROCESS(wildfire_sensor_node, "Sensor node process");
AUTOSTART_PROCESSES(&wildfire_sensor_node);

enum MOTE_TYPE node_type = MOTE_TYPE_SENSOR_NODE;

#define SENSOR_CHECK_INTERVAL_S 10

#define TEMPERATURE_INITIAL 25
#define TEMPERATURE_MAX 100
#define HUMIDITY_INITIAL 50
#define HUMIDITY_MAX 100
#define THRESHOLD_TEMPERATURE 50
#define THRESHOLD_HUMIDITY 15
#define SMOKE_PROBABILITY 200

static struct simple_udp_connection udp_conn;
static struct simple_udp_connection ids_conn;

static uint8_t temperature = TEMPERATURE_INITIAL;
static uint8_t humidity = HUMIDITY_INITIAL;
static uint8_t min_humidity = HUMIDITY_INITIAL;
static uint8_t max_temperature = TEMPERATURE_INITIAL;
static enum SENSOR_EMERGENCY_CODE emergency_code = SENSOR_EMERGENCY_CODE_NONE;
static uint16_t node_id;

static int32_t time_offset = 0;

__attribute__((unused)) static uint32_t synced_time(void) {
  return (uint32_t)((int32_t)clock_seconds() + time_offset);
}

static void ids_set_promiscuous(uint8_t on) {
  radio_value_t rx_mode;
  if (NETSTACK_RADIO.get_value(RADIO_PARAM_RX_MODE, &rx_mode) ==
      RADIO_RESULT_OK) {
    if (on) {
      rx_mode &= ~RADIO_RX_MODE_ADDRESS_FILTER;
    } else {
      rx_mode |= RADIO_RX_MODE_ADDRESS_FILTER;
    }
    NETSTACK_RADIO.set_value(RADIO_PARAM_RX_MODE, rx_mode);
  }
}

static uint8_t random_walk(uint8_t value, uint8_t max) {
  int16_t next = (int16_t)value + (int16_t)(random_rand() % 5) - 2;

  if (next < 0) {
    next = 0;
  }

  if (next > max) {
    next = max;
  }

  return (uint8_t)next;
}

static void reset_cycle(void) {
  min_humidity = humidity;
  max_temperature = temperature;
  emergency_code = SENSOR_EMERGENCY_CODE_NONE;
}

static bool check_sensor(void) {
  temperature = random_walk(temperature, TEMPERATURE_MAX);
  humidity = random_walk(humidity, HUMIDITY_MAX);

  if (humidity < min_humidity) {
    min_humidity = humidity;
  }

  if (temperature > max_temperature) {
    max_temperature = temperature;
  }

  if (random_rand() % SMOKE_PROBABILITY == 0) {
    emergency_code = SENSOR_EMERGENCY_CODE_SMOKE;
  } else if (temperature >= THRESHOLD_TEMPERATURE) {
    emergency_code = SENSOR_EMRGENCY_CODE_THRESHOLD_TEMPERATURE;
  } else if (humidity <= THRESHOLD_HUMIDITY) {
    emergency_code = SENSOR_EMRGENCY_CODE_THRESHOLD_HUMIDITY;
  } else {
    return false;
  }

  return true;
}

static void send_sensor_package(const uip_ipaddr_t *dest_ipaddr) {
  struct packet_sensor_data out_data;

  out_data.header.packet_type = PACKET_TYPE_SENSOR;
  out_data.header.node_id = node_id;
  out_data.emergency_code = emergency_code;
  out_data.humidity_value = humidity;
  out_data.temperature_value = temperature;
  out_data.min_humidity_value = min_humidity;
  out_data.max_temperature_value = max_temperature;
  out_data.jump_counter = 0;

  printf("1 sent package temp: %u, hum: %u, max_temp: %u, "
         "low_hum: %u, emergency: %u\n",
         out_data.temperature_value, out_data.humidity_value,
         out_data.max_temperature_value, out_data.min_humidity_value,
         out_data.emergency_code);

  simple_udp_sendto(&udp_conn, &out_data, sizeof(out_data), dest_ipaddr);

  const uip_ipaddr_t *parent = uip_ds6_defrt_choose();
  if (parent != NULL) {
    uint16_t parent_id = (parent->u8[14] << 8) | parent->u8[15];
    ids_watchdog_on_sent_to_parent(parent_id);
  }

  reset_cycle();
}

static void udp_rx_callback(struct simple_udp_connection *c,
                            const uip_ipaddr_t *sender_addr,
                            uint16_t sender_port,
                            const uip_ipaddr_t *receiver_addr,
                            uint16_t receiver_port, const uint8_t *data,
                            uint16_t datalen) {
  struct packet_time_sync sync;

  printf("Received packet, len:%u\n", datalen);

  if (datalen != sizeof(struct packet_time_sync)) {
    printf("Invalid packet\n");
    return;
  }

  memcpy(&sync, data, sizeof(sync));

  if (sync.header.packet_type != PACKET_TYPE_TIME_SYNC) {
    printf("Unexpected packet type: %u\n", sync.header.packet_type);
    return;
  }

  time_offset = (int32_t)sync.master_time - (int32_t)clock_seconds();

  printf("Time synced, master_time: %lu, offset: %ld\n",
         (unsigned long)sync.master_time, (long)time_offset);
}

static void ids_rx_callback(struct simple_udp_connection *c,
                            const uip_ipaddr_t *sender_addr,
                            uint16_t sender_port,
                            const uip_ipaddr_t *receiver_addr,
                            uint16_t receiver_port, const uint8_t *data,
                            uint16_t datalen) {
  struct ids_accusation_msg msg;

  if (datalen != sizeof(msg)) {
    return;
  }

  memcpy(&msg, data, sizeof(msg));
  ids_consensus_on_accusation(msg.accuser_id, msg.suspect_id);
}

static void ids_broadcast_accusation(uint16_t suspect_id) {
  struct ids_accusation_msg msg;
  uip_ipaddr_t allnodes;

  msg.accuser_id = node_id;
  msg.suspect_id = suspect_id;

  uip_create_linklocal_allnodes_mcast(&allnodes);
  simple_udp_sendto(&ids_conn, &msg, sizeof(msg), &allnodes);
}

static clock_time_t random_send_interval(void) {
  return CLOCK_SECOND * (1 + random_rand() % TIMEOUT_SENSOR_SEND_S);
}

PROCESS_THREAD(wildfire_sensor_node, ev, data) {
  static struct etimer sensor_timer;
  static struct etimer send_timer;
  static bool joined_dag = false;
  static uip_ipaddr_t dest_ipaddr;
  static uint8_t ids_prev_sampling = 1;

  bool emergency;

  node_id = (linkaddr_node_addr.u8[LINKADDR_SIZE - 2] << 8) |
            linkaddr_node_addr.u8[LINKADDR_SIZE - 1];

  PROCESS_BEGIN();

  simple_udp_register(&udp_conn, UDP_CLIENT_PORT, NULL, UDP_SERVER_PORT,
                      udp_rx_callback);

  simple_udp_register(&ids_conn, IDS_PORT, NULL, IDS_PORT, ids_rx_callback);

  ids_set_promiscuous(ids_watchdog_sampling_active());

  etimer_set(&sensor_timer, CLOCK_SECOND * SENSOR_CHECK_INTERVAL_S);

  etimer_set(&send_timer, random_send_interval());

  while (1) {
    PROCESS_WAIT_EVENT();

    if (ev == serial_line_event_message && data != NULL) {
      char *msg = (char *)data;
      printf("Sensor received via serial: %s\n", msg);
      enum MSGType msg_type = parse_serial_msg(msg);
      switch (msg_type) {
      case MSGTypeBlackhole:
        set_package_forwarding_callback(black_hole_package_forward_callback);
        break;
      case MSGTypeSelectiveForwarding:
        set_package_forwarding_callback(
            selective_forwarding_package_forward_callback_sensor);
        break;
      case MSGTypeSinkhole:
        set_sinkhole(true);
        break;
      case MSGTypeVersion:
        set_version_attack(true);
        break;
      case MSGTypeNormal:
        set_package_forwarding_callback(default_package_forward_callback);
        set_sinkhole(false);
        set_version_attack(false);
        break;
      case MSGTypeUndefined:
        printf("Sensor received invalid msg via serial\n");
        break;
      }
    }

    if (!(NETSTACK_ROUTING.node_is_reachable() &&
          NETSTACK_ROUTING.get_root_ipaddr(&dest_ipaddr))) {

      if (joined_dag) {
        joined_dag = false;
        printf("Left DODAG\n");
      }

    } else if (!joined_dag) {
      joined_dag = true;
      printf("Joined DODAG\n");
    }

    if (etimer_expired(&sensor_timer)) {
      etimer_reset(&sensor_timer);

      {
        uint8_t sampling = ids_watchdog_sampling_active();
        if (sampling != ids_prev_sampling) {
          ids_prev_sampling = sampling;
          ids_set_promiscuous(sampling);
          printf("IDS watchdog sampling %s\n", sampling ? "ON" : "OFF");
        }
      }

      {
        uint16_t suspect = ids_watchdog_tick();
        if (suspect != 0) {
          ids_consensus_on_accusation(node_id, suspect);
          ids_broadcast_accusation(suspect);
        }
      }

      emergency = check_sensor();

      if (emergency && joined_dag) {
        printf("Emergency detected, code: %u\n", emergency_code);

        send_sensor_package(&dest_ipaddr);

        etimer_set(&send_timer, random_send_interval());
      }
    }

    if (etimer_expired(&send_timer)) {
      if (joined_dag) {
        send_sensor_package(&dest_ipaddr);
      }

      etimer_set(&send_timer, random_send_interval());
    }
  }

  PROCESS_END();
}
