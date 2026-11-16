#ifndef SERIAL_PARSER_H
#define SERIAL_PARSER_H
enum AttackMode {
  AttackModeBlackhole = 0,
  AttackModeSelectiveForwarding = 1,
  AttackModeSinkhole = 2,
  AttackModeVersion = 3,
  AttackModeNormal = 4,
  AttackModeAmount = 5,
};

#endif
