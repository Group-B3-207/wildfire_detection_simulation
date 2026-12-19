#include "package_forward_callbacks.h"
#include "dio_info.h"
#include "helpers/common.h"
#include "helpers/logger.h"
#include "lib/random.h"

#define SELECTIVE_DROP_PERCENT 25

void set_package_forwarding_callback(
    package_forwarding_callback_t _package_forward_callback) {
  swap_callback = _package_forward_callback;
  should_swap_callback = 1;
}

void set_package_forwarding_ctxt(void *_ctxt) { ctxt = _ctxt; }
drop_packet_t default_package_forward_callback(const struct packet_sensor_data *packet_data,
                                 uint16_t len, void *ctxt) {
  if(false){

  
  const struct packet_header *header =
      (const struct packet_header *)packet_data;
  uint8_t self = linkaddr_node_addr.u8[LINKADDR_SIZE - 1];

  backup_hop = NULL; /* never leave a stale override behind */

  if (len < sizeof(struct packet_header)) {
    return !DROP_PACKET;
  }

  if (header->packet_type == PACKET_TYPE_SENSOR) {
    APP_LOG_INFO(log_sensor_package_forwarded(node_type, packet_data))
  } else if (header->packet_type == PACKET_TYPE_PROCESSED) {
    const route_t *r = &header->route;
    int idx = -1;
    uint8_t i;

    if (len >= sizeof(struct packet_processed_data)) {
      APP_LOG_INFO(log_base_package_forward(
          node_type, (struct packet_processed_data *)packet_data))
    }

    /* honest nodes never produce this, so drop it */
    if (r->len == 0 || r->len > ROUTE_MAX_LEN) {
      return DROP_PACKET;
    }

    for (i = 0; i < r->len; i++) {
      if (r->ids[i] == self) {
        idx = i;
        break;
      }
    }

    /* idx > 0: next hop is the entry closer to the gateway.
     * Otherwise (not on the route, or last in the list) use normal RPL. */
    if (idx > 0) {
      backup_hop = ipaddr_from_id(r->ids[idx - 1]);
    }
    if (!backup_hop && node_type != MOTE_TYPE_BASE_STATION) {
      return DROP_PACKET;
    }
  }

  }
  backup_hop = NULL;

  
  return !DROP_PACKET;
}

static uint32_t selective_forward_counter = 0;

drop_packet_t selective_forwarding_package_callback(
    const struct packet_sensor_data *packet_data, uint16_t len, void *ctxt) {
  const struct packet_header *header =
      (const struct packet_header *)packet_data;
  uint8_t self = linkaddr_node_addr.u8[LINKADDR_SIZE - 1];

  backup_hop = NULL;

  if (len < sizeof(struct packet_header)) {
    return !DROP_PACKET;
  }

  if (header->packet_type == PACKET_TYPE_SENSOR) {
    APP_LOG_INFO(log_sensor_package_forwarded(node_type, packet_data))

  } else if (header->packet_type == PACKET_TYPE_PROCESSED) {
    const route_t *r = &header->route;
    int idx = -1;
    uint8_t i;

    if (len >= sizeof(struct packet_processed_data)) {
      APP_LOG_INFO(log_base_package_forward(
          node_type, (struct packet_processed_data *)packet_data))
    }

    if (r->len == 0 || r->len > ROUTE_MAX_LEN) {
      return DROP_PACKET;
    }

    for (i = 0; i < r->len; i++) {
      if (r->ids[i] == self) {
        idx = i;
        break;
      }
    }

    /* Selective forwarding attack: drop every third packet. */
    selective_forward_counter++;

    if (selective_forward_counter % 3 == 0) {
      APP_LOG_INFO(log_selective_processed_dropped(
          node_type, (struct packet_processed_data *)packet_data))
      printf("[SELECTIVE_F]:[PACKAGE_DROPPED]");
      return DROP_PACKET;
    }

    if (idx > 0) {
      backup_hop = ipaddr_from_id(r->ids[idx - 1]);
    }

    if (!backup_hop && node_type != MOTE_TYPE_BASE_STATION) {
      printf("[SELECTIVE_F]:[PACKAGE_DROPPED]");
      return DROP_PACKET;
    }
  }

  return !DROP_PACKET;
}

drop_packet_t black_hole_package_forward_callback(
    const struct packet_sensor_data *packet_data, uint16_t len, void *ctxt) {
  struct packet_header *header = (struct packet_header *)packet_data;

  if (header->packet_type == PACKET_TYPE_SENSOR) {
    APP_LOG_INFO(log_blackhole_sensor_dropped(node_type, packet_data))
  } else if (header->packet_type == PACKET_TYPE_PROCESSED) {
    APP_LOG_INFO(log_blackhole_procseed_dropped(
        node_type, (struct packet_processed_data *)packet_data))
  }

  return DROP_PACKET;
}
