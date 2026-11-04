#include "dio_info.h"

void set_dag_rank(uint16_t _dag_rank) {
    node_rank = _dag_rank;
}

void rpl_timers_dio_reset(const char *str);

void set_sinkhole(bool _sinkhole_active) {
    sinkhole_active = _sinkhole_active;
    set_dag_rank(128);

    if (_sinkhole_active) {
        rpl_timers_dio_reset("Sinkhole activated");
    } else {
        rpl_timers_dio_reset("Sinkhole deactivated");
    }
}

void set_version_attack(bool _active) {
    version_attack_active = _active;
    rpl_timers_dio_reset("Version attack");
}