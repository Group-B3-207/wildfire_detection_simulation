#include "contiki.h"

#include "net/ipv6/simple-udp.h"
#include "net/netstack.h"
#include "net/routing/routing.h"
#include "random.h"
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>

#include "sys/log.h"
#define WITH_SERVER_REPLY 1
#define UDP_CLIENT_PORT 8765
#define UDP_SERVER_PORT 5678

/*---------------------------------------------------------------------------*/
PROCESS(my_process, "My process");
AUTOSTART_PROCESSES(&my_process);
/*---------------------------------------------------------------------------*/

PROCESS_THREAD(my_process, ev, data) {

  PROCESS_BEGIN();
  printf("Server started\n");

  NETSTACK_ROUTING.root_start();

  printf("Nestack started\n");

  PROCESS_END();
}
/*---------------------------------------------------------------------------*/
