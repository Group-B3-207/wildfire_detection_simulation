#ifndef COMMON_H
#define COMMON_H
#include "custom_standard_net/ipv6/uip.h"
#include "serial_parser.h"
#include <float.h>
#include <stdbool.h>
#include <stdint.h>
#define ENCRYPTION_ON 0

extern bool attack_mode_updated;
extern bool attack_modes[AttackModeAmount];
extern enum MOTE_TYPE node_type;
extern int current_parent;
extern uint16_t node_id;
extern uip_ipaddr_t const *backup_hop;
enum MOTE_TYPE {
  MOTE_TYPE_CENTRAL_SERVER = 0,
  MOTE_TYPE_BASE_STATION = 1,
  MOTE_TYPE_SENSOR_NODE = 2,
};

#define ROUTE_MAX_LEN 8
#define ACK_PORT 7777

enum ROUTE_TYPE { ROUTE_PREF = 0, ROUTE_BACKUP = 1 };
typedef struct {
  uint8_t ids[ROUTE_MAX_LEN];
  uint8_t len;
  enum ROUTE_TYPE backup;
} route_t;

enum PACKET_TYPE {
  PACKET_TYPE_SENSOR = 0,
  PACKET_TYPE_PROCESSED = 1,
  PACKET_TYPE_IDS_REPORT = 2,
  PACKET_TYPE_ACKNOWLEDGEMENT = 3,
};

enum SENSOR_EMERGENCY_CODE {
  SENSOR_EMERGENCY_CODE_NONE = 0,
  SENSOR_EMRGENCY_CODE_THRESHOLD_TEMPERATURE = 1,
};

struct packet_header {
  enum PACKET_TYPE packet_type;
  route_t route;
  uint16_t node_id;
  uint16_t package_id;
};

struct packet_processed_data {
  struct packet_header header;
  enum SENSOR_EMERGENCY_CODE emergency_code;
  uint64_t data_amount;
  uint8_t avg_temperature_value;
  uint8_t max_temperature_value;
  route_t alt_route; // NEW: len 0 = only one route was used
  uint32_t auth;
};

struct packet_sensor_data {
  struct packet_header header;
  enum SENSOR_EMERGENCY_CODE emergency_code;
  uint8_t temperature_value;
  uint8_t max_temperature_value;
};

struct ack_hop {
  uint16_t next_id; // this is encrypted with this hops key, if 0 then its the
                    // destination
  uint32_t tag;
};

struct packet_acknowledgement {
  struct packet_header header;
  route_t org_route;
  uint16_t acked_seq;
  uint32_t auth;
  uint8_t hop;
  struct ack_hop hops[ROUTE_MAX_LEN + 1];
};

#define IDS_MAX_NBRS 10

struct ids_nbr {
  uint16_t id;
  uint16_t rank;
};

struct packet_ids_report {
  struct packet_header header;
  uint16_t own_rank;
  uint16_t parent_id;
  uint8_t nbr_count;
  struct ids_nbr nbrs[IDS_MAX_NBRS];
};

#define MAX_NODES 64

extern uint32_t node_key;

extern uint16_t reg_ids[MAX_NODES];
extern uint32_t reg_keys[MAX_NODES];
extern uint8_t reg_types[MAX_NODES];
extern uint16_t reg_count;

#define UDP_CLIENT_PORT 8765
#define UDP_SERVER_PORT 5678

#define TIMEOUT_SENSOR_SEND_S 60
#define TIMEOUT_BASE_STATION_SEND_S 300
#define TIMEOUT_BASE_STATION_WAIT_S 100
#define TIMEOUT_CENTRAL_SERVER_WAIT_S 400

void calc_auth(struct packet_processed_data *out_data);

#endif
