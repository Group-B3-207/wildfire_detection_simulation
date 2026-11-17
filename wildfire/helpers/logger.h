#ifndef LOGGER_H
#define LOGGER_H

#include "common.h"
#include <stdint.h>
#include <stdio.h>
#define LOG_DEBUG_ENABLED 1

#define MAX_LOG_SIZE 128

extern char log_data[MAX_LOG_SIZE];

#define MOTE_TYPE_BASE "BASE"
#define MOTE_TYPE_SENSOR "SENSOR"
#define MOTE_TYPE_CENTRAL "CENTRAL"

#define PACKET_TYPE_PROCESSED_TEXT "PROCESSED"
#define PACKET_TYPE_SENSOR_TEXT "SENSOR"

#define SENSOR_CODE_NONE "NONE"
#define SENSOR_CODE_THRESHOLD "THRESHOLD_EXCEEDED"

#define LOG_PREFIX_INFO "INFO"
#define LOG_PREFIX_DEBUG "DEBUG"
#define LOG_PREFIX_ERROR "ERROR"
#define LOG_PREFIX_WARNING "WARNING"

// LOG type is kept for the future, but is not used now.
// Right now it is probably fine to infer log type from msgtype, so maybe
// something like acknowledgemtn not received can be infered as LOG_TYPE_WARNING
enum LOGType {
  LOG_TYPE_INFO,
  LOG_TYPE_DEBUG,
  LOG_TYPE_ERROR,
  LOG_TYPE_WARNING,
};

#define LOG_MSG_PREFIX_SENSOR_PACKAGE_SENT "SENSOR_PACKAGE_SENT"
#define LOG_MSG_PREFIX_SENSOR_PACKAGE_RECEIVED "SENSOR_PACKAGE_RECEIVED"
#define LOG_MSG_PREFIX_SENSOR_PACKAGE_FORWARDED "SENSOR_PACKAGE_FORWARDED"
#define LOG_MSG_PREFIX_BLACKHOLE_SENSOR_DROPPED "BLACKHOLE_SENSOR_DROPPED"
#define LOG_MSG_PREFIX_SELECTIVE_FORWARD_SENSOR_DROPPED                        \
  "SELECTIVE_FORWARD_SENSOR_DROPPED"

#define LOG_MSG_PREFIX_BASE_PACKAGE_SENT "BASE_PACKAGE_SENT"
#define LOG_MSG_PREFIX_BASE_PACKAGE_RECEIVED "BASE_PACKAGE_RECEIVED"
#define LOG_MSG_PREFIX_BASE_PACKAGE_FORWARDED "BASE_PACKAGE_FORWARDED"
#define LOG_MSG_PREFIX_BLACKHOLE_BASE_DROPPED "BLACKHOLE_BASE_DROPPED"
#define LOG_MSG_PREFIX_SELECTIVE_FORWARD_BASE_DROPPED                          \
  "SELECTIVE_FORWARD_BASE_DROPPED"

#define LOG_MSG_PREFIX_JOINED_DAG "JOINED_DAG"
#define LOG_MSG_PREFIX_LEFT_DAG "LEFT_DAG"
#define LOG_MSG_PREFIX_UPDATED_MODES "UPDATED_MODES"
#define LOG_MSG_PREFIX_SENSOR_THRESHOLD "SENSOR_THRESHOLD"

enum LOGMsgType {
  LOG_MSG_TYPE_SENSOR_PACKAGE_SENT,
  LOG_MSG_TYPE_SENSOR_PACKAGE_RECEIVED,
  LOG_MSG_TYPE_SENSOR_PACKAGE_FORWARDED,
  LOG_MSG_TYPE_BLACKHOLE_SENSOR_DROPPED,
  LOG_MSG_TYPE_SELECTIVE_FORWARD_SENSOR_DROPPED,

  LOG_MSG_TYPE_BASE_PACKAGE_SENT,
  LOG_MSG_TYPE_BASE_PACKAGE_RECEIVED,
  LOG_MSG_TYPE_BASE_PACKAGE_FORWARDED,
  LOG_MSG_TYPE_BLACKHOLE_BASE_DROPPED,
  LOG_MSG_TYPE_SELECTIVE_FORWARD_BASE_DROPPED,

  LOG_MSG_TYPE_JOINED_DAG,
  LOG_MSG_TYPE_LEFT_DAG,
  LOG_MSG_TYPE_UPDATED_MODES,
  LOG_MSG_TYPE_SENSOR_THRESHOLD,
};
enum LOGType infer_log_type(enum LOGMsgType msg_type);

const char *
log_sensor_package_sent(enum MOTE_TYPE mote_type,
                        const struct packet_sensor_data *sensor_data);

const char *
log_base_package_sent(enum MOTE_TYPE mote_type,
                      const struct packet_processed_data *base_data);

const char *
log_sensor_package_received(enum MOTE_TYPE mote_type,
                            const struct packet_sensor_data *sensor_data);

const char *
log_base_package_received(enum MOTE_TYPE mote_type,
                          const struct packet_processed_data *base_data);

const char *
log_sensor_package_forwarded(enum MOTE_TYPE mote_type,
                             const struct packet_sensor_data *sensor_data);

const char *
log_base_package_forward(enum MOTE_TYPE mote_type,
                         const struct packet_processed_data *base_data);

const char *
log_blackhole_sensor_dropped(enum MOTE_TYPE mote_type,
                             const struct packet_sensor_data *sensor_data);

const char *
log_selective_sensor_dropped(enum MOTE_TYPE mote_type,
                             const struct packet_sensor_data *sensor_data);

const char *
log_blackhole_procseed_dropped(enum MOTE_TYPE mote_type,
                               const struct packet_processed_data *base_data);

const char *
log_selective_processed_dropped(enum MOTE_TYPE mote_type,
                                const struct packet_processed_data *base_data);

const char *log_joined_dag(enum MOTE_TYPE mote_type);

const char *log_left_dag(enum MOTE_TYPE mote_type);

const char *log_updated_modes(enum MOTE_TYPE mote_type, bool attack_modes[]);
const char *log_sensor_threshold(enum MOTE_TYPE mote_type,
                                 uint8_t recorded_temp);

#define LOG_INFO(out)                                                          \
  do {                                                                         \
    memset(log_data, 0, MAX_LOG_SIZE);                                         \
    printf("%s", out);                                                         \
  } while (0);

#define LOG_DEBUG(out)                                                         \
  do {                                                                         \
    if (LOG_DEBUG_ENABLED) {                                                   \
      memset(log_data, 0, MAX_LOG_SIZE);                                       \
      printf("%s", out);                                                       \
    }                                                                          \
  } while (0);
#define LOG_ERROR(out)                                                         \
  do {                                                                         \
    memset(log_data, 0, MAX_LOG_SIZE);                                         \
    printf("%s", out);                                                         \
  } while (0);

#define LOG_WARNING(out)                                                       \
  do {                                                                         \
    memset(log_data, 0, MAX_LOG_SIZE);                                         \
    printf("%s", out);                                                         \
  } while (0);

#endif
