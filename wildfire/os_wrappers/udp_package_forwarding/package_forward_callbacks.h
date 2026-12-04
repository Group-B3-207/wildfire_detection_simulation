#ifndef PACKAGE_FORWARD_CALLBACKS_H
#define PACKAGE_FORWARD_CALLBACKS_H
#define ACK_QUEUE_LEN 4

#include "../../helpers/common.h"
#include "contiki.h"
#include <stdint.h>
#include "contiki.h"
#include "net/ipv6/uip.h"
#define DROP_PACKET 1

typedef uint8_t drop_packet_t;

typedef drop_packet_t (*package_forwarding_callback_t)(
    const struct packet_sensor_data *, uint16_t, void *);
extern void *ctxt;
extern package_forwarding_callback_t package_forward_callback;
extern package_forwarding_callback_t swap_callback;
extern uint8_t should_swap_callback;

void set_package_forwarding_callback(package_forwarding_callback_t);

void set_package_forwarding_ctxt(void *_ctxt);

// Different types of package forward callbacks
drop_packet_t
default_package_forward_callback(const struct packet_sensor_data *packet_data,
                                 uint16_t len, void *ctxt);
drop_packet_t base_station_package_forward_callback(
    const struct packet_sensor_data *packet_data, uint16_t len, void *ctxt);

drop_packet_t selective_forwarding_package_forward_callback_sensor(
    const struct packet_sensor_data *packet_data, uint16_t len, void *ctxt);

drop_packet_t selective_forwarding_package_forward_callback_base(
    const struct packet_sensor_data *packet_data, uint16_t len, void *ctxt);

drop_packet_t black_hole_package_forward_callback(
    const struct packet_sensor_data *packet_data, uint16_t len, void *ctxt);

struct pending_ack {
    uip_ipaddr_t addr;
    uint16_t port;
    uint16_t package_id;
};

struct base_station_callback_ctxt_t {
  // Specific for callback
  struct packet_processed_data packet_copy;
  struct packet_processed_data out_packet;
  uint64_t total_temperature_value;
  uint64_t stored_data_amount;
  uint64_t extra_temp;
  struct etimer timer;
  uint8_t data_ready;

  // General values
  float *x_cordinates;
  float *y_cordinates;
  uint16_t *mote_id;
  struct process *name;

  // acknowledgement
  struct pending_ack ack_queue[ACK_QUEUE_LEN];
  uint8_t ack_head;
  uint8_t ack_count;
};

#endif
