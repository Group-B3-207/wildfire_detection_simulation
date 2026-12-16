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

drop_packet_t
default_package_forward_callback(const struct packet_sensor_data *packet_data,
                                 uint16_t len, void *ctxt) {
  struct packet_header *header = (struct packet_header *)packet_data;
  if (header->packet_type == PACKET_TYPE_SENSOR) {
    APP_LOG_INFO(log_sensor_package_forwarded(node_type, packet_data))
  } else if (header->packet_type == PACKET_TYPE_PROCESSED) {
    APP_LOG_INFO(log_base_package_forward(
        node_type, (struct packet_processed_data *)packet_data))
    if (header->route_type == ROUTE_BACKUP) {
      backup_hop = route_get_backup_ipaddr();
      header->route_type = route_get_backup_route()->backup;
    } else {
      header->route_type = route_get_own()->backup;
    }
  }
  UIP_UDP_BUF->udpchksum = 0;
  UIP_UDP_BUF->udpchksum = ~(uip_udpchksum());
  if (UIP_UDP_BUF->udpchksum == 0) {
    UIP_UDP_BUF->udpchksum = 0xffff;
  }
  return !DROP_PACKET;
}

drop_packet_t selective_forwarding_package_forward_callback_sensor(
    const struct packet_sensor_data *packet_data, uint16_t len, void *ctxt) {

  struct packet_header *header = (struct packet_header *)packet_data;
  if ((random_rand() % 100) < SELECTIVE_DROP_PERCENT) {
    if (header->packet_type == PACKET_TYPE_SENSOR) {
      APP_LOG_INFO(log_selective_sensor_dropped(node_type, packet_data))
    } else if (header->packet_type == PACKET_TYPE_PROCESSED) {
      APP_LOG_INFO(log_selective_processed_dropped(
          node_type, (struct packet_processed_data *)packet_data))
    }
    return DROP_PACKET;
  }

  if (header->packet_type == PACKET_TYPE_SENSOR) {
    APP_LOG_INFO(log_sensor_package_forwarded(node_type, packet_data))
  } else if (header->packet_type == PACKET_TYPE_PROCESSED) {
    APP_LOG_INFO(log_base_package_forward(
        node_type, (struct packet_processed_data *)packet_data))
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
