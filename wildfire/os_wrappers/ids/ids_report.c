#include "ids_report.h"

#include "net/linkaddr.h"
#include "net/routing/routing.h"
#include "rpl.h"
#include "rpl-neighbor.h"
#include <string.h>

int rpl_neighbor_snapshot(uint16_t *ids, uint16_t *ranks, int max); 

 
static uint16_t ip_to_id(const uip_ipaddr_t *ipaddr) {
  if(ipaddr == NULL) {
    return 0;
  }
  return ((uint16_t)ipaddr->u8[14] << 8) | ipaddr->u8[15]; // last two bytes of IP address
}

// Get ID of current node based on its link address
static uint16_t own_id(void) {
  return ((uint16_t)linkaddr_node_addr.u8[LINKADDR_SIZE - 2] << 8) |
         linkaddr_node_addr.u8[LINKADDR_SIZE - 1]; 
}

void ids_build_report(struct packet_ids_report *out){
  uint16_t ids[IDS_MAX_NBRS]; // Array of neighbor IDs
  uint16_t ranks[IDS_MAX_NBRS]; //  array of neighbor ranks
  rpl_nbr_t *parent; // Pointer to my parent

  int n;
  int i;

  memset(out, 0, sizeof(*out)); // Clear the report structure

  out->header.packet_type = PACKET_TYPE_IDS_REPORT; // Set the packet type to IDS report
  out->header.node_id = own_id();
  out->header.package_id = 0; 

  out->own_rank = curr_instance.dag.rank;

  // Get ID of the preferred parent
  parent = curr_instance.dag.preferred_parent; 
  out->parent_id =
      (parent != NULL) ? ip_to_id(rpl_neighbor_get_ipaddr(parent)) : 0;

  // Get the list of neighbors and their ranks
  n = rpl_neighbor_snapshot(ids, ranks, IDS_MAX_NBRS);
  out->nbr_count = (uint8_t)n;
  for(i = 0; i < n; i++) {
    out->nbrs[i].id = ids[i];
    out->nbrs[i].rank = ranks[i];
  }
}

bool ids_send_report(struct simple_udp_connection *conn){
  uip_ipaddr_t root_addr;
  struct packet_ids_report report;
  if(!(NETSTACK_ROUTING.node_is_reachable() &&
       NETSTACK_ROUTING.get_root_ipaddr(&root_addr))) {
    return false;
  }
  if(curr_instance.dag.preferred_parent == NULL) {
    return false;
  }

  ids_build_report(&report);
  simple_udp_sendto(conn, &report, sizeof(report), &root_addr);
  return true;
}
