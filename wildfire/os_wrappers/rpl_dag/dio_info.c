#include "dio_info.h"

void set_dag_rank(uint16_t _dag_rank) { node_rank = _dag_rank; }

void set_sinkhole(bool _sinkhole_active) {
  sinkhole_active = _sinkhole_active;
  set_dag_rank(128);
}
