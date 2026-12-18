
#ifndef DIO_INFO_H
#define DIO_INFO_H
#include "common.h"
#include "net/ipv6/uip.h"
#include <stdbool.h>
#include <stdint.h>

#define NBR_ROUTE_TABLE_SIZE 16

typedef struct {
  route_t route;
  uint8_t score;
} route_score_wrapper;

extern uint16_t node_rank;
extern bool sinkhole_active;
extern bool version_attack_active;
extern uint16_t neighbor_route_amount;

void set_sinkhole(bool sinkhole_active);

void set_dag_rank(uint16_t dag_rank);

void set_version_attack(bool active);

void route_note_parent_dio(uint8_t sender_id, const uint8_t *ids, uint8_t len);

route_score_wrapper *route_get_own(void);

const route_t *route_of_neighbor(uint8_t id);

uint8_t neighbor_parent_count(uint8_t id);

uint8_t route_get_backup_id(void);

uip_ipaddr_t const *route_get_backup_ipaddr(void);

route_t const *route_get_backup_route(void);

void route_note_neighbor_backup(uint8_t sender_id, const uint8_t *ids,
                                uint8_t len);

typedef struct {
  uint8_t id;
  route_score_wrapper route;
  route_score_wrapper backup_route;
} nbr_route_entry_t;

nbr_route_entry_t nbr_route_table_index(uint8_t index);

uip_ipaddr_t const *ipaddr_from_id(uint8_t id);

nbr_route_entry_t *nbr_route_lookup(uint8_t id);

#endif
