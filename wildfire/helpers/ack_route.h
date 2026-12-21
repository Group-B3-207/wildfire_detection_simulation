#ifndef ACK_ROUTE_H
#define ACK_ROUTE_H
#include "common.h"
#include "crypto.h"
#include "helpers/ack_logger.h"
#include "net/ipv6/simple-udp.h"
#include "net/ipv6/uip-ds6.h"
#include "net/ipv6/uip-sr.h"
#include "net/nbr-table.h"
#include "net/routing/rpl-lite/rpl.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define ACK_DROP 0
#define ACK_FINAL 1
#define ACK_RELAYED 2
#include "net/ipv6/uip-ds6-nbr.h"
#include "net/packetbuf.h"

static inline uint32_t ack_hop_tag(uint32_t key, uint16_t next_enc,
                                   uint16_t pid, uint8_t idx) {
  uint8_t b[5] = {next_enc & 0xff, next_enc >> 8, pid & 0xff, pid >> 8, idx};
  return crypto_tag(key, b, sizeof(b));
}

/* Server side: build the layer for path position idx. */
static inline void ack_hop_build(struct ack_hop *h, uint32_t key, uint16_t pid,
                                 uint8_t idx, uint16_t next_id) {
  h->next_id = next_id;
  crypto_xor(key, (uint16_t)(pid + idx), (uint8_t *)&h->next_id, 2);
  h->tag = ack_hop_tag(key, h->next_id, pid, idx);
}

/* Node side: unwrap my layer. Returns false if forged or out of range. */
static inline bool ack_hop_unwrap(const struct packet_acknowledgement *ack,
                                  uint32_t my_key, uint16_t *next_id) {
  struct ack_hop h;
  if (ack->hop > ROUTE_MAX_LEN)
    return false;
  h = ack->hops[ack->hop];
  if (ack_hop_tag(my_key, h.next_id, ack->header.package_id, ack->hop) != h.tag)
    return false;
  crypto_xor(my_key, (uint16_t)(ack->header.package_id + ack->hop),
             (uint8_t *)&h.next_id, 2);
  *next_id = h.next_id;
  return true;
}

/* Address of node `id`.
 * Root: non-storing mode keeps downward routes in the uip_sr graph, which
 *       stores only the 8-byte interface identifier, so the address is the
 *       root's global prefix + that identifier.
 * Others: have no downward routes, so the next hop must be a direct
 *       neighbour (a child) found in rpl_neighbors. */
static inline bool addr_of_id(uint8_t id, uip_ipaddr_t *out) {
  if (node_type == MOTE_TYPE_CENTRAL_SERVER) {
    uip_ds6_addr_t *g = uip_ds6_get_global(ADDR_PREFERRED);
    uip_sr_node_t *n;
    if (g == NULL) {
      return false;
    }
    for (n = uip_sr_node_head(); n != NULL; n = uip_sr_node_next(n)) {
      if (n->link_identifier[7] == id) {
        uip_ipaddr_copy(out, &g->ipaddr);
        memcpy(&out->u8[8], n->link_identifier, 8);
        return true;
      }
    }
    return false;
  }

  {
    rpl_nbr_t *nbr;
    for (nbr = nbr_table_head(rpl_neighbors); nbr != NULL;
         nbr = nbr_table_next(rpl_neighbors, nbr)) {
      const linkaddr_t *ll = rpl_neighbor_get_lladdr(nbr);
      uint8_t possible_id = ll->u8[LINKADDR_SIZE - 1];
      printf("Neighbor: %u\n", possible_id);
      if (ll != NULL && possible_id == id) {
        const uip_ipaddr_t *ip = rpl_neighbor_get_ipaddr(nbr);
        if (ip != NULL) {
          uip_ipaddr_copy(out, ip);
          return true;
        }
      }
    }
  }
  return false;
}

static void lladdr_from_id(uint8_t id, linkaddr_t *out) {
  uint8_t hi =
      linkaddr_node_addr.u8[LINKADDR_SIZE - 2]; /* same high byte as us */
  uint8_t i;
  for (i = 0; i + 1 < LINKADDR_SIZE; i += 2) {
    out->u8[i] = hi;
    out->u8[i + 1] = id;
  }
}

static bool ack_unicast_to(struct simple_udp_connection *conn,
                           struct packet_acknowledgement *ack, uint8_t id) {
  linkaddr_t ll;
  uip_ipaddr_t dst;

  lladdr_from_id(id, &ll);
  uip_create_linklocal_prefix(&dst);
  uip_ds6_set_addr_iid(&dst, (uip_lladdr_t *)&ll);

  /* without a neighbour cache entry the stack starts neighbour discovery
   * instead of sending */
  if (uip_ds6_nbr_lookup(&dst) == NULL &&
      uip_ds6_nbr_add(&dst, (uip_lladdr_t *)&ll, 0, NBR_REACHABLE,
                      NBR_TABLE_REASON_IPV6_ND, NULL) == NULL) {
    printf("[ACK_DROP]: nbr cache full, cannot reach %u\n", id);
    return false;
  }
  simple_udp_sendto_port(conn, ack, sizeof(*ack), &dst, ACK_PORT);
  return true;
}

static inline int ack_process_hop(struct simple_udp_connection *conn,
                                  struct packet_acknowledgement *ack,
                                  uint32_t my_key) {
  uint16_t next;
  uint16_t pid = ack->header.package_id;

  if (ack->hop > ROUTE_MAX_LEN) {
    return ACK_DROP;
  }

  if (ENCRYPTION_ON) {
    if (!ack_hop_unwrap(ack, my_key, &next)) {
      APP_LOG_INFO(log_ack_dropped(node_type, pid, "bad_layer"));
      return ACK_DROP;
    }
  } else {
    next = ack->hops[ack->hop].next_id;
  }

  if (next == 0) {
    return ACK_FINAL;
  }
  ack->hop++;
  APP_LOG_INFO(log_ack_forwarded(node_type, pid, (uint8_t)next, ack->hop));
  ack_unicast_to(conn, ack, (uint8_t)next);
  return ACK_RELAYED;
}

/*
static inline int ack_process_hop(struct simple_udp_connection *conn,
                                  struct packet_acknowledgement *ack,
                                  uint32_t my_key) {
  uint16_t next;
  uip_ipaddr_t nip;
  uint16_t pid = ack->header.package_id;

  if (ENCRYPTION_ON) {
    if (!ack_hop_unwrap(ack, my_key, &next)) {
      APP_LOG_INFO(log_ack_dropped(node_type, pid, "bad_layer"));
      return ACK_DROP;
    }
    if (next == 0) {
      return ACK_FINAL;
    }
    if (!addr_of_id((uint8_t)next, &nip)) {
      APP_LOG_INFO(log_ack_dropped(node_type, pid, "no_route_to_next"));
      return ACK_DROP;
    }
    ack->hop++;
    APP_LOG_INFO(log_ack_forwarded(node_type, pid, (uint8_t)next, ack->hop));
    simple_udp_sendto_port(conn, ack, sizeof(*ack), &nip, ACK_PORT);
    return ACK_RELAYED;
  } else {
    next = ack->hops[ack->hop].next_id;
    printf("Next ack route: %u\n", next);
    if (next == 0) {
      return ACK_FINAL;
    }
    if (!addr_of_id((uint8_t)next, &nip)) {
      APP_LOG_INFO(log_ack_dropped(node_type, pid, "no_route_to_next"));
      return ACK_DROP;
    }
    ack->hop++;
    APP_LOG_INFO(log_ack_forwarded(node_type, pid, (uint8_t)next, ack->hop));
    simple_udp_sendto_port(conn, ack, sizeof(*ack), &nip, ACK_PORT);
    return ACK_RELAYED;
  }
}
*/

#endif
