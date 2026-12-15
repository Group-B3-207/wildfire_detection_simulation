#ifndef ACK_ROUTE_H
#define ACK_ROUTE_H
#include "common.h"
#include "crypto.h"
#include "net/ipv6/simple-udp.h"
#include "net/ipv6/uip-ds6-route.h"
#include <stdbool.h>
#include <stdint.h>
#include "helpers/ack_logger.h"

#define ACK_DROP    0
#define ACK_FINAL   1
#define ACK_RELAYED 2

static inline uint32_t ack_hop_tag(uint32_t key, uint16_t next_enc, uint16_t pid, uint8_t idx) {
  uint8_t b[5] = { next_enc & 0xff, next_enc >> 8, pid & 0xff, pid >> 8, idx };
  return crypto_tag(key, b, sizeof(b));
}

/* Server side: build the layer for path position idx. */
static inline void ack_hop_build(struct ack_hop *h, uint32_t key, uint16_t pid, uint8_t idx, uint16_t next_id) {
  h->next_id = next_id;
  crypto_xor(key, (uint16_t)(pid + idx), (uint8_t *)&h->next_id, 2);
  h->tag = ack_hop_tag(key, h->next_id, pid, idx);
}

/* Node side: unwrap my layer. Returns false if forged or out of range. */
static inline bool ack_hop_unwrap(const struct packet_acknowledgement *ack, uint32_t my_key, uint16_t *next_id) {
  struct ack_hop h;
  if (ack->hop > ROUTE_MAX_LEN) 
    return false;
  h = ack->hops[ack->hop];
  if (ack_hop_tag(my_key, h.next_id, ack->header.package_id, ack->hop) != h.tag)
    return false;
  crypto_xor(my_key, (uint16_t)(ack->header.package_id + ack->hop), (uint8_t *)&h.next_id, 2);
  *next_id = h.next_id;
  return true;
}

static inline bool addr_of_id(uint8_t id, uip_ipaddr_t *out) {
  uip_ds6_route_t *r;
  for (r = uip_ds6_route_head(); r != NULL; r = uip_ds6_route_next(r)) {
    if (r->ipaddr.u8[15] == id) {
      uip_ipaddr_copy(out, &r->ipaddr);
      return true;
    }
  }
  return false;
}

static inline int ack_process_hop(struct simple_udp_connection *conn, struct packet_acknowledgement *ack, uint32_t my_key) {
  uint16_t next;
  uip_ipaddr_t nip;
  uint16_t pid = ack->header.package_id;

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
}

#endif