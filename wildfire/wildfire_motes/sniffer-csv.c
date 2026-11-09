/*
 * Base-station sniffer: prints every IPv6 packet the node RECEIVES (RX)
 * and every IPv6 packet it SENDS (TX) as one CSV line on the serial output,
 * prefixed with "CSV,". The Cooja script keeps only those lines.
 *
 * RX: hook in uip6.c (uip_rx_sniffer_callback), after the IPv6 header is validated.
 * TX: Contiki-NG's official IP packet processor API (netstack.h). It is called
 *     from tcpip_output() just before the packet goes to 6LoWPAN, with the
 *     next-hop MAC address already chosen. No change to tcpip.c is needed.
 */
#include "contiki.h"
#include "net/ipv6/uip.h"
#include "net/ipv6/uiplib.h"
#include "net/ipv6/uipbuf.h"
#include "net/netstack.h"
#include "net/packetbuf.h"
#include "net/linkaddr.h"
#include "sniffer-csv.h"
#include "common.h" /* packet formats of the wildfire nodes */
#include <string.h>
#include <stdio.h>

#define CSV_HEADER \
  "dir,time_ms,ll_sender,ll_receiver,rssi,version,traffic_class,flow_label,payload_len," \
  "next_header,hop_limit,src_ip,dst_ip,ext_len,last_proto," \
  "src_port,dst_port,icmp_type,icmp_code,l4_len,data_len,payload,data_hex"

/*---------------------------------------------------------------------------*/
static void
print_hex(const uint8_t *p, uint16_t len)
{
  uint16_t i;
  for(i = 0; i < len; i++) {
    printf("%02x", p[i]);
  }
}
/*---------------------------------------------------------------------------*/
static void
print_lladdr(const linkaddr_t *a)
{
  int i;
  if(a == NULL) {
    a = &linkaddr_null; /* broadcast / unknown */
  }
  for(i = 0; i < LINKADDR_SIZE; i++) {
    printf("%02x", a->u8[i]);
  }
}
/*---------------------------------------------------------------------------*/
/* Payload as readable text. Uses spaces inside the field, never commas. */
static void
print_text(const uint8_t *p, uint16_t len)
{
  uint16_t i;
  for(i = 0; i < len; i++) {
    char c = (char)p[i];
    putchar((c == ',' || c == ';' || c == '"' || c < 32 || c > 126) ? ' ' : c);
  }
}
static int
is_printable(const uint8_t *p, uint16_t len)
{
  uint16_t i;
  if(len == 0) {
    return 0;
  }
  for(i = 0; i < len; i++) {
    if(p[i] < 32 || p[i] > 126) {
      return 0;
    }
  }
  return 1;
}
/*---------------------------------------------------------------------------*/
static void
print_decoded(uint8_t proto, int itype, int icode, const uint8_t *data, uint16_t len)
{
  if(proto == UIP_PROTO_UDP) {
    struct packet_header h;
    if(len >= sizeof(h)) {
      memcpy(&h, data, sizeof(h));
      if(h.packet_type == PACKET_TYPE_SENSOR && len == sizeof(struct packet_sensor_data)) {
        struct packet_sensor_data d;
        memcpy(&d, data, sizeof(d));
        printf("SENSOR node=%u emergency=%u temp=%u hum=%u max_temp=%u min_hum=%u jumps=%u",
               d.header.node_id, d.emergency_code, d.temperature_value, d.humidity_value,
               d.max_temperature_value, d.min_humidity_value, d.jump_counter);
        return;
      }
      if(h.packet_type == PACKET_TYPE_PROCESSED && len == sizeof(struct packet_processed_data)) {
        struct packet_processed_data d;
        memcpy(&d, data, sizeof(d));
        printf("PROCESSED node=%u emergency=%u samples=%llu lon=%.4f lat=%.4f avg_temp=%u avg_hum=%u max_temp=%u min_hum=%u jumps=%u",
               d.header.node_id, d.emergency_code, (unsigned long long)d.data_amount,
               (double)d.longitude_data, (double)d.lattitude_data,
               d.avg_temperature_value, d.avg_humidity_value,
               d.max_temperature_value, d.min_humidity_value, d.jump_counter);
        return;
      }
      if(h.packet_type == PACKET_TYPE_TIME_SYNC && len == sizeof(struct packet_time_sync)) {
        struct packet_time_sync d;
        memcpy(&d, data, sizeof(d));
        printf("TIME_SYNC node=%u master_time=%lu", d.header.node_id, (unsigned long)d.master_time);
        return;
      }
      if(h.packet_type == PACKET_TYPE_DATA_REQUEST && len == sizeof(struct data_request)) {
        printf("DATA_REQUEST node=%u", h.node_id);
        return;
      }
    }
    if(is_printable(data, len)) {
      printf("TEXT ");
      print_text(data, len);
      return;
    }
    printf("UDP_UNKNOWN");
    return;
  }
  if(proto == UIP_PROTO_ICMP6) {
    if(itype == 155) { /* RPL control message */
      if(icode == 0) {
        printf("RPL_DIS");
      } else if(icode == 1 && len >= 6) {
        printf("RPL_DIO instance=%u version=%u rank=%u dtsn=%u",
               data[0], data[1], (unsigned)((data[2] << 8) | data[3]), data[5]);
      } else if(icode == 2 && len >= 4) {
        printf("RPL_DAO instance=%u seq=%u", data[0], data[3]);
      } else if(icode == 3 && len >= 4) {
        printf("RPL_DAO_ACK instance=%u seq=%u status=%u", data[0], data[2], data[3]);
      } else {
        printf("RPL code=%d", icode);
      }
      return;
    }
    switch(itype) {
    case 1: printf("ICMP_DEST_UNREACHABLE code=%d", icode); return;
    case 3: printf("ICMP_TIME_EXCEEDED"); return;
    case 4: printf("ICMP_PARAM_PROBLEM"); return;
    case 128: printf("PING_REQUEST"); return;
    case 129: printf("PING_REPLY"); return;
    case 133: printf("ND_ROUTER_SOLICITATION"); return;
    case 134: printf("ND_ROUTER_ADVERTISEMENT"); return;
    case 135: printf("ND_NEIGHBOR_SOLICITATION"); return;
    case 136: printf("ND_NEIGHBOR_ADVERTISEMENT"); return;
    default: printf("ICMP type=%d code=%d", itype, icode); return;
    }
  }
}
/*---------------------------------------------------------------------------*/
/* Prints the packet that is in uip_buf right now.
 * dir: "RX" or "TX"; rssi_valid: 0 for TX (no RSSI when sending). */
static void
print_packet(const char *dir, const linkaddr_t *from, const linkaddr_t *to,
             int rssi_valid, int16_t rssi)
{
  char src[UIPLIB_IPV6_MAX_STR_LEN];
  char dst[UIPLIB_IPV6_MAX_STR_LEN];
  const struct uip_ip_hdr *ip = UIP_IP_BUF;
  uint8_t proto = 0;
  uint8_t *l4;
  uint16_t ext_len, l4_len, data_len;
  const uint8_t *data;
  int sport = -1, dport = -1, itype = -1, icode = -1;
  uint8_t version, tc;
  uint32_t flow;
  uint16_t plen;

  if(uip_len < UIP_IPH_LEN) {
    return;
  }
  /* Compute the extension headers ourselves: on TX the globals
   * uip_ext_len / uip_last_proto do not describe this packet. */
  l4 = uipbuf_get_last_header(uip_buf, uip_len, &proto);
  if(l4 == NULL) {
    return;
  }
  ext_len = l4 - UIP_IP_PAYLOAD(0);
  l4_len = uip_len - UIP_IPH_LEN - ext_len;
  data = l4;
  data_len = l4_len;

  version = ip->vtc >> 4;
  tc = ((ip->vtc & 0x0f) << 4) | (ip->tcflow >> 4);
  flow = ((uint32_t)(ip->tcflow & 0x0f) << 16) | uip_ntohs(ip->flow);
  plen = ((uint16_t)ip->len[0] << 8) | ip->len[1];

  uiplib_ipaddr_snprint(src, sizeof(src), &ip->srcipaddr);
  uiplib_ipaddr_snprint(dst, sizeof(dst), &ip->destipaddr);

  switch(proto) {
  case UIP_PROTO_UDP:
    if(l4_len >= UIP_UDPH_LEN) {
      const struct uip_udp_hdr *u = (const struct uip_udp_hdr *)l4;
      sport = uip_ntohs(u->srcport);
      dport = uip_ntohs(u->destport);
      data += UIP_UDPH_LEN;
      data_len -= UIP_UDPH_LEN;
    }
    break;
  case UIP_PROTO_ICMP6:
    /* RPL control messages are ICMPv6 type 155:
     * code 0 = DIS, 1 = DIO, 2 = DAO, 3 = DAO-ACK */
    if(l4_len >= UIP_ICMPH_LEN) {
      const struct uip_icmp_hdr *c = (const struct uip_icmp_hdr *)l4;
      itype = c->type;
      icode = c->icode;
      data += UIP_ICMPH_LEN;
      data_len -= UIP_ICMPH_LEN;
    }
    break;
  case UIP_PROTO_TCP:
    if(l4_len >= UIP_TCPH_LEN) {
      const struct uip_tcp_hdr *t = (const struct uip_tcp_hdr *)l4;
      sport = uip_ntohs(t->srcport);
      dport = uip_ntohs(t->destport);
    }
    break;
  default:
    break;
  }

  printf("CSV,%s,%lu,", dir,
         (unsigned long)((uint64_t)clock_time() * 1000 / CLOCK_SECOND));
  print_lladdr(from);
  printf(",");
  print_lladdr(to);
  printf(",");
  if(rssi_valid) {
    printf("%d", rssi);
  }
  printf(",%u,%u,%lu,%u,%u,%u,%s,%s,%u,%u,%d,%d,%d,%d,%u,%u,",
         version, tc, (unsigned long)flow, plen,
         ip->proto, ip->ttl, src, dst,
         ext_len, proto,
         sport, dport, itype, icode, l4_len, data_len);
  print_decoded(proto, itype, icode, data, data_len);
  printf(",");
  print_hex(data, data_len);
  printf("\n");
}
/*---------------------------------------------------------------------------*/
/* RX: called from uip6.c for every packet received */
static void
sniffer_rx(void)
{
  /* packetbuf still holds the received frame (sicslowpan -> tcpip_input ->
   * uip_input run synchronously), so the MAC addresses and RSSI are valid. */
  print_packet("RX",
               packetbuf_addr(PACKETBUF_ADDR_SENDER),
               packetbuf_addr(PACKETBUF_ADDR_RECEIVER),
               1, (int16_t)packetbuf_attr(PACKETBUF_ATTR_RSSI));
}
/*---------------------------------------------------------------------------*/
/* TX: called from tcpip_output() for every packet the node sends
 * (its own packets, forwarded packets, RPL / ND / ICMPv6 control).
 * localdest = next-hop MAC address, NULL for broadcast/multicast. */
static enum netstack_ip_action
sniffer_tx(const linkaddr_t *localdest)
{
  print_packet("TX", &linkaddr_node_addr, localdest, 0, 0);
  return NETSTACK_IP_PROCESS; /* only observe, never drop */
}
/*---------------------------------------------------------------------------*/
static enum netstack_ip_action
sniffer_in_noop(void)
{
  return NETSTACK_IP_PROCESS; /* RX is logged from the uip6.c hook instead */
}
/*---------------------------------------------------------------------------*/
static struct netstack_ip_packet_processor tx_processor = {
  .process_input = sniffer_in_noop,
  .process_output = sniffer_tx,
};
/*---------------------------------------------------------------------------*/
void
sniffer_csv_init(void)
{
  printf("CSVHDR," CSV_HEADER "\n");
  uip_rx_sniffer_callback = sniffer_rx;
  netstack_ip_packet_processor_add(&tx_processor);
}
/*---------------------------------------------------------------------------*/
