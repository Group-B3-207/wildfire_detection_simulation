#include "serial_parser.h"
#include <string.h>

enum MSGType parse_serial_msg(char const *msg) {
  if (!strcmp(msg, "blackhole")) {
    return MSGTypeBlackhole;
  } else if (!strcmp(msg, "selective")) {
    return MSGTypeSelectiveForwarding;
  } else if (!strcmp(msg, "sinkhole")) {
    return MSGTypeSinkhole;
  } else if (!strcmp(msg, "version")) {
    return MSGTypeVersion;
  } else if (!strcmp(msg, "normal")) {
    return MSGTypeNormal;
  }
  return MSGTypeUndefined;
}
