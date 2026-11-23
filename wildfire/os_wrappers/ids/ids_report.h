#ifndef IDS_REPORT_H
#define IDS_REPORT_H

#include "helpers/common.h"
#include "net/ipv6/simple-udp.h"
#include <stdbool.h>

#define IDS_REPORT_INTERVAL_S 60

void ids_build_report(struct packet_ids_report *out);

bool ids_send_report(struct simple_udp_connection *conn);

#endif /* IDS_REPORT_H */
