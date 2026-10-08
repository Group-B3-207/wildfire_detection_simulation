#ifndef COMMON_H
#define COMMON_H
#include <stdint.h>

enum PACKET_TYPE { PACKET_TYPE_SENSOR, PACKET_TYPE_COMPRESSED };
struct packet_header {
  uint16_t node_id;
  enum PACKET_TYPE header_type;
  uint8_t packet_data;
};
#define UDP_CLIENT_PORT 8765
#define UDP_SERVER_PORT 5678

#endif
