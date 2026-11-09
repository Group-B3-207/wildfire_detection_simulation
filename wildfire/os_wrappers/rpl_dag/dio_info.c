#include "dio_info.h"
#include "sys/ctimer.h"

void rpl_timers_dio_reset(const char *str);

#define SINKHOLE_INSIST_INTERVAL (5 * 60 * CLOCK_SECOND)   /* 5 min */

static struct ctimer insist_timer;

/* Definicion que faltaba: declarada extern en dio_info.h y usada aqui en
   set_version_attack, pero sin definir en ningun .c -> error de link en los
   tres motetypes. Debe vivir en este archivo (dio_info.o lo enlazan los tres).
   El ataque de version no esta cableado en rpl-icmp6.c, es solo un stub. */
bool version_attack_active = false;

void set_dag_rank(uint16_t _dag_rank) {
    node_rank = _dag_rank;
}

static void insist_cb(void *ptr) {
    if (sinkhole_active) {
        rpl_timers_dio_reset("Sinkhole insist");
        ctimer_reset(&insist_timer);   /* reprograma, sin drift */
    }
}

void set_sinkhole(bool _sinkhole_active) {
    sinkhole_active = _sinkhole_active;

    if (_sinkhole_active) {
        set_dag_rank(128);
        rpl_timers_dio_reset("Sinkhole activated");
        ctimer_set(&insist_timer, SINKHOLE_INSIST_INTERVAL, insist_cb, NULL);
    } else {
        ctimer_stop(&insist_timer);
        rpl_timers_dio_reset("Sinkhole deactivated");
    }
}

void set_version_attack(bool _active) {
    version_attack_active = _active;
    rpl_timers_dio_reset("Version attack");
}