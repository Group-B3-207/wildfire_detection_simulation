#include "contiki.h"
#include "net/routing/routing.h"
#include "random.h"
#include "net/netstack.h"
#include "net/ipv6/simple-udp.h"
#include <stdint.h>
#include <inttypes.h>
#include "net/routing/rpl-lite/rpl.h"

#include "net/ipv6/uip-ds6.h"
#include "net/ipv6/uiplib.h"

#include "sys/log.h"
#define LOG_MODULE "App"
#define LOG_LEVEL LOG_LEVEL_INFO

#define WITH_SERVER_REPLY  1
#define UDP_CLIENT_PORT	8765
#define UDP_SERVER_PORT	5678

#define SEND_INTERVAL		  (3600 * CLOCK_SECOND) //1 hour

static struct simple_udp_connection udp_conn;
static uint32_t rx_count = 0;

/*---------------------------------------------------------------------------*/
PROCESS(udp_client_process, "UDP client");
AUTOSTART_PROCESSES(&udp_client_process);
/*---------------------------------------------------------------------------*/
static void udp_rx_callback(struct simple_udp_connection *c,
         const uip_ipaddr_t *sender_addr,
         uint16_t sender_port,
         const uip_ipaddr_t *receiver_addr,
         uint16_t receiver_port,
         const uint8_t *data,
         uint16_t datalen)
{

  LOG_INFO("Received response '%.*s' from ", datalen, (char *) data);
  LOG_INFO_6ADDR(sender_addr);
#if LLSEC802154_CONF_ENABLED
  LOG_INFO_(" LLSEC LV:%d", uipbuf_get_attr(UIPBUF_ATTR_LLSEC_LEVEL));
#endif
  LOG_INFO_("\n");
  rx_count++;
}

static bool fire_detected(int8_t temperature){
    return temperature>17;
}
/*---------------------------------------------------------------------------*/
PROCESS_THREAD(udp_client_process, ev, data)
{
  static struct etimer periodic_timer, fire_timer;
  static char str[64];
  uip_ipaddr_t dest_ipaddr;
  static uint32_t tx_count;
  static uint32_t missed_tx_count;
  static int8_t temperature;
  temperature = random_rand() % 20; // temperature > 17 means there's fire
  static uip_ds6_addr_t *my_addr;
  static char ip_addr[40];
  curr_instance.is_corrupted = true;

  PROCESS_BEGIN();

  /* Initialize UDP connection */
  simple_udp_register(&udp_conn, UDP_CLIENT_PORT, NULL,
                      UDP_SERVER_PORT, udp_rx_callback);

  /* Set etimers */
  etimer_set(&periodic_timer, random_rand() % SEND_INTERVAL);
  etimer_set(&fire_timer, random_rand() % (SEND_INTERVAL/60)); //every minute at most
  
  while(1) {
    PROCESS_WAIT_EVENT_UNTIL(etimer_expired(&periodic_timer) || (fire_detected(temperature) && etimer_expired(&fire_timer)));

    if(NETSTACK_ROUTING.node_is_reachable() &&
        NETSTACK_ROUTING.get_root_ipaddr(&dest_ipaddr) &&
        !curr_instance.is_corrupted) {

      if (fire_detected(temperature)){
        snprintf(str, sizeof(str), "fire! temp: %d", temperature); //Fire! temp: 20
        simple_udp_sendto(&udp_conn, str, strlen(str), &dest_ipaddr);

        ++tx_count;
        if ((tx_count % 20) == 0){//while there's fire, the temperature is sustained for 20 sendings
            temperature = random_rand() % 20;
        }
        etimer_set(&fire_timer, random_rand() % (SEND_INTERVAL/60));
      }

      else{
        /* Send beacon to DAG root */
        my_addr = uip_ds6_get_global(ADDR_PREFERRED);
        uiplib_ipaddr_snprint(ip_addr, sizeof(ip_addr), &my_addr->ipaddr); //ip_addr contains node's IP

        snprintf(str, sizeof(str), "I %s am alive (%" PRIu32 ")", ip_addr, tx_count); //str = I node Ipv6 am alive (tx_count)
        LOG_INFO("%s\n", str);
        LOG_INFO_("\n");

        snprintf(str, sizeof(str), "I am alive");//str = "I am alive"
        simple_udp_sendto(&udp_conn, str, strlen(str), &dest_ipaddr);
        tx_count++;
        if (tx_count % 20 == 0){
            temperature = random_rand() % 20;
        }
      }

    } else {
      LOG_INFO("Not reachable yet\n");
      if(tx_count > 0) {
        missed_tx_count++;
      }
    }

    /* Add some jitter */
    etimer_set(&periodic_timer, SEND_INTERVAL
      - CLOCK_SECOND + (random_rand() % (2 * CLOCK_SECOND)));
    etimer_set(&fire_timer, random_rand() % (SEND_INTERVAL/60));
  }

  PROCESS_END();
}
/*---------------------------------------------------------------------------*/
