#include "../../helpers/common.h"
#include "package_forward_callbacks.h"
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

static void reset_ctxt(struct base_station_callback_ctxt_t *bs_ctxt) {
  bs_ctxt->total_temperature_value = 0;
  bs_ctxt->total_humidity_value = 0;
  bs_ctxt->stored_data_amount = 0;
  bs_ctxt->extra_hum = 0;
  bs_ctxt->extra_temp = 0;
  bs_ctxt->packet_copy.jump_counter = 0;

  // Swap packet_copy with the outgoing packet.
  memcpy(&bs_ctxt->out_packet, &bs_ctxt->packet_copy,
         sizeof(bs_ctxt->packet_copy));

  memset(&bs_ctxt->packet_copy, 0, sizeof(bs_ctxt->packet_copy));
  bs_ctxt->packet_copy.min_humidity_value = UINT8_MAX;
}
static void assign_packet_copy(struct base_station_callback_ctxt_t *bs_ctxt) {
  bs_ctxt->packet_copy.avg_humidity_value =
      bs_ctxt->total_humidity_value /
      (bs_ctxt->stored_data_amount + bs_ctxt->extra_hum);
  bs_ctxt->packet_copy.avg_temperature_value =
      bs_ctxt->total_temperature_value /
      (bs_ctxt->stored_data_amount + bs_ctxt->extra_temp);
  bs_ctxt->packet_copy.data_amount = bs_ctxt->stored_data_amount;
  bs_ctxt->packet_copy.header.packet_type = PACKET_TYPE_PROCESSED;
  bs_ctxt->packet_copy.header.node_id = *bs_ctxt->mote_id;
}
static void
extract_tempature_values(struct base_station_callback_ctxt_t *bs_ctxt,
                         const struct packet_sensor_data *payload) {
  bs_ctxt->total_humidity_value += payload->humidity_value;
  if (payload->humidity_value != payload->min_humidity_value) {
    bs_ctxt->total_humidity_value += payload->min_humidity_value;
    bs_ctxt->extra_hum += 1;
  }
  bs_ctxt->total_temperature_value += payload->temperature_value;
  if (payload->temperature_value != payload->max_temperature_value) {
    bs_ctxt->total_temperature_value += payload->max_temperature_value;
    bs_ctxt->extra_temp += 1;
  }
  if (bs_ctxt->packet_copy.max_temperature_value <
      payload->max_temperature_value) {
    bs_ctxt->packet_copy.max_temperature_value = payload->max_temperature_value;
  }
  if (bs_ctxt->packet_copy.min_humidity_value > payload->min_humidity_value) {
    bs_ctxt->packet_copy.min_humidity_value = payload->min_humidity_value;
  }
}
static uint8_t can_write(struct base_station_callback_ctxt_t *bs_ctxt,
                         const struct packet_sensor_data *payload) {
  if (!etimer_expired(&bs_ctxt->timer)) {
    if (payload->emergency_code == SENSOR_EMERGENCY_CODE_NONE) {
      return false;
    }
    printf("payload has error: %u\n", payload->emergency_code);
  }
  if (bs_ctxt->data_ready) {
    return false;
  }
  return true;
}
drop_packet_t
base_station_package_forward_callback(const struct packet_sensor_data *payload,
                                      uint16_t len, void *ctxt) {

  if (!ctxt) {
    printf("base station callback no ctxt provided\n");
    return DROP_PACKET;
  }
  struct packet_header *header = (struct packet_header *)payload;
  if (header->packet_type != PACKET_TYPE_SENSOR) {
    return !DROP_PACKET;
  }
  struct base_station_callback_ctxt_t *bs_ctxt =
      (struct base_station_callback_ctxt_t *)ctxt;
  printf("Forward payload, hum %u, temp %u, min hum %u, max temp %u\n",
         payload->humidity_value, payload->temperature_value,
         payload->min_humidity_value, payload->max_temperature_value);

  extract_tempature_values(bs_ctxt, payload);
  bs_ctxt->stored_data_amount += 1;

  if (payload->emergency_code != SENSOR_EMERGENCY_CODE_NONE) {
    bs_ctxt->packet_copy.emergency_code = payload->emergency_code;
  }
  if (!can_write(bs_ctxt, payload)) {
    return DROP_PACKET;
  }
  etimer_reset(&bs_ctxt->timer);

  assign_packet_copy(bs_ctxt);

  reset_ctxt(bs_ctxt);

  bs_ctxt->data_ready = true;
  process_poll(bs_ctxt->name);
  return DROP_PACKET;
}

drop_packet_t selective_forwarding_package_forward_callback_base(
    const struct packet_sensor_data *payload, uint16_t len, void *ctxt) {

  if (!ctxt) {
    printf("base station callback no ctxt provided\n");
    return DROP_PACKET;
  }

  struct packet_header *header = (struct packet_header *)payload;
  if (header->packet_type != PACKET_TYPE_SENSOR) {
    if (header->packet_type == PACKET_TYPE_PROCESSED) {
      struct packet_processed_data *processed =
          (struct packet_processed_data *)payload;
      if (processed->emergency_code != SENSOR_EMERGENCY_CODE_NONE) {
        return DROP_PACKET;
      }
    }
    return !DROP_PACKET;
  }
  struct base_station_callback_ctxt_t *bs_ctxt =
      (struct base_station_callback_ctxt_t *)ctxt;
  printf("Forward payload, hum %u, temp %u, min hum %u, max temp %u\n",
         payload->humidity_value, payload->temperature_value,
         payload->min_humidity_value, payload->max_temperature_value);
  if (payload->emergency_code != SENSOR_EMERGENCY_CODE_NONE) {
    return DROP_PACKET;
  }

  extract_tempature_values(bs_ctxt, payload);
  bs_ctxt->stored_data_amount += 1;

  if (payload->emergency_code != SENSOR_EMERGENCY_CODE_NONE) {
    bs_ctxt->packet_copy.emergency_code = payload->emergency_code;
  }
  if (!can_write(bs_ctxt, payload)) {
    return DROP_PACKET;
  }
  etimer_reset(&bs_ctxt->timer);

  assign_packet_copy(bs_ctxt);

  reset_ctxt(bs_ctxt);

  bs_ctxt->data_ready = true;
  process_poll(bs_ctxt->name);
  return DROP_PACKET;
}
