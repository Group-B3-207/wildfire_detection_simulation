#include "logger.h"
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

  default:
    return "UNKNOWN";
  }
}

static int write_pre(enum MOTE_TYPE mote_type, enum LOGMsgType msg_type) {

  return snprintf(log_data, MAX_LOG_SIZE, "[%s]:[%s]",
                  parse_mote_type(mote_type), parse_log_msg_type(msg_type));
}

static int write_sensor_package(enum MOTE_TYPE mote_type,
                                enum LOGMsgType msg_type,
                                const struct packet_sensor_data *sensor_data) {
  int a = write_pre(mote_type, msg_type);
  return snprintf(log_data + a, MAX_LOG_SIZE - a - 1,
                  ": packet_type=%u,packet_id=%u,code=%u,temp=%u,max=%u\n",
                  sensor_data->header.packet_type,
                  sensor_data->header.package_id, sensor_data->emergency_code,
                  sensor_data->temperature_value,
                  sensor_data->max_temperature_value);
}

static int
write_procssed_package(enum MOTE_TYPE mote_type, enum LOGMsgType msg_type,
                       const struct packet_processed_data *procssed_data) {

  int a = write_pre(mote_type, msg_type);
  return snprintf(
      log_data + a, MAX_LOG_SIZE - a - 1,
      ": "
      "packet_type=%u,packet_id=%u,code=%u,amount=%lu,temp=%u,max=%u\n",
      procssed_data->header.packet_type, procssed_data->header.package_id,
      procssed_data->emergency_code, procssed_data->data_amount,
      procssed_data->avg_temperature_value,
      procssed_data->max_temperature_value);
}

const char *
log_sensor_package_sent(enum MOTE_TYPE mote_type,
                        const struct packet_sensor_data *sensor_data) {

  write_sensor_package(mote_type, LOG_MSG_TYPE_SENSOR_PACKAGE_SENT,
                       sensor_data);

  return log_data;
}

const char *
log_base_package_sent(enum MOTE_TYPE mote_type,
                      const struct packet_processed_data *base_data) {
  write_procssed_package(mote_type, LOG_MSG_TYPE_BASE_PACKAGE_SENT, base_data);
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
           ": sinkhole=%d,selective=%d,blackhole=%d\n",
           attack_modes[AttackModeSinkhole],
           attack_modes[AttackModeSelectiveForwarding],
           attack_modes[AttackModeBlackhole]);
  return log_data;
}
const char *log_sensor_threshold(enum MOTE_TYPE mote_type,
                                 uint8_t recorded_temp) {

  int a = write_pre(mote_type, LOG_MSG_TYPE_SENSOR_THRESHOLD);
  snprintf(log_data + a, MAX_LOG_SIZE - a - 1, ": temp=%u\n", recorded_temp);
  return log_data;
}
