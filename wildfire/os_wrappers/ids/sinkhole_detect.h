#ifndef SINKHOLE_DETECT_H
#define SINKHOLE_DETECT_H

#include <stdbool.h>
#include <stdint.h>

#define SINKHOLE_MARGIN 256
#define SINKHOLE_WEIGHT_SIGNAL1 2
#define SINKHOLE_WEIGHT_SIGNAL2 1
#define SINKHOLE_WEIGHT_SIGNAL3 2
#define SINKHOLE_SUSPICION_THRESHOLD 2

#define SINKHOLE_MAX_SUSPECTS 16

void sinkhole_detect_run(void);

uint8_t sinkhole_get_suspects(const uint16_t **ids_out);

#endif
