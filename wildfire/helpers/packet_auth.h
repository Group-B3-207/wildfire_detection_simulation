/* packet_auth.h */
#ifndef PACKET_AUTH_H
#define PACKET_AUTH_H
#include "common.h"
#include "crypto.h"
#include <stdbool.h>
#include <stddef.h>

/* Encrypt the payload, then tag everything from byte 0 (route included). */
static inline void packet_auth_seal(uint32_t key,
                                    struct packet_processed_data *p) {

  if (!ENCRYPTION_ON) {
    return;
  }
  uint8_t *buf = (uint8_t *)p;
  uint16_t hoff = sizeof(struct packet_header);
  uint16_t aoff = offsetof(struct packet_processed_data, auth);

  crypto_xor(key, p->header.package_id, buf + hoff, aoff - hoff);
  p->auth = crypto_tag(key, buf, aoff);
}

/* Verify the tag first; decrypt in place only if it matches. */
static inline bool packet_auth_open(uint32_t key,
                                    struct packet_processed_data *p) {
  if (!ENCRYPTION_ON) {
    return true;
  }
  uint8_t *buf = (uint8_t *)p;
  uint16_t hoff = sizeof(struct packet_header);
  uint16_t aoff = offsetof(struct packet_processed_data, auth);

  if (crypto_tag(key, buf, aoff) != p->auth) {
    return false;
  }
  crypto_xor(key, p->header.package_id, buf + hoff, aoff - hoff);
  return true;
}
#endif
