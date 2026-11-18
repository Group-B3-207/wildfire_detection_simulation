#include "../helpers/common.h"
#include "../helpers/logger.h"
#include <stdio.h>
#include <string.h>
char log_data[MAX_LOG_SIZE];

int main() {
  struct packet_processed_data pck = {0};
  pck.data_amount = 20;
  pck.header.packet_type = PACKET_TYPE_PROCESSED;
  pck.header.package_id = 3;
  pck.header.node_id = 32;
  pck.avg_temperature_value = 72;
  pck.max_temperature_value = 82;
  pck.emergency_code = SENSOR_EMRGENCY_CODE_THRESHOLD_TEMPERATURE;
  pck.data_amount = 102;
  LOG_INFO(log_base_package_forward(MOTE_TYPE_BASE_STATION, &pck));

  LOG_INFO(log_selective_processed_dropped(MOTE_TYPE_BASE_STATION, &pck));
}
