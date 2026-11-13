#ifndef COMMON_H
#define COMMON_H
#include "serial_parser.h"
#include <float.h>
#include <stdbool.h>
#include <stdint.h>

extern bool attack_mode_updated;
extern bool attack_modes[AttackModeAmount];

enum MOTE_TYPE {
  MOTE_TYPE_CENTRAL_SERVER = 0,
  MOTE_TYPE_BASE_STATION = 1,
  MOTE_TYPE_SENSOR_NODE = 2,
};

enum PACKET_TYPE {
  PACKET_TYPE_SENSOR,
  PACKET_TYPE_PROCESSED,
  PACKET_TYPE_DATA_REQUEST,
  PACKET_TYPE_TIME_SYNC,
  PACKET_TYPE_ACKNOWLEDGEMENT
};

enum SENSOR_EMERGENCY_CODE {
  SENSOR_EMERGENCY_CODE_NONE,
  SENSOR_EMERGENCY_CODE_SMOKE,
  SENSOR_EMRGENCY_CODE_THRESHOLD_TEMPERATURE,
  SENSOR_EMRGENCY_CODE_THRESHOLD_HUMIDITY,
};

struct packet_header {
  enum PACKET_TYPE packet_type;
  uint16_t node_id;
  uint16_t seq;
};

struct packet_sensor_data {
  struct packet_header header;
  enum SENSOR_EMERGENCY_CODE emergency_code;
  uint8_t humidity_value;
  uint8_t temperature_value;
  uint8_t min_humidity_value;
  uint8_t max_temperature_value;
  uint8_t jump_counter;
};

struct packet_processed_data {
  struct packet_header header;
  enum SENSOR_EMERGENCY_CODE emergency_code;
  uint64_t data_amount;
  uint8_t avg_humidity_value;
  uint8_t avg_temperature_value;
  uint8_t min_humidity_value;
  uint8_t max_temperature_value;
  uint8_t jump_counter;
};

struct data_request {
  struct packet_header header;
};

struct packet_acknowledgement {
  struct packet_header header;
  uint16_t acked_seq;
};

struct packet_time_sync {
  struct packet_header header;
  uint32_t master_time;
};
#define UDP_CLIENT_PORT 8765
#define UDP_SERVER_PORT 5678

#define TIMEOUT_SENSOR_SEND_S 60
#define TIMEOUT_BASE_STATION_SEND_S 300
#define TIMEOUT_BASE_STATION_WAIT_S 100
#define TIMEOUT_CENTRAL_SERVER_WAIT_S 400

#endif
