#include "logger.h"
#include "common.h"
#include "custom_standard_net/linkaddr.h"

#include "custom_standard_net/routing/rpl-lite/rpl.h"
//
#include "custom_standard_net/routing/rpl-lite/rpl-types.h"
#include "rpl-neighbor.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

char log_data[MAX_LOG_SIZE];
static const char *parse_mote_type(enum MOTE_TYPE mote_type) {
  switch (mote_type) {
  case MOTE_TYPE_BASE_STATION:
    return MOTE_TYPE_BASE;
  case MOTE_TYPE_SENSOR_NODE:
    return MOTE_TYPE_SENSOR;
  case MOTE_TYPE_CENTRAL_SERVER:
    return MOTE_TYPE_CENTRAL;
  default:
    return "UNKNOWN";
  }
}

/*
static const char *parse_packet_type(enum PACKET_TYPE packet_type) {
  switch (packet_type) {
  case PACKET_TYPE_PROCESSED:
    return PACKET_TYPE_PROCESSED_TEXT;

  case PACKET_TYPE_SENSOR:
    return PACKET_TYPE_SENSOR_TEXT;
  }
}

static const char *parse_log_type(enum LOGType log_type) {
  switch (log_type) {
  case LOG_TYPE_INFO:
    return LOG_PREFIX_INFO;
  case LOG_TYPE_DEBUG:
    return LOG_PREFIX_DEBUG;
  case LOG_TYPE_WARNING:
    return LOG_PREFIX_WARNING;
  case LOG_TYPE_ERROR:
    return LOG_PREFIX_ERROR;
  }
}
static const char *parse_sensor_code(enum SENSOR_EMERGENCY_CODE code) {
  switch (code) {
  case SENSOR_EMERGENCY_CODE_NONE:
    return SENSOR_CODE_NONE;
  case SENSOR_EMRGENCY_CODE_THRESHOLD_TEMPERATURE:
    return SENSOR_CODE_THRESHOLD;
  }
}

*/
static const char *parse_log_msg_type(enum LOGMsgType msg_type) {
  switch (msg_type) {
  case LOG_MSG_TYPE_SENSOR_PACKAGE_SENT:
    return LOG_MSG_PREFIX_SENSOR_PACKAGE_SENT;
  case LOG_MSG_TYPE_SENSOR_PACKAGE_RECEIVED:
    return LOG_MSG_PREFIX_SENSOR_PACKAGE_RECEIVED;
  case LOG_MSG_TYPE_SENSOR_PACKAGE_FORWARDED:
    return LOG_MSG_PREFIX_SENSOR_PACKAGE_FORWARDED;
  case LOG_MSG_TYPE_BLACKHOLE_SENSOR_DROPPED:
    return LOG_MSG_PREFIX_BLACKHOLE_SENSOR_DROPPED;
  case LOG_MSG_TYPE_SELECTIVE_FORWARD_SENSOR_DROPPED:
    return LOG_MSG_PREFIX_SELECTIVE_FORWARD_SENSOR_DROPPED;

  case LOG_MSG_TYPE_BASE_PACKAGE_SENT:
    return LOG_MSG_PREFIX_BASE_PACKAGE_SENT;
  case LOG_MSG_TYPE_BASE_PACKAGE_RECEIVED:
    return LOG_MSG_PREFIX_BASE_PACKAGE_RECEIVED;
  case LOG_MSG_TYPE_BASE_PACKAGE_FORWARDED:
    return LOG_MSG_PREFIX_BASE_PACKAGE_FORWARDED;
  case LOG_MSG_TYPE_BLACKHOLE_BASE_DROPPED:
    return LOG_MSG_PREFIX_BLACKHOLE_BASE_DROPPED;
  case LOG_MSG_TYPE_SELECTIVE_FORWARD_BASE_DROPPED:
    return LOG_MSG_PREFIX_SELECTIVE_FORWARD_BASE_DROPPED;

  case LOG_MSG_TYPE_JOINED_DAG:
    return LOG_MSG_PREFIX_JOINED_DAG;
  case LOG_MSG_TYPE_LEFT_DAG:
    return LOG_MSG_PREFIX_LEFT_DAG;
  case LOG_MSG_TYPE_UPDATED_MODES:
    return LOG_MSG_PREFIX_UPDATED_MODES;
  case LOG_MSG_TYPE_SENSOR_THRESHOLD:
    return LOG_MSG_PREFIX_SENSOR_THRESHOLD;
  case LOG_MSG_TYPE_PARENT_SWAPPED:
    return LOG_MSG_PREFIX_PARENT_SWAPPED;
  case LOG_MSG_TYPE_PARENT_AQUIRED:
    return LOG_MSG_PREFIX_PARENT_AQUIRED;

  case LOG_MSG_TYPE_DIO_SENT:
    return LOG_MSG_PREFIX_DIO_SENT;
  case LOG_MSG_TYPE_DAO_SENT:
    return LOG_MSG_PREFIX_DAO_SENT;
  case LOG_MSG_TYPE_DIS_SENT:
    return LOG_MSG_PREFIX_DIS_SENT;

  case LOG_MSG_TYPE_DIO_RECEIVED:
    return LOG_MSG_PREFIX_DIO_RECEIVED;
  case LOG_MSG_TYPE_DAO_RECEIVED:
    return LOG_MSG_PREFIX_DAO_RECEIVED;
  case LOG_MSG_TYPE_DIS_RECEIVED:
    return LOG_MSG_PREFIX_DIS_RECEIVED;

  case LOG_MSG_TYPE_IDS_REPORT:
    return LOG_MSG_PREFIX_IDS_REPORT;
  default:
    return "UNKNOWN";
  }
}

int get_neighbor_id(rpl_nbr_t *parent) {
  int parent_id = 0;
  if (curr_instance.dag.preferred_parent) {
    const linkaddr_t *linkr = rpl_neighbor_get_lladdr(parent);
    if (linkr) {
      parent_id = linkr->u8[LINKADDR_SIZE - 1];
    }
  }
  return parent_id;
}

static int write_pre(enum MOTE_TYPE mote_type, enum LOGMsgType msg_type) {

  return snprintf(log_data, MAX_LOG_SIZE, "[%s]:[%s]: parent=%u,",
                  parse_mote_type(mote_type), parse_log_msg_type(msg_type),
                  get_neighbor_id(curr_instance.dag.preferred_parent));
}

static int write_sensor_package(enum MOTE_TYPE mote_type,
                                enum LOGMsgType msg_type,
                                const struct packet_sensor_data *sensor_data) {
  int a = write_pre(mote_type, msg_type);
  return snprintf(log_data + a, MAX_LOG_SIZE - a - 1,
                  "packet_id=%u,code=%u,temp=%u,max=%u\n",
                  sensor_data->header.package_id, sensor_data->emergency_code,
                  sensor_data->temperature_value,
                  sensor_data->max_temperature_value);
}

static int
write_procssed_package(enum MOTE_TYPE mote_type, enum LOGMsgType msg_type,
                       const struct packet_processed_data *procssed_data) {

  int a = write_pre(mote_type, msg_type);
  a +=
      snprintf(log_data + a, MAX_LOG_SIZE - a - 1,
               "packet_id=%u,code=%u,amount=%lu,temp=%u,max=%u\n",
               procssed_data->header.package_id, procssed_data->emergency_code,
               procssed_data->data_amount, procssed_data->avg_temperature_value,
               procssed_data->max_temperature_value);
  return a;
}

const char *
log_sensor_package_sent(enum MOTE_TYPE mote_type,
                        const struct packet_sensor_data *sensor_data) {

  write_sensor_package(mote_type, LOG_MSG_TYPE_SENSOR_PACKAGE_SENT,
                       sensor_data);

  return log_data;
}

const char *log_base_package_sent(enum MOTE_TYPE mote_type,
                                  const struct packet_processed_data *base_data,
                                  const route_t *route) {
  int a = write_procssed_package(mote_type, LOG_MSG_TYPE_BASE_PACKAGE_SENT,
                                 base_data) -
          1;

  a += snprintf(log_data + a, MAX_LOG_SIZE - a - 1, ",route=[");
  for (int i = 0; i < route->len; i++) {
    if (i == route->len - 1) {
      a += snprintf(log_data + a, MAX_LOG_SIZE - a - 1, "%i", route->ids[i]);
    } else {
      a += snprintf(log_data + a, MAX_LOG_SIZE - a - 1, "%i,", route->ids[i]);
    }
  }
  a += snprintf(log_data + a, MAX_LOG_SIZE - a - 1, "]\n");
  return log_data;
}

const char *
log_sensor_package_received(enum MOTE_TYPE mote_type,
                            const struct packet_sensor_data *sensor_data) {
  write_sensor_package(mote_type, LOG_MSG_TYPE_SENSOR_PACKAGE_RECEIVED,
                       sensor_data);
  return log_data;
}

const char *
log_base_package_received(enum MOTE_TYPE mote_type,
                          const struct packet_processed_data *base_data) {

  write_procssed_package(mote_type, LOG_MSG_TYPE_BASE_PACKAGE_RECEIVED,
                         base_data);
  return log_data;
}

const char *
log_sensor_package_forwarded(enum MOTE_TYPE mote_type,
                             const struct packet_sensor_data *sensor_data) {

  write_sensor_package(mote_type, LOG_MSG_TYPE_SENSOR_PACKAGE_FORWARDED,
                       sensor_data);
  return log_data;
}

const char *
log_base_package_forward(enum MOTE_TYPE mote_type,
                         const struct packet_processed_data *base_data) {

  write_procssed_package(mote_type, LOG_MSG_TYPE_BASE_PACKAGE_FORWARDED,
                         base_data);
  return log_data;
}

const char *
log_blackhole_sensor_dropped(enum MOTE_TYPE mote_type,
                             const struct packet_sensor_data *sensor_data) {
  write_sensor_package(mote_type, LOG_MSG_TYPE_BLACKHOLE_SENSOR_DROPPED,
                       sensor_data);
  return log_data;
}

const char *
log_selective_sensor_dropped(enum MOTE_TYPE mote_type,
                             const struct packet_sensor_data *sensor_data) {

  write_sensor_package(mote_type, LOG_MSG_TYPE_SELECTIVE_FORWARD_SENSOR_DROPPED,
                       sensor_data);
  return log_data;
}

const char *
log_blackhole_procseed_dropped(enum MOTE_TYPE mote_type,
                               const struct packet_processed_data *base_data) {

  write_procssed_package(mote_type, LOG_MSG_TYPE_BLACKHOLE_BASE_DROPPED,
                         base_data);
  return log_data;
}

const char *
log_selective_processed_dropped(enum MOTE_TYPE mote_type,
                                const struct packet_processed_data *base_data) {
  write_procssed_package(mote_type, LOG_MSG_TYPE_SELECTIVE_FORWARD_BASE_DROPPED,
                         base_data);
  return log_data;
}

const char *log_joined_dag(enum MOTE_TYPE mote_type) {
  int a = write_pre(mote_type, LOG_MSG_TYPE_JOINED_DAG);
  log_data[a] = '\n';
  return log_data;
}

const char *log_left_dag(enum MOTE_TYPE mote_type) {

  int a = write_pre(mote_type, LOG_MSG_TYPE_LEFT_DAG);
  log_data[a] = '\n';
  return log_data;
}

const char *log_updated_modes(enum MOTE_TYPE mote_type, bool attack_modes[]) {

  int a = write_pre(mote_type, LOG_MSG_TYPE_UPDATED_MODES);
  snprintf(log_data + a, MAX_LOG_SIZE - a - 1,
           "sinkhole=%d,selective=%d,blackhole=%d\n",
           attack_modes[AttackModeSinkhole],
           attack_modes[AttackModeSelectiveForwarding],
           attack_modes[AttackModeBlackhole]);
  return log_data;
}
const char *log_sensor_threshold(enum MOTE_TYPE mote_type,
                                 uint8_t recorded_temp) {

  int a = write_pre(mote_type, LOG_MSG_TYPE_SENSOR_THRESHOLD);
  snprintf(log_data + a, MAX_LOG_SIZE - a - 1, "temp=%u\n", recorded_temp);
  return log_data;
}

const char *log_parent_switch(enum MOTE_TYPE mote_type, rpl_nbr_t *old,
                              rpl_nbr_t *new) {
  int a = write_pre(mote_type, LOG_MSG_TYPE_PARENT_SWAPPED);
  snprintf(log_data + a, MAX_LOG_SIZE - a - 1, "old=%u,new=%u\n",
           get_neighbor_id(old), get_neighbor_id(new));
  return log_data;
}
const char *log_parent_aquired(enum MOTE_TYPE mote_type, rpl_nbr_t *parent) {
  int a = write_pre(mote_type, LOG_MSG_TYPE_PARENT_AQUIRED);
  snprintf(log_data + a, MAX_LOG_SIZE - a - 1, "new=%u\n",
           get_neighbor_id(parent));
  return log_data;
}

const char *log_dio_sent(enum MOTE_TYPE mote_type, uint16_t rank,
                         uip_ipaddr_t *to, const route_t *route,
                         const route_t *backup) {
  int to_id = 0;
  if (to) {
    to_id = to->u8[15];
  }

  int a = write_pre(mote_type, LOG_MSG_TYPE_DIO_SENT);
  a += snprintf(log_data + a, MAX_LOG_SIZE - a - 1, "rank=%u,sinkhole=%u,to=%u",
                rank, attack_modes[AttackModeSinkhole], to_id);
  if (!route) {
    a += snprintf(log_data + a, MAX_LOG_SIZE - a - 1, "\n");
    return log_data;
  }
  a += snprintf(log_data + a, MAX_LOG_SIZE - a - 1, ",route=[");
  for (int i = 0; i < route->len; i++) {
    if (i == route->len - 1) {
      a += snprintf(log_data + a, MAX_LOG_SIZE - a - 1, "%i", route->ids[i]);
    } else {
      a += snprintf(log_data + a, MAX_LOG_SIZE - a - 1, "%i,", route->ids[i]);
    }
  }
  a += snprintf(log_data + a, MAX_LOG_SIZE - a - 1, "]");

  if (!backup) {
    a += snprintf(log_data + a, MAX_LOG_SIZE - a - 1, "\n");
    return log_data;
  }

  a += snprintf(log_data + a, MAX_LOG_SIZE - a - 1, ",backup=[");
  for (int i = 0; i < backup->len; i++) {
    if (i == backup->len - 1) {
      a += snprintf(log_data + a, MAX_LOG_SIZE - a - 1, "%i", backup->ids[i]);
    } else {
      a += snprintf(log_data + a, MAX_LOG_SIZE - a - 1, "%i,", backup->ids[i]);
    }
  }
  a += snprintf(log_data + a, MAX_LOG_SIZE - a - 1, "]\n");

  return log_data;
}

const char *log_dao_sent(enum MOTE_TYPE mote_type, uip_ipaddr_t *to) {
  int to_id = 0;
  if (to) {
    to_id = to->u8[15];
  }

  int a = write_pre(mote_type, LOG_MSG_TYPE_DAO_SENT);
  snprintf(log_data + a, MAX_LOG_SIZE - a - 1, "to=%u\n", to_id);
  return log_data;
}
const char *log_dis_sent(enum MOTE_TYPE mote_type, uip_ipaddr_t *to) {
  int to_id = 0;
  if (to) {
    to_id = to->u8[15];
  }
  int a = write_pre(mote_type, LOG_MSG_TYPE_DIS_SENT);
  snprintf(log_data + a, MAX_LOG_SIZE - a - 1, "to=%u\n", to_id);
  return log_data;
}

const char *log_dio_received(enum MOTE_TYPE mote_type, uint16_t rank,
                             uip_ipaddr_t *from, const route_t *route,
                             const route_t *backup) {
  int to_id = 0;
  if (from) {
    to_id = from->u8[15];
  }
  int a = write_pre(mote_type, LOG_MSG_TYPE_DIO_RECEIVED);
  a += snprintf(log_data + a, MAX_LOG_SIZE - a - 1, "rank=%u,from=%u", rank,
                to_id);

  if (!route) {
    a += snprintf(log_data + a, MAX_LOG_SIZE - a - 1, "\n");
    return log_data;
  }
  a += snprintf(log_data + a, MAX_LOG_SIZE - a - 1, ",route=[");
  for (int i = 0; i < route->len; i++) {
    if (i == route->len - 1) {
      a += snprintf(log_data + a, MAX_LOG_SIZE - a - 1, "%i", route->ids[i]);
    } else {
      a += snprintf(log_data + a, MAX_LOG_SIZE - a - 1, "%i,", route->ids[i]);
    }
  }
  a += snprintf(log_data + a, MAX_LOG_SIZE - a - 1, "]");

  if (!backup) {
    a += snprintf(log_data + a, MAX_LOG_SIZE - a - 1, "\n");
    return log_data;
  }

  a += snprintf(log_data + a, MAX_LOG_SIZE - a - 1, ",backup=[");
  for (int i = 0; i < backup->len; i++) {
    if (i == backup->len - 1) {
      a += snprintf(log_data + a, MAX_LOG_SIZE - a - 1, "%i", backup->ids[i]);
    } else {
      a += snprintf(log_data + a, MAX_LOG_SIZE - a - 1, "%i,", backup->ids[i]);
    }
  }
  a += snprintf(log_data + a, MAX_LOG_SIZE - a - 1, "]\n");
  return log_data;
}
const char *log_dao_received(enum MOTE_TYPE mote_type, uip_ipaddr_t *from) {
  int to_id = 0;

  if (from) {
    to_id = from->u8[15];
  }
  int a = write_pre(mote_type, LOG_MSG_TYPE_DAO_RECEIVED);
  snprintf(log_data + a, MAX_LOG_SIZE - a - 1, "to=%u\n", to_id);
  return log_data;
}
const char *log_dis_received(enum MOTE_TYPE mote_type, uip_ipaddr_t *from) {
  int to_id = 0;

  if (from) {
    to_id = from->u8[15];
  }
  int a = write_pre(mote_type, LOG_MSG_TYPE_DIS_RECEIVED);
  snprintf(log_data + a, MAX_LOG_SIZE - a - 1, "to=%u\n", to_id);
  return log_data;
}

const char *log_ids_report(enum MOTE_TYPE mote_type,
                           struct packet_ids_report *report) {

  int a = write_pre(mote_type, LOG_MSG_TYPE_IDS_REPORT);

  a += snprintf(log_data + a, MAX_LOG_SIZE - a - 1,
                "id=%u,rank=%u,parent=%u,nbr_count=%u,nbrs=[",
                report->header.node_id, report->own_rank, report->parent_id,
                report->nbr_count);
  for (uint8_t i = 0; i < report->nbr_count; i++) {
    a += snprintf(log_data + a, MAX_LOG_SIZE - a - 1, "%u,%u|",
                  report->nbrs[i].id, report->nbrs[i].rank);
  }
  snprintf(log_data + a - 1, MAX_LOG_SIZE - a - 1 + 1, "]\n");
  return log_data;
}
