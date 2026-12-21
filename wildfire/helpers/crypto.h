#ifndef WILDFIRE_CRYPTO_H
#define WILDFIRE_CRYPTO_H

#include <stddef.h>
#include <stdint.h>

// fnv-1a hash function
static inline uint32_t crypto_tag(uint32_t key, const uint8_t *data,
                                  uint16_t len) {

  uint32_t h = key ^ 0x9E3779B9u; //
  uint16_t i;
  for (i = 0; i < len; i++) {
    h ^= data[i];
    h *= 0x01000193u;
    h = (h << 13) | (h >> 19);
  }
  h ^= key * 2654435761u;
  h ^= h >> 16;
  return h;
}

static inline void crypto_xor(uint32_t key, uint32_t pack_id, uint8_t *data,
                              uint16_t len) {

  uint32_t s = (key ^ (pack_id * 0x9E3779B9u));
  uint16_t i;
  if (s == 0) {
    s = 0xA5A5A5A5u;
  }
  for (i = 0; i < len; i++) {
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    data[i] ^= (uint8_t)(s & 0xFFu);
  }
}

#endif /* WILDFIRE_CRYPTO_H */
