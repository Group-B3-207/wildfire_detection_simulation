#include "package_forward_callbacks.h"
#include "../../helpers/common.h"
#include <stdio.h>
#include <string.h>

void set_package_forwarding_callback(
    package_forwarding_callback_t _package_forward_callback) {
  swap_callback = _package_forward_callback;
  should_swap_callback = 1;
}

void set_package_forwarding_ctxt(void *_ctxt) { ctxt = _ctxt; }

drop_packet_t
default_package_forward_callback(const struct packet_sensor_data *packet_data,
                                 uint16_t len, void *ctxt) {
  return !DROP_PACKET;
}

drop_packet_t selective_forwarding_package_forward_callback_sensor(
    const struct packet_sensor_data *packet_data, uint16_t len, void *ctxt) {
  if (packet_data->emergency_code != SENSOR_EMERGENCY_CODE_NONE) {
    return DROP_PACKET;
  }
  return !DROP_PACKET;
}

drop_packet_t black_hole_package_forward_callback(
    const struct packet_sensor_data *packet_data, uint16_t len, void *ctxt) {
  return DROP_PACKET;
}
