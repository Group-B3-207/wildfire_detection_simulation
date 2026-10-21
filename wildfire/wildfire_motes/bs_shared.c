#include "common.h"
#include "net/ipv6/uip.h"
#include <stdint.h>
#include <stdio.h>

uint8_t parse_headers(const uint8_t *buf, uint16_t len, uint16_t *off_out) {

  uint8_t proto = buf[6]; /* IPv6 next header */
  uint16_t off = 40;

  while (proto == 0 || proto == 43 || proto == 60 || proto == 44) {
    if (off + 8 > len)
      return 0xFF;
    uint8_t next = buf[off];
    off += (proto == 44) ? 8 : ((uint16_t)buf[off + 1] + 1) * 8;
    proto = next;
  }
  *off_out = off;
  return proto;
}

void (*forward_callback)(const struct packet_sensor_data *packet_data,
                         uint16_t len);

void base_station_snoop(const uint8_t *packet_data, uint16_t len) {
  uint16_t off;
  if (!(parse_headers(packet_data, len, &off) == 17 && off + 8 + 16 <= len)) {
    return;
  }

  const struct packet_sensor_data *payload =
      (struct packet_sensor_data *)(packet_data + off + 8); /* your out_data */

  forward_callback(payload, len);
}
