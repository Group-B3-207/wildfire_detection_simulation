#ifndef ACK_ROUTE_H
#define ACK_ROUTE_H
#include "common.h"
#include "crypto.h"

static inline uint32_t ack_hop_tag(uint32_t key, uint16_t next_enc,
                                   uint16_t pid, uint8_t idx) {
  uint8_t b[5] = { next_enc & 0xff, next_enc >> 8, pid & 0xff, pid >> 8, idx };
  return crypto_tag(key, b, sizeof(b));
}

/* Server side: build the layer for path position idx. */
static inline void ack_hop_build(struct ack_hop *h, uint32_t key,
                                 uint16_t pid, uint8_t idx, uint16_t next_id) {
  h->next_id = next_id;
  crypto_xor(key, (uint16_t)(pid + idx), (uint8_t *)&h->next_id, 2);
  h->tag = ack_hop_tag(key, h->next_id, pid, idx);
}

/* Node side: unwrap my layer. Returns false if forged or out of range. */
static inline bool ack_hop_unwrap(const struct packet_acknowledgement *ack,
                                  uint32_t my_key, uint16_t *next_id) {
  struct ack_hop h;
  if (ack->hop > ROUTE_MAX_LEN) return false;
  h = ack->hops[ack->hop];
  if (ack_hop_tag(my_key, h.next_id, ack->header.package_id, ack->hop) != h.tag)
    return false;
  crypto_xor(my_key, (uint16_t)(ack->header.package_id + ack->hop),
             (uint8_t *)&h.next_id, 2);
  *next_id = h.next_id;
  return true;
}

#endif