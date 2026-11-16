#include "contiki.h"
#include "dev/serial-line.h"
#include "helpers/common.h"
#include "helpers/serial_parser.h"
#include "net/ipv6/simple-udp.h"
#include "net/linkaddr.h"
#include "net/netstack.h"
#include "net/routing/routing.h"
#include "os_wrappers/rpl_dag/dio_info.h"
#include "os_wrappers/udp_package_forwarding/package_forward_callbacks.h"
#include "random.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define ACK_TIMEOUT_S 3
#define MAX_ATTEMPTS 3

PROCESS(wildfire_sensor_node, "Sensor node process");
AUTOSTART_PROCESSES(&wildfire_sensor_node);

enum MOTE_TYPE node_type = MOTE_TYPE_SENSOR_NODE;

bool attack_mode_updated = false;
bool attack_modes[AttackModeAmount] = {0};

#define SENSOR_CHECK_INTERVAL_S 10

#define TEMPERATURE_INITIAL 25
#define TEMPERATURE_MAX 100
#define HUMIDITY_INITIAL 50
#define HUMIDITY_MAX 100
#define THRESHOLD_TEMPERATURE 50
#define THRESHOLD_HUMIDITY 15
#define SMOKE_PROBABILITY 200

static struct simple_udp_connection udp_conn;

static uint8_t temperature = TEMPERATURE_INITIAL;
static uint8_t humidity = HUMIDITY_INITIAL;
static uint8_t min_humidity = HUMIDITY_INITIAL;
static uint8_t max_temperature = TEMPERATURE_INITIAL;
static enum SENSOR_EMERGENCY_CODE emergency_code = SENSOR_EMERGENCY_CODE_NONE;
static uint16_t node_id;

static int32_t time_offset = 0;

/* ACK / retransmission state */
static struct packet_sensor_data pending_packet;
static bool waiting_for_ack = false;
static bool ack_received = false;
static uint8_t attempts = 0;
static struct etimer ack_timer;
static uint16_t next_seq = 0;

__attribute__((unused)) static uint32_t synced_time(void) {
  return (uint32_t)((int32_t)clock_seconds() + time_offset);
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
  out_data.header.seq = next_seq++;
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

  /* Start waiting for ACK; keep a copy for retransmission */
  pending_packet = out_data;
  attempts = 0;
  waiting_for_ack = true;
  ack_received = false;
  etimer_set(&ack_timer, CLOCK_SECOND * ACK_TIMEOUT_S);

  reset_cycle();
}

static void udp_rx_callback(struct simple_udp_connection *c,
                            const uip_ipaddr_t *sender_addr,
                            uint16_t sender_port,
                            const uip_ipaddr_t *receiver_addr,
                            uint16_t receiver_port, const uint8_t *data,
                            uint16_t datalen) {
  printf("Received packet, len:%u\n", datalen);

  if (datalen < sizeof(struct packet_header)) {
    printf("Invalid packet\n");
    return;
  }

  const struct packet_header *hdr = (const struct packet_header *)data;

  /* ---- ACK ---- */
  if (hdr->packet_type == PACKET_TYPE_ACK) {
    struct packet_ack ack;

    if (datalen != sizeof(ack)) {
      printf("Invalid ACK length: %u\n", datalen);
      return;
    }

    memcpy(&ack, data, sizeof(ack));

    if (waiting_for_ack && ack.acked_seq == pending_packet.header.seq) {
      printf("2 acknowledgement received\n");
      ack_received = true;
      process_poll(&wildfire_sensor_node);
    }
    return;
  }

  /* ---- TIME SYNC ---- */
  if (hdr->packet_type == PACKET_TYPE_TIME_SYNC) {
    struct packet_time_sync sync;

    if (datalen != sizeof(sync)) {
      printf("Invalid time sync length: %u\n", datalen);
      return;
    }

    memcpy(&sync, data, sizeof(sync));

    time_offset = (int32_t)sync.master_time - (int32_t)clock_seconds();

    printf("Time synced, master_time: %lu, offset: %ld\n",
           (unsigned long)sync.master_time, (long)time_offset);
    return;
  }

  printf("Unexpected packet type: %u\n", hdr->packet_type);
}

static clock_time_t random_send_interval(void) {
  return CLOCK_SECOND * (1 + random_rand() % TIMEOUT_SENSOR_SEND_S);
}

PROCESS_THREAD(wildfire_sensor_node, ev, data) {
  static struct etimer sensor_timer;
  static struct etimer send_timer;
  static bool joined_dag = false;
  static uip_ipaddr_t dest_ipaddr;

  bool emergency;

  node_id = (linkaddr_node_addr.u8[LINKADDR_SIZE - 2] << 8) |
            linkaddr_node_addr.u8[LINKADDR_SIZE - 1];

  PROCESS_BEGIN();

  simple_udp_register(&udp_conn, UDP_CLIENT_PORT, NULL, UDP_SERVER_PORT,
                      udp_rx_callback);

  etimer_set(&sensor_timer, CLOCK_SECOND * SENSOR_CHECK_INTERVAL_S);

  etimer_set(&send_timer, random_send_interval());

  while (1) {
    PROCESS_WAIT_EVENT();

    if (attack_mode_updated) {
      printf("Updating attack modes\n");
      set_package_forwarding_callback(default_package_forward_callback);
      set_sinkhole(false);
      set_version_attack(false);
      if (attack_modes[AttackModeBlackhole]) {
        printf("Attack mode blackhole\n");
        set_package_forwarding_callback(black_hole_package_forward_callback);
      }
      if (attack_modes[AttackModeSelectiveForwarding]) {
        printf("Attack mode selective forwarding\n");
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

      emergency = check_sensor();

      /* Don't overwrite a packet that is still waiting for its ACK */
      if (emergency && joined_dag && !waiting_for_ack) {
        printf("Emergency detected, code: %u\n", emergency_code);

        send_sensor_package(&dest_ipaddr);

        etimer_set(&send_timer, random_send_interval());
      }
    }

    /* ---- ACK handling / retransmission ---- */
    if (waiting_for_ack) {
      if (ack_received) {
        waiting_for_ack = false;
        ack_received = false;
        etimer_stop(&ack_timer);
      } else if (etimer_expired(&ack_timer)) {
        if (attempts < MAX_ATTEMPTS && joined_dag) {
          attempts++;
          printf("1 package retry: %u\n", attempts);
          simple_udp_sendto(&udp_conn, &pending_packet, sizeof(pending_packet),
                            &dest_ipaddr);
          etimer_set(&ack_timer, CLOCK_SECOND * ACK_TIMEOUT_S);
        } else {
          printf("1 package lost attempts: %u\n", attempts);
          waiting_for_ack = false;
        }
      }
    }

    if (etimer_expired(&send_timer) && !waiting_for_ack) {
      if (joined_dag) {
        send_sensor_package(&dest_ipaddr);
      }

      etimer_set(&send_timer, random_send_interval());
    }
  }

  PROCESS_END();
}