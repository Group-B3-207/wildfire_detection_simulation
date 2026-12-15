#ifndef DIO_INFO_H
#define DIO_INFO_H
#include "common.h"
#include "net/ipv6/uip.h"
#include <stdbool.h>
#include <stdint.h>

extern uint16_t node_rank;
extern bool sinkhole_active;
extern bool version_attack_active;

void set_sinkhole(bool sinkhole_active);

void set_dag_rank(uint16_t dag_rank);

void set_version_attack(bool active);

void route_note_parent_dio(uint8_t sender_id, const uint8_t *ids, uint8_t len);

const route_t *route_get_own(void);

const route_t *route_of_neighbor(uint8_t id);

uint8_t neighbor_parent_count(uint8_t id);

uint8_t route_get_backup_id(void);

const uip_ipaddr_t *route_get_backup_ipaddr(void);

const route_t *route_get_backup_route(void);

void route_note_neighbor_backup(uint8_t sender_id, const uint8_t *ids,
                                uint8_t len);

#endif
