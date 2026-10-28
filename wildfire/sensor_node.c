#include "contiki.h"
#include "helpers/common.h"
#include "net/ipv6/simple-udp.h"
#include "net/linkaddr.h"
#include "net/netstack.h"
#include "net/routing/routing.h"
#include "random.h"
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include <stdio.h>
PROCESS(wildfire_sensor_node, "Sensor node process");
AUTOSTART_PROCESSES(&wildfire_sensor_node);

enum MOTE_TYPE node_type = MOTE_TYPE_SENSOR_NODE;

// Packet types and structures
/*Already in Common h
#define PACKET_TYPE_TIME_SYNC 3
struct packet_time_sync {
  struct packet_header header;
  uint32_t master_time;
};
*/

#define SENSOR_CHECK_INTERVAL_S 10

// Simulated sensor ranges and emergency thresholds
#define TEMPERATURE_INITIAL 25
#define TEMPERATURE_MAX 100
#define HUMIDITY_INITIAL 50
#define HUMIDITY_MAX 100
#define THRESHOLD_TEMPERATURE 50
#define THRESHOLD_HUMIDITY 15
#define SMOKE_PROBABILITY 200 // 1 in N readings detects smoke

static struct simple_udp_connection udp_conn;

// static values so when the node "sleeps" it will resume with the same values
static uint8_t temperature = TEMPERATURE_INITIAL;
static uint8_t humidity = HUMIDITY_INITIAL;
static uint8_t min_humidity = HUMIDITY_INITIAL;
static uint8_t max_temperature = TEMPERATURE_INITIAL;
static enum SENSOR_EMERGENCY_CODE emergency_code = SENSOR_EMERGENCY_CODE_NONE;
static uint16_t node_id;

// Offset between our clock and the master clock set by time_sync packets
static int32_t time_offset = 0;

// Returns the current time in seconds adjusted by the time offset
static uint32_t synced_time(void) {
  return (uint32_t)((int32_t)clock_seconds() + time_offset);
}

// random function to simulate sensor data changes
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

// Resets the low humidity and max temperature values
static void reset_cycle(void) {
  min_humidity = humidity;
  max_temperature = temperature;
  emergency_code = SENSOR_EMERGENCY_CODE_NONE;
}

// Reads simulated sensors, returns true if an emergency was detected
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

// creates and sends a sensor data packet to the specified destination IP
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

  printf("[t=%lu] Sending sensor package, temp: %u, hum: %u, max_temp: %u, "
         "low_hum: %u, emergency: %u\n",
         (unsigned long)synced_time(), out_data.temperature_value,
         out_data.humidity_value, out_data.max_temperature_value,
         out_data.min_humidity_value, out_data.emergency_code);

  // Send the packet via UDP, udp_conn, data package, size of data package,
  // destination IP address
  simple_udp_sendto(&udp_conn, &out_data, sizeof(out_data), dest_ipaddr);
  reset_cycle();
}

// callback function to handle time sync packets
static void udp_rx_callback(struct simple_udp_connection *c,
                            const uip_ipaddr_t *sender_addr,
                            uint16_t sender_port,
                            const uip_ipaddr_t *receiver_addr,
                            uint16_t receiver_port, const uint8_t *data,
                            uint16_t datalen) {
  struct packet_time_sync sync;

  // Check if the received packet is a time sync and has correct length
  printf("Received packet, len:%u\n", datalen);
  if (datalen != sizeof(struct packet_time_sync)) {
    printf("Invalid packet\n");
    return;
  }

  // Copy the received data into the sync structure and check the packet type
  memcpy(&sync, data, sizeof(sync));
  if (sync.header.packet_type != PACKET_TYPE_TIME_SYNC) {
    printf("Unexpected packet type: %u\n", sync.header.packet_type);
    return;
  }
  // Calculate the time offset based on the master time and local clock
  time_offset = (int32_t)sync.master_time - (int32_t)clock_seconds();
  printf("Time synced, master_time: %lu, offset: %ld\n",
         (unsigned long)sync.master_time, (long)time_offset);
}

// Generates a random interval to avoid collisions and synchronize sensor
// readings across nodes
static clock_time_t random_send_interval(void) {
  // Random interval between 1 and TIMEOUT_SENSOR_SEND_S seconds
  return CLOCK_SECOND * (1 + random_rand() % TIMEOUT_SENSOR_SEND_S);
}

// Main process for the sensor node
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
    PROCESS_WAIT_EVENT_UNTIL(etimer_expired(&sensor_timer) ||
                             etimer_expired(&send_timer));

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
