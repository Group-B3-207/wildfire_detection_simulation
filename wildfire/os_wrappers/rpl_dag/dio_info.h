#ifndef DIO_INFO_H
#define DIO_INFO_H
#include <stdbool.h>
#include <stdint.h>

extern uint16_t node_rank;
extern bool sinkhole_active;
extern bool version_attack_active;

void set_sinkhole(bool sinkhole_active);

void set_dag_rank(uint16_t dag_rank);

void set_version_attack(bool active);

#endif
