#ifndef SERIAL_PARSER_H
#define SERIAL_PARSER_H
enum MSGType {
  MSGTypeBlackhole,
  MSGTypeSelectiveForwarding,
  MSGTypeSinkhole,
  MSGTypeVersion,
  MSGTypeNormal,
  MSGTypeUndefined,
};

enum MSGType parse_serial_msg(char const *msg);

#endif
