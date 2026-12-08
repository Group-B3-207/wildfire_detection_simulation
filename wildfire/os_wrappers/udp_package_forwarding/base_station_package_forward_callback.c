#include "../../helpers/common.h"
#include "helpers/logger.h"
#include "package_forward_callbacks.h"
#include <random.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "net/ipv6/uip.h"

static void reset_ctxt(struct base_station_callback_ctxt_t *bs_ctxt) {
  bs_ctxt->total_temperature_value = 0;
  bs_ctxt->stored_data_amount = 0;
  bs_ctxt->extra_temp = 0;

  // Swap packet_copy with the outgoing packet.
  memcpy(&bs_ctxt->out_packet, &bs_ctxt->packet_copy,
         sizeof(bs_ctxt->packet_copy));

  memset(&bs_ctxt->packet_copy, 0, sizeof(bs_ctxt->packet_copy));
}
static bool is_fire_risk(const struct packet_sensor_data *payload) {
  if (payload->header.packet_type == PACKET_TYPE_PROCESSED) {
    const struct packet_processed_data *processed =
        (const struct packet_processed_data *)payload;
    return processed->emergency_code != SENSOR_EMERGENCY_CODE_NONE;
  }
  return payload->emergency_code != SENSOR_EMERGENCY_CODE_NONE;
}

static void log_received_package(const struct packet_sensor_data *payload) {
  const struct packet_header *header = &payload->header;
  uint16_t src = (UIP_IP_BUF->srcipaddr.u8[14] << 8) |
                 UIP_IP_BUF->srcipaddr.u8[15];
  uint8_t hops = UIP_IP_BUF->ttl <= UIP_TTL ? UIP_TTL - UIP_IP_BUF->ttl : 0;

  printf("[PARSE][BASE]:[PACKAGE_RECEIVED]: packet_type=%u,src=%u,node_id=%u,"
         "hops=%u,packet_id=%u,data=%s\n",
         (unsigned)header->packet_type, src, header->node_id, hops,
         header->package_id, is_fire_risk(payload) ? "fire" : "no_fire");
}

static void assign_packet_copy(struct base_station_callback_ctxt_t *bs_ctxt) {
  bs_ctxt->packet_copy.avg_temperature_value =
      bs_ctxt->total_temperature_value /
      (bs_ctxt->stored_data_amount + bs_ctxt->extra_temp);
  bs_ctxt->packet_copy.data_amount = bs_ctxt->stored_data_amount;
  bs_ctxt->packet_copy.header.packet_type = PACKET_TYPE_PROCESSED;
  bs_ctxt->packet_copy.header.node_id = *bs_ctxt->mote_id;
  bs_ctxt->packet_copy.header.package_id = random_rand() % UINT16_MAX;
}
static void
extract_tempature_values(struct base_station_callback_ctxt_t *bs_ctxt,
                         const struct packet_sensor_data *payload) {
  bs_ctxt->total_temperature_value += payload->temperature_value;
  if (payload->temperature_value != payload->max_temperature_value) {
    bs_ctxt->total_temperature_value += payload->max_temperature_value;
    bs_ctxt->extra_temp += 1;
  }
  if (bs_ctxt->packet_copy.max_temperature_value <
      payload->max_temperature_value) {
    bs_ctxt->packet_copy.max_temperature_value = payload->max_temperature_value;
  }
}
static uint8_t can_write(struct base_station_callback_ctxt_t *bs_ctxt,
                         const struct packet_sensor_data *payload) {
  if (!etimer_expired(&bs_ctxt->timer)) {
    if (payload->emergency_code == SENSOR_EMERGENCY_CODE_NONE) {
      return false;
    }
    if (payload->emergency_code == SENSOR_EMRGENCY_CODE_THRESHOLD_TEMPERATURE) {
      LOG_INFO(log_sensor_threshold(node_type, payload->max_temperature_value))
    }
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
  log_received_package(payload);
  if (header->packet_type != PACKET_TYPE_SENSOR) {
    if (header->packet_type == PACKET_TYPE_PROCESSED) {
      LOG_INFO(log_base_package_forward(
          node_type, (struct packet_processed_data *)payload))
    }
    return !DROP_PACKET;
  }
  struct base_station_callback_ctxt_t *bs_ctxt =
      (struct base_station_callback_ctxt_t *)ctxt;
  LOG_INFO(log_sensor_package_forwarded(node_type, payload))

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
  log_received_package(payload);
  if (header->packet_type != PACKET_TYPE_SENSOR) {
    if (header->packet_type == PACKET_TYPE_PROCESSED) {
      struct packet_processed_data *processed =
          (struct packet_processed_data *)payload;
      if (processed->emergency_code != SENSOR_EMERGENCY_CODE_NONE) {
        LOG_INFO(log_selective_processed_dropped(node_type, processed))
        return DROP_PACKET;
      }
    }
    return !DROP_PACKET;
  }
  struct base_station_callback_ctxt_t *bs_ctxt =
      (struct base_station_callback_ctxt_t *)ctxt;

  LOG_INFO(log_sensor_package_forwarded(node_type, payload))
  if (payload->emergency_code != SENSOR_EMERGENCY_CODE_NONE) {
    LOG_INFO(log_selective_sensor_dropped(node_type, payload))
    return DROP_PACKET;
  }

  LOG_INFO(log_sensor_package_forwarded(node_type, payload))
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