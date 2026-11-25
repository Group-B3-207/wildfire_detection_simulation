#ifndef SINKHOLE_DETECT_H
#define SINKHOLE_DETECT_H

#include <stdbool.h>
#include <stdint.h>

#define SINKHOLE_MARGIN 256
#define SINKHOLE_WEIGHT_SIGNAL1 1
#define SINKHOLE_WEIGHT_SIGNAL2 2
#define SINKHOLE_SUSPICION_THRESHOLD 2

void sinkhole_detect_run(void);

#endif /* SINKHOLE_DETECT_H */
