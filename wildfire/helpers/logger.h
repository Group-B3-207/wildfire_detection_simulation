#ifndef LOGGER_H
#define LOGGER_H

#include "../os_wrappers/rpl_dag/dio_info.h"
#include "common.h"
#include "custom_standard_net/routing/rpl-lite/rpl.h"
//
#include "custom_standard_net/routing/rpl-lite/rpl-types.h"
#include <stdint.h>
#include <stdio.h>
#define LOG_DEBUG_ENABLED 1

#define MAX_LOG_SIZE 256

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

int get_neighbor_id(rpl_nbr_t *parent);

#define LOG_MSG_PREFIX_SENSOR_PACKAGE_SENT "SENSOR_PACKAGE_SENT"
#define LOG_MSG_PREFIX_SENSOR_PACKAGE_RECEIVED "SENSOR_PACKAGE_RECEIVED"
#define LOG_MSG_PREFIX_SENSOR_PACKAGE_FORWARDED "SENSOR_PACKAGE_FORWARDED"
#define LOG_MSG_PREFIX_BLACKHOLE_SENSOR_DROPPED "BLACKHOLE_SENSOR_DROPPED"
#define LOG_MSG_PREFIX_SELECTIVE_FORWARD_SENSOR_DROPPED                        \
  "SELECTIVE_FORWARD_SENSOR_DROPPED"

#define LOG_MSG_PREFIX_BASE_PACKAGE_SENT "SENSOR_PACKAGE_SENT"
#define LOG_MSG_PREFIX_BASE_PACKAGE_RECEIVED "SENSOR_PACKAGE_RECEIVED"
#define LOG_MSG_PREFIX_BASE_PACKAGE_FORWARDED "SENSOR_PACKAGE_FORWARDED"
#define LOG_MSG_PREFIX_BLACKHOLE_BASE_DROPPED "BLACKHOLE_BASE_DROPPED"
#define LOG_MSG_PREFIX_SELECTIVE_FORWARD_BASE_DROPPED                          \
  "SELECTIVE_FORWARD_BASE_DROPPED"

#define LOG_MSG_PREFIX_JOINED_DAG "JOINED_DAG"
#define LOG_MSG_PREFIX_LEFT_DAG "LEFT_DAG"
#define LOG_MSG_PREFIX_UPDATED_MODES "UPDATED_MODES"
#define LOG_MSG_PREFIX_SENSOR_THRESHOLD "SENSOR_THRESHOLD"

#define LOG_MSG_PREFIX_PARENT_SWAPPED "PARENT_SWITCHED"
#define LOG_MSG_PREFIX_PARENT_AQUIRED "PARENT_AQUIRED"

#define LOG_MSG_PREFIX_DIO_SENT "DIO_SENT"
#define LOG_MSG_PREFIX_DAO_SENT "DAO_SENT"
#define LOG_MSG_PREFIX_DIS_SENT "DIS_SENT"

#define LOG_MSG_PREFIX_DIO_RECEIVED "DIO_RECEIVED"
#define LOG_MSG_PREFIX_DAO_RECEIVED "DAO_RECEIVED"
#define LOG_MSG_PREFIX_DIS_RECEIVED "DIS_RECEIVED"

#define LOG_MSG_PREFIX_IDS_REPORT "IDS_REPORT"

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

  LOG_MSG_TYPE_PARENT_SWAPPED,
  LOG_MSG_TYPE_PARENT_AQUIRED,

  LOG_MSG_TYPE_DIO_SENT,
  LOG_MSG_TYPE_DAO_SENT,
  LOG_MSG_TYPE_DIS_SENT,

  LOG_MSG_TYPE_DIO_RECEIVED,
  LOG_MSG_TYPE_DAO_RECEIVED,
  LOG_MSG_TYPE_DIS_RECEIVED,

  LOG_MSG_TYPE_IDS_REPORT,

};
enum LOGType infer_log_type(enum LOGMsgType msg_type);

const char *
log_sensor_package_sent(enum MOTE_TYPE mote_type,
                        const struct packet_sensor_data *sensor_data);

const char *log_base_package_sent(enum MOTE_TYPE mote_type,
                                  const struct packet_processed_data *base_data,
                                  const route_t *route);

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

const char *log_parent_switch(enum MOTE_TYPE mote_type, rpl_nbr_t *old,
                              rpl_nbr_t *new);
const char *log_parent_aquired(enum MOTE_TYPE mote_type, rpl_nbr_t *parent);

const char *log_dio_sent(enum MOTE_TYPE mote_type, uint16_t rank,
                         uip_ipaddr_t *to, const route_t *route,
                         const route_t *backup_route);
const char *log_dao_sent(enum MOTE_TYPE mote_type, uip_ipaddr_t *to);
const char *log_dis_sent(enum MOTE_TYPE mote_type, uip_ipaddr_t *to);

const char *log_dio_received(enum MOTE_TYPE mote_type, uint16_t rank,
                             uip_ipaddr_t *from, const route_t *route,
                             const route_t *backup);
const char *log_dao_received(enum MOTE_TYPE mote_type, uip_ipaddr_t *from);
const char *log_dis_received(enum MOTE_TYPE mote_type, uip_ipaddr_t *from);

const char *log_ids_report(enum MOTE_TYPE mote_type,
                           struct packet_ids_report *report);

#define APP_LOG_INFO(out)                                                      \
  do {                                                                         \
    memset(log_data, 0, MAX_LOG_SIZE);                                         \
    printf("%s", out);                                                         \
  } while (0);

#define APP_LOG_DEBUG(out)                                                     \
  do {                                                                         \
    if (LOG_DEBUG_ENABLED) {                                                   \
      memset(log_data, 0, MAX_LOG_SIZE);                                       \
      printf("%s", out);                                                       \
    }                                                                          \
  } while (0);
#define APP_LOG_ERROR(out)                                                     \
  do {                                                                         \
    memset(log_data, 0, MAX_LOG_SIZE);                                         \
    printf("%s", out);                                                         \
  } while (0);

#define APP_LOG_WARNING(out)                                                   \
  do {                                                                         \
    memset(log_data, 0, MAX_LOG_SIZE);                                         \
    printf("%s", out);                                                         \
  } while (0);

#endif
