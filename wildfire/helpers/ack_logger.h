#ifndef ACK_LOGGER_H
#define ACK_LOGGER_H

#include "common.h"
#include "helpers/logger.h"

#define LOG_MSG_PREFIX_ACK_SENT "ACK_SENT"
#define LOG_MSG_PREFIX_ACK_FORWARDED "ACK_FORWARDED"
#define LOG_MSG_PREFIX_ACK_RECEIVED "ACK_RECEIVED"
#define LOG_MSG_PREFIX_ACK_DROPPED "ACK_DROPPED"
#define LOG_MSG_PREFIX_PACKET_RETRY "PACKET_RETRY"
#define LOG_MSG_PREFIX_PACKET_LOST "PACKET_LOST"

static inline int ack_log_pre(enum MOTE_TYPE t, const char *ev) {
  const char *m = (t == MOTE_TYPE_BASE_STATION)     ? MOTE_TYPE_BASE
                  : (t == MOTE_TYPE_SENSOR_NODE)    ? MOTE_TYPE_SENSOR
                  : (t == MOTE_TYPE_CENTRAL_SERVER) ? MOTE_TYPE_CENTRAL
                                                    : "UNKNOWN";
  return snprintf(log_data, MAX_LOG_SIZE, "[%s]:[%s]: parent=%u,", m, ev,
                  get_neighbor_id(curr_instance.dag.preferred_parent));
}

static inline const char *log_ack_sent(enum MOTE_TYPE t, uint16_t packet_id,
                                       const uip_ipaddr_t *to) {
  int a = ack_log_pre(t, LOG_MSG_PREFIX_ACK_SENT);
  snprintf(log_data + a, MAX_LOG_SIZE - a - 1, "packet_id=%u,to=%u\n",
           packet_id, to ? to->u8[15] : 0);
  return log_data;
}

static inline const char *log_ack_received(enum MOTE_TYPE t, uint16_t packet_id,
                                           route_t const *route) {
  int a = ack_log_pre(t, LOG_MSG_PREFIX_ACK_RECEIVED);
  a += snprintf(log_data + a, MAX_LOG_SIZE - a - 1, "packet_id=%u,", packet_id);

  a += snprintf(log_data + a, MAX_LOG_SIZE - a - 1, "route=[");
  for (int i = 0; i < route->len; i++) {
    if (i == route->len - 1) {
      a += snprintf(log_data + a, MAX_LOG_SIZE - a - 1, "%u", route->ids[i]);
    } else {
      a += snprintf(log_data + a, MAX_LOG_SIZE - a - 1, "%u,", route->ids[i]);
    }
  }
  a += snprintf(log_data + a, MAX_LOG_SIZE - a - 1, "]\n");
  return log_data;
}

static inline const char *log_packet_retry(enum MOTE_TYPE t, uint16_t packet_id,
                                           uint8_t attempt) {
  int a = ack_log_pre(t, LOG_MSG_PREFIX_PACKET_RETRY);
  snprintf(log_data + a, MAX_LOG_SIZE - a - 1, "packet_id=%u,attempt=%u\n",
           packet_id, attempt);
  return log_data;
}

static inline const char *log_packet_lost(enum MOTE_TYPE t, uint16_t packet_id,
                                          uint8_t attempts) {
  int a = ack_log_pre(t, LOG_MSG_PREFIX_PACKET_LOST);
  snprintf(log_data + a, MAX_LOG_SIZE - a - 1, "packet_id=%u,attempts=%u\n",
           packet_id, attempts);
  return log_data;
}

static inline const char *log_ack_forwarded(enum MOTE_TYPE t,
                                            uint16_t packet_id, uint8_t next_id,
                                            uint8_t hop) {
  int a = ack_log_pre(t, LOG_MSG_PREFIX_ACK_FORWARDED);
  snprintf(log_data + a, MAX_LOG_SIZE - a - 1, "packet_id=%u,to=%u,hop=%u\n",
           packet_id, next_id, hop);
  return log_data;
}

static inline const char *log_ack_dropped(enum MOTE_TYPE t, uint16_t packet_id,
                                          const char *reason) {
  int a = ack_log_pre(t, LOG_MSG_PREFIX_ACK_DROPPED);
  snprintf(log_data + a, MAX_LOG_SIZE - a - 1, "packet_id=%u,reason=%s\n",
           packet_id, reason);
  return log_data;
}

#endif
