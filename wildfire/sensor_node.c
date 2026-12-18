#include "custom_standard_net/ipv6/simple-udp.h"
#include "custom_standard_net/ipv6/uip-ds6-route.h"
#include "custom_standard_net/linkaddr.h"
#include "custom_standard_net/netstack.h"
#include "custom_standard_net/routing/routing.h"
#include "helpers/ack_logger.h"
#include "helpers/ack_route.h"
#include "helpers/common.h"
#include "helpers/logger.h"
#include "helpers/serial_parser.h"
#include "os_wrappers/ids/blackhole/blackhole_watchdog.h"
#include "os_wrappers/ids/common/ids_consensus.h"
#include "os_wrappers/ids/ids_report.h"
#include "os_wrappers/rpl_dag/dio_info.h"
#include "os_wrappers/udp_package_forwarding/package_forward_callbacks.h"
#include "random.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define ACK_TIMEOUT_S 3
#define MAX_ATTEMPTS 3

PROCESS(wildfire_sensor_node, "Sensor node process");
AUTOSTART_PROCESSES(&wildfire_sensor_node);

#define SENSOR_CHECK_INTERVAL_S 10

#define SENSOR_SEND_MAX_S (10 * 60)

#define DIVERSE_TX_RATIO 4

#define TEMPERATURE_INITIAL 25
#define TEMPERATURE_MAX 100
#define HUMIDITY_INITIAL 50
#define HUMIDITY_MAX 100
#define THRESHOLD_TEMPERATURE 50
#define THRESHOLD_HUMIDITY 15
#define SMOKE_PROBABILITY 200

static struct simple_udp_connection udp_conn;
static struct simple_udp_connection ids_conn;
static struct simple_udp_connection ack_conn;
static uint8_t temperature = TEMPERATURE_INITIAL;
static uint8_t max_temperature = TEMPERATURE_INITIAL;
static enum SENSOR_EMERGENCY_CODE emergency_code = SENSOR_EMERGENCY_CODE_NONE;
static uint32_t agg_sum = 0;
static uint16_t agg_count = 0;

static int32_t time_offset = 0;

/* ACK / retransmission state */
static struct packet_processed_data pending_packet;

static bool waiting_for_ack = false;
static bool ack_received = false;
static uint8_t attempts = 0;
static struct etimer ack_timer;
// static uint16_t next_seq = 0;
__attribute__((unused)) static uint32_t synced_time(void) {
  return (uint32_t)((int32_t)clock_seconds() + time_offset);
}
static void ids_set_promiscuous(uint8_t on) {
  radio_value_t rx_mode;
  if (NETSTACK_RADIO.get_value(RADIO_PARAM_RX_MODE, &rx_mode) ==
      RADIO_RESULT_OK) {
    if (on) {
      rx_mode &= ~RADIO_RX_MODE_ADDRESS_FILTER;
    } else {
      rx_mode |= RADIO_RX_MODE_ADDRESS_FILTER;
    }
    NETSTACK_RADIO.set_value(RADIO_PARAM_RX_MODE, rx_mode);
  }
}
static uint32_t node_rng_state = 1;

static uint32_t node_rng_next(void) {
  uint32_t x = node_rng_state;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  return node_rng_state = x;
}

static void node_rng_seed(uint16_t id) {
  node_rng_state = ((uint32_t)id * 2654435761u) ^ 0xA5C3A5C3u;
  if (node_rng_state == 0) {
    node_rng_state = 1;
  }
  for (int i = 0; i < 8; i++) {
    node_rng_next();
  }
}

/*
static uint8_t random_walk(uint8_t value, uint8_t max) {
  int16_t next = (int16_t)value + (int16_t)(node_rng_next() % 5) - 2;

  if (next < 0) {
    next = 0;
  }

  if (next > max) {
    next = max;
  }

  return (uint8_t)next;
}
*/

static void reset_cycle(void) {
  max_temperature = temperature;
  emergency_code = SENSOR_EMERGENCY_CODE_NONE;
  agg_sum = 0;
  agg_count = 0;
}

static bool check_sensor(void) {
  // Changing tempearture to be purely random instaed of climbing
  // temperature = random_walk(temperature, TEMPERATURE_MAX);
  temperature = random_rand() % (THRESHOLD_TEMPERATURE + 1);

  if (temperature > max_temperature) {
    max_temperature = temperature;
  }

  agg_sum += temperature;
  agg_count += 1;

  if (temperature >= THRESHOLD_TEMPERATURE) {

    APP_LOG_INFO(log_sensor_threshold(node_type, temperature));
    emergency_code = SENSOR_EMRGENCY_CODE_THRESHOLD_TEMPERATURE;
  } else {
    return false;
  }

  return true;
}
static bool pending_critical = false;
static route_t sent_routes[2];
static uint8_t sent_n = 0;
static uint32_t last_ack_time =
    0; /* clock_seconds() of the last matching ACK */
#define SECOND_ACK_WINDOW_S 10

static bool sent_acked[2];
static struct etimer settle_timer;
static bool settling = false;
#define SETTLE_S 4

/* Called when the settle time ends, or before the next packet starts. */
static void settle_finish(void) {
  uint8_t i;
  if (!settling) {
    return;
  }
  settling = false;
  for (i = 0; i < sent_n; i++) {
    if (!sent_acked[i]) {
      route_report_result(&sent_routes[i], false, attempts);
    }
  }
}

static void penalize_sent_routes(void) { /* timeout: only unACKed routes */
  uint8_t i;
  for (i = 0; i < sent_n; i++) {
    if (!sent_acked[i]) {
      route_report_result(&sent_routes[i], false, attempts);
    }
  }
}

/* ------------------------------------------------------------------
 * 2. Replace the functions from send_via_backup() down to ack_rx_callback()
 * ------------------------------------------------------------------ */

static void send_via_backup(const struct packet_processed_data *pkt,
                            const uip_ipaddr_t *dest,
                            const uip_ipaddr_t *pref_addr,
                            const uip_ipaddr_t *backup_addr) {
  uip_ds6_defrt_t *d = uip_ds6_defrt_lookup(pref_addr);
  if (d != NULL) {
    uip_ds6_defrt_rm(d);
  }
  uip_ds6_defrt_add(backup_addr, 0);
  simple_udp_sendto(&udp_conn, pkt, sizeof(*pkt), dest);
  d = uip_ds6_defrt_lookup(backup_addr);
  if (d != NULL) {
    uip_ds6_defrt_rm(d);
  }
  uip_ds6_defrt_add(pref_addr, 0);
}

static bool same_route(const route_t *a, const route_t *b) {
  return a->len == b->len && memcmp(a->ids, b->ids, a->len) == 0;
}

/* Send one copy of pkt over route r (first hop = r->ids[r->len - 1]). */

static bool transmit_on_route(const struct packet_processed_data *pkt,
                              const route_t *r, const route_t *alt,
                              const uip_ipaddr_t *dest) {
  struct packet_processed_data tmp;
  const uip_ipaddr_t *first = NULL;
  const uip_ipaddr_t *def = uip_ds6_defrt_choose();
  uip_ipaddr_t first_c, pref_c;

  if (r->len == 0 || r->len > ROUTE_MAX_LEN || def == NULL) {
    return false;
  }
  first = ipaddr_from_id(r->ids[r->len - 1]);
  if (first == NULL) {
    return false;
  }
  uip_ipaddr_copy(&first_c, first);
  uip_ipaddr_copy(&pref_c, def);

  memcpy(&tmp, pkt, sizeof(tmp));
  tmp.header.route = *r;
  memset(&tmp.alt_route, 0, sizeof(tmp.alt_route));
  if (alt != NULL) {
    tmp.alt_route = *alt;
  }
  calc_auth(&tmp);

  if (uip_ipaddr_cmp(&first_c, &pref_c)) {
    simple_udp_sendto(&udp_conn, &tmp, sizeof(tmp), dest);
  } else {
    send_via_backup(&tmp, dest, &pref_c, &first_c);
  }
  ids_watchdog_on_sent_to_parent((first_c.u8[14] << 8) | first_c.u8[15]);
  return true;
}

/* Pick routes (critical: best two verified, regular: random) and send. */
static void transmit_selected(const struct packet_processed_data *pkt,
                              bool critical, const uip_ipaddr_t *dest) {
  route_t sel[2];
  uint8_t n = critical ? route_select_critical(sel) : route_select_regular(sel);
  uint8_t i;

  sent_n = 0;
  memset(sent_acked, 0, sizeof(sent_acked));
  for (i = 0; i < n; i++) {
    const route_t *alt = (n > 1) ? &sel[1 - i] : NULL;
    if (transmit_on_route(pkt, &sel[i], alt, dest)) {
      APP_LOG_INFO(log_base_package_sent(node_type, pkt, &sel[i]));
      sent_routes[sent_n++] = sel[i];
    }
  }
  if (sent_n == 0 && route_get_own()->route.len > 0) { /* plain RPL fallback */
    struct packet_processed_data tmp;
    memcpy(&tmp, pkt, sizeof(tmp));
    tmp.header.route = route_get_own()->route;
    calc_auth(&tmp);
    simple_udp_sendto(&udp_conn, &tmp, sizeof(tmp), dest);
    sent_routes[0] = route_get_own()->route;
    sent_n = 1;
  }
  printf("[TX]: pkt=%u critical=%u routes=%u attempt=%u\n",
         pkt->header.package_id, critical, sent_n, attempts);
}
/*
static void send_processed_package(const uip_ipaddr_t *dest_ipaddr) {
  if (attack_modes[AttackModeBlackhole]) {
    return;
  }
  if (agg_count == 0) {
    return;
  }
  settle_finish();
  struct packet_processed_data out_data;
  memset(&out_data, 0, sizeof(out_data));

  out_data.header.packet_type = PACKET_TYPE_PROCESSED;
  out_data.header.node_id = node_id;
  out_data.header.package_id = node_rng_next() % UINT16_MAX;
  out_data.emergency_code = emergency_code;
  out_data.data_amount = agg_count;
  out_data.avg_temperature_value = (uint8_t)(agg_sum / agg_count);
  out_data.max_temperature_value = max_temperature;
  out_data.header.route = route_get_own()->route; // overwritten per route 

  const bool is_emergency = (emergency_code != SENSOR_EMERGENCY_CODE_NONE);

  attempts = 0;
  waiting_for_ack = true;
  ack_received = false;
  etimer_set(&ack_timer, CLOCK_SECOND * ACK_TIMEOUT_S);

  pending_packet = out_data; // plaintext, no auth yet 
  pending_critical = is_emergency;
  transmit_selected(&pending_packet, is_emergency, dest_ipaddr);
  reset_cycle();
}
*/
static void send_processed_package(const uip_ipaddr_t *dest_ipaddr) {
  struct packet_processed_data out_data;

  if (attack_modes[AttackModeBlackhole] || agg_count == 0) {
    return;
  }
  memset(&out_data, 0, sizeof(out_data));
  out_data.header.packet_type = PACKET_TYPE_PROCESSED;
  out_data.header.node_id = node_id;
  out_data.header.package_id = node_rng_next() % UINT16_MAX;
  out_data.emergency_code = emergency_code;
  out_data.data_amount = agg_count;
  out_data.avg_temperature_value = (uint8_t)(agg_sum / agg_count);
  out_data.max_temperature_value = max_temperature;

  simple_udp_sendto(&udp_conn, &out_data, sizeof(out_data), dest_ipaddr);
  APP_LOG_INFO(log_base_package_sent(node_type, &out_data, &out_data.header.route))
  reset_cycle();
}


static void ack_rx_callback(struct simple_udp_connection *c,
                            const uip_ipaddr_t *sender_addr,
                            uint16_t sender_port,
                            const uip_ipaddr_t *receiver_addr,
                            uint16_t receiver_port, const uint8_t *data,
                            uint16_t datalen) {
  struct packet_acknowledgement ack;

  if (datalen != sizeof(ack)) {
    printf("Invalid ACK length: %u\n", datalen);
    return;
  }
  memcpy(&ack, data, sizeof(ack));
  if (ack.header.packet_type != PACKET_TYPE_ACKNOWLEDGEMENT) {
    return;
  }

  // unwrap the layer. if node is destination continue, otherwise forward to
  // next node
  if (ack_process_hop(&ack_conn, &ack, node_key) != ACK_FINAL) {
    return;
  }

  {
    uint8_t *buf = (uint8_t *)&ack;
    uint16_t hoff = sizeof(struct packet_header);
    uint16_t aoff = offsetof(struct packet_acknowledgement, auth);
    uint16_t askip = offsetof(struct packet_header, packet_type);
    if (crypto_tag(node_key, buf + askip, aoff - askip) != ack.auth) {
      APP_LOG_INFO(
          log_ack_dropped(node_type, ack.header.package_id, "bad_auth"));
      return;
    }
    crypto_xor(node_key, ack.header.package_id, buf + hoff, aoff - hoff);
  }

  /* Accept the ACK while waiting, or shortly after the first one, so the
   * second route of a dual transmission is credited too. */
  bool in_window = waiting_for_ack ||
                   (clock_seconds() - last_ack_time) <= SECOND_ACK_WINDOW_S;

  if (in_window && ack.acked_seq == pending_packet.header.package_id) {
    uint8_t n = ack.org_route.len;
    uint8_t i;
    bool known = false;

    if (n == 0 || n > ROUTE_MAX_LEN) {
      return;
    }
    /* only credit routes we actually sent this packet on */

    int8_t idx = -1;
    for (i = 0; i < sent_n; i++) {
      if (same_route(&sent_routes[i], &ack.org_route)) {
        idx = i;
        known = true;
        break;
      }
    }
    if (idx < 0 || sent_acked[idx]) {
      return; /* unknown route or duplicate ACK */
    }
    sent_acked[idx] = true;
    if (!known) {
      printf("Got ack via unknown route\n");
      return;
    }

    APP_LOG_INFO(log_ack_received(node_type, ack.acked_seq, &ack.org_route));
    route_report_result(&ack.org_route, true, attempts);
    printf("Got ack via route len=%u first_hop=%u attempt=%u\n", n,
           ack.org_route.ids[n - 1], attempts);

    last_ack_time = clock_seconds();
    if (waiting_for_ack) {
      ack_received = true;
      process_poll(&wildfire_sensor_node);
    }
  }
}

static void ids_rx_callback(struct simple_udp_connection *c,
                            const uip_ipaddr_t *sender_addr,
                            uint16_t sender_port,
                            const uip_ipaddr_t *receiver_addr,
                            uint16_t receiver_port, const uint8_t *data,
                            uint16_t datalen) {
  struct ids_accusation_msg msg;

  if (datalen != sizeof(msg)) {
    return;
  }

  memcpy(&msg, data, sizeof(msg));
  ids_consensus_on_accusation(msg.accuser_id, msg.suspect_id);
}

static void ids_broadcast_accusation(uint16_t suspect_id) {
  struct ids_accusation_msg msg;
  uip_ipaddr_t allnodes;

  msg.accuser_id = node_id;
  msg.suspect_id = suspect_id;

  uip_create_linklocal_allnodes_mcast(&allnodes);
  simple_udp_sendto(&ids_conn, &msg, sizeof(msg), &allnodes);
}

static clock_time_t random_send_interval(void) {
  return CLOCK_SECOND * (node_rng_next() % (SENSOR_SEND_MAX_S + 1));
}

PROCESS_THREAD(wildfire_sensor_node, ev, data) {

  node_type = MOTE_TYPE_SENSOR_NODE;
  static struct etimer sensor_timer;
  static struct etimer send_timer;
  static struct etimer ids_timer;
  static bool joined_dag = false;
  static uip_ipaddr_t dest_ipaddr;
  static uint8_t ids_prev_sampling = 1;

  bool emergency;

  node_id = (linkaddr_node_addr.u8[LINKADDR_SIZE - 2] << 8) |
            linkaddr_node_addr.u8[LINKADDR_SIZE - 1];

  PROCESS_BEGIN();

  node_rng_seed(node_id);

  simple_udp_register(&udp_conn, UDP_CLIENT_PORT, NULL, UDP_SERVER_PORT, NULL);
  simple_udp_register(&ids_conn, IDS_PORT, NULL, IDS_PORT, ids_rx_callback);
  simple_udp_register(&ack_conn, ACK_PORT, NULL, 0, ack_rx_callback);

  ids_set_promiscuous(ids_watchdog_sampling_active());

  etimer_set(&sensor_timer, CLOCK_SECOND * SENSOR_CHECK_INTERVAL_S);

  etimer_set(&send_timer, random_send_interval());

  etimer_set(&ids_timer, CLOCK_SECOND * IDS_REPORT_INTERVAL_S);

  while (1) {
    PROCESS_WAIT_EVENT();

    if (attack_mode_updated) {
      APP_LOG_INFO(log_updated_modes(node_type, attack_modes))
      set_package_forwarding_callback(default_package_forward_callback);
      set_sinkhole(false);
      set_version_attack(false);
      if (attack_modes[AttackModeBlackhole]) {
        set_package_forwarding_callback(black_hole_package_forward_callback);
      }
      if (attack_modes[AttackModeSelectiveForwarding]) {
        set_package_forwarding_callback(selective_forwarding_package_callback);
      }
      if (attack_modes[AttackModeSinkhole]) {
        set_sinkhole(true);
      }
      if (attack_modes[AttackModeVersion]) {
        set_version_attack(true);
      }

      attack_mode_updated = false;
    }

    if (!(NETSTACK_ROUTING.node_is_reachable() &&
          NETSTACK_ROUTING.get_root_ipaddr(&dest_ipaddr))) {

      if (joined_dag) {
        joined_dag = false;
        APP_LOG_INFO(log_left_dag(node_type))
      }

    } else if (!joined_dag) {
      joined_dag = true;
      APP_LOG_INFO(log_joined_dag(node_type))
    }

    if (etimer_expired(&sensor_timer)) {
      etimer_reset(&sensor_timer);

      {
        uint8_t sampling = ids_watchdog_sampling_active();
        if (sampling != ids_prev_sampling) {
          ids_prev_sampling = sampling;
          ids_set_promiscuous(sampling);
          printf("IDS watchdog sampling %s\n", sampling ? "ON" : "OFF");
        }
      }

      {
        uint16_t suspect = ids_watchdog_tick();
        if (suspect != 0) {
          ids_consensus_on_accusation(node_id, suspect);
          ids_broadcast_accusation(suspect);
        }
      }

      emergency = check_sensor();

      /* Don't overwrite a packet that is still waiting for its ACK */
      if (emergency && joined_dag && !waiting_for_ack) {

        send_processed_package(&dest_ipaddr);

        etimer_set(&send_timer, random_send_interval());
      }
    }

    /* ---- ACK handling / retransmission ---- */
    if (waiting_for_ack) {
      if (ack_received) {
        waiting_for_ack = false;
        ack_received = false;
        etimer_stop(&ack_timer);
        if (sent_n > 1) {
          settling = true;
          etimer_set(&settle_timer, CLOCK_SECOND * SETTLE_S);
        }
      } else if (etimer_expired(&ack_timer)) {
        penalize_sent_routes();
        if (attempts < MAX_ATTEMPTS && joined_dag) {
          attempts++;
          APP_LOG_INFO(log_packet_retry(
              node_type, pending_packet.header.package_id, attempts));
          transmit_selected(&pending_packet, pending_critical, &dest_ipaddr);
          etimer_set(&ack_timer, CLOCK_SECOND * ACK_TIMEOUT_S);
        } else {
          APP_LOG_INFO(log_packet_lost(
              node_type, pending_packet.header.package_id, attempts));
          waiting_for_ack = false;
        }
      }
    }

    if (etimer_expired(&send_timer) && !waiting_for_ack) {
      if (joined_dag) {
        send_processed_package(&dest_ipaddr);
      }
      etimer_set(&send_timer, random_send_interval());
    }

    if (etimer_expired(&ids_timer)) {
      etimer_reset(&ids_timer);
      if (joined_dag) {
        ids_send_report(&udp_conn); // Send IDS rank nbr report to root
      }
    }
    if (settling && etimer_expired(&settle_timer)) {
      settle_finish();
    }
  }

  PROCESS_END();
}
