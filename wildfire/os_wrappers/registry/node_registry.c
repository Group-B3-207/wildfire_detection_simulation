#include "node_registry.h"
#include <stddef.h>
#include <stdio.h>

#define STB_DS_IMPLEMENTATION
#include "helpers/stb_ds.h"

typedef struct {
  uint16_t key;
  node_info_t value;
} node_entry_t;

static node_entry_t *table = NULL;

void registry_init(void) {
  uint16_t i;
  for (i = 0; i < reg_count && i < MAX_NODES; i++) {
    node_info_t info;
    info.node_key = reg_keys[i];
    info.node_type = reg_types[i];
    info.present = 1;
    hmput(table, reg_ids[i], info);
  }
}

node_info_t registry_lookup(uint16_t node_id) {
  node_info_t miss;
  ptrdiff_t idx;

  miss.node_key = 0;
  miss.node_type = 0;
  miss.present = 0;

  idx = hmgeti(table, node_id);
  if (idx < 0) {
    return miss;
  }
  return table[idx].value;
}

void registry_print(void) {
  static const char *type_name[] = { "central", "base", "sensor" };
  printf("REGISTRY: %u nodes\n", reg_count);
  for (uint16_t i = 0; i < reg_count && i < MAX_NODES; i++) {
    printf("REGISTRY: ip %u -> key %lu, %s\n",
           reg_ids[i], (unsigned long)reg_keys[i], type_name[reg_types[i]]);
  }
}

