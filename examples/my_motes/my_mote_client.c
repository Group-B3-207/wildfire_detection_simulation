#include "contiki.h"

#include "nbr-table.h"
#include "net/ipv6/simple-udp.h"
#include "net/ipv6/uip-icmp6.h"
#include "net/netstack.h"
#include "net/routing/routing.h"
#include "net/routing/rpl-lite/rpl.h"
#include "random.h"
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>

#include "rpl-lite/rpl-neighbor.h"
#include "rpl-types.h"
#include "sys/log.h"
#include "uip.h"
#define WITH_SERVER_REPLY 1
#define UDP_CLIENT_PORT 8765
#define UDP_SERVER_PORT 5678
#include "net/ipv6/uip-ds6-nbr.h"
#include "net/ipv6/uiplib.h"

#define MAX_KNOWN 16
static uip_ipaddr_t known[MAX_KNOWN];
static int num_known = 0;

static int is_known(const uip_ipaddr_t *a) {
  for (int i = 0; i < num_known; i++) {
    if (uip_ipaddr_cmp(&known[i], a))
      return 1;
  }
  return 0;
}

static void check_new_neighbors(void) {
  rpl_nbr_t *nbr = nbr_table_head(rpl_neighbors);
  while (nbr != NULL) {
    const uip_ipaddr_t *addr = rpl_neighbor_get_ipaddr(nbr);
    if (!is_known(addr) && num_known < MAX_KNOWN) {
      uip_ipaddr_copy(&known[num_known++], addr);
      printf("NEW NEIGHBOR: ");
      uiplib_ipaddr_print(addr);
      printf("\n");
    }
    nbr = nbr_table_next(rpl_neighbors, nbr);
  }
}

/*---------------------------------------------------------------------------*/
PROCESS(my_process, "My client process");
AUTOSTART_PROCESSES(&my_process);
/*---------------------------------------------------------------------------*/

PROCESS_THREAD(my_process, ev, data) {
  static bool joined_network = false;
  static struct etimer timer;

  PROCESS_BEGIN();
  printf("Child started\n");
  etimer_set(&timer, CLOCK_SECOND);
  while (1) {
    PROCESS_WAIT_EVENT_UNTIL(etimer_expired(&timer));
    check_new_neighbors();
    if (NETSTACK_ROUTING.node_has_joined() && !joined_network) {
      joined_network = true;
      printf("Node joined network\n");
      printf("Rank: %u\n", curr_instance.dag.rank);
    }
    if (!NETSTACK_ROUTING.node_has_joined() && joined_network) {
      joined_network = false;
      printf("Node left network\n");
    }
    etimer_reset(&timer);
  }

  PROCESS_END();
}
