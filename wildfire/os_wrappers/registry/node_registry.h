#ifndef NODE_REGISTRY_H
#define NODE_REGISTRY_H

#include "helpers/common.h"
#include <stdint.h>

typedef struct {
  uint32_t node_key;
  uint8_t node_type;
  uint8_t present;
} node_info_t;

void registry_init(void);
node_info_t registry_lookup(uint16_t node_id);
void registry_print(void);

#endif /* NODE_REGISTRY_H */
