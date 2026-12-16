#include "common.h"

enum MOTE_TYPE node_type = MOTE_TYPE_SENSOR_NODE;

uint32_t node_key = 0;

uint16_t reg_ids[MAX_NODES] = {0};
uint32_t reg_keys[MAX_NODES] = {0};
uint8_t reg_types[MAX_NODES] = {0};
uint16_t reg_count = 0;
bool attack_mode_updated = false;
bool attack_modes[AttackModeAmount] = {0};
int current_parent = 0;

uip_ipaddr_t const *backup_hop = NULL;
