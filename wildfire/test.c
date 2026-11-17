#include "contiki.h"
#include "helpers/common.h"
#include "net/ipv6/simple-udp.h"
#include "net/linkaddr.h"
#include "net/netstack.h"
#include "net/routing/routing.h"
#include "random.h"
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include <stdio.h>
PROCESS(test_node, "test node ");
AUTOSTART_PROCESSES(&test_node);
PROCESS_THREAD(test_node, ev, data) {

  PROCESS_BEGIN();

  PROCESS_END();
}
