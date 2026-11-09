#ifndef SNIFFER_CSV_H_
#define SNIFFER_CSV_H_

/* Hook defined in os/net/ipv6/uip6.c */
extern void (*uip_rx_sniffer_callback)(void);

/* Call once from the base station: prints the CSV header and
 * hooks every received IPv6 packet. */
void sniffer_csv_init(void);

#endif /* SNIFFER_CSV_H_ */
