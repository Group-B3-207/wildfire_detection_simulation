#include "blackhole_watchdog.h"
#include "sys/clock.h"
#include <stdio.h>

#define IDS_ROOT_ID 1u
#define IDS_WATCHDOG_MIN_SAMPLES 3u

#define IDS_SAMPLE_PERIOD_S 300u
#define IDS_SAMPLE_WINDOW_S 60u

static uint16_t wd_parent_id = 0;
static uint16_t wd_sent = 0;
static uint16_t wd_overheard = 0;
static uint8_t wd_has_sibling = 0;

uint8_t ids_watchdog_sampling_active(void) {
  return (clock_seconds() % IDS_SAMPLE_PERIOD_S) < IDS_SAMPLE_WINDOW_S;
}

void ids_watchdog_on_sent_to_parent(uint16_t parent_id) {
  if (!ids_watchdog_sampling_active()) {
    return;
  }
  if (parent_id != wd_parent_id) {
    wd_parent_id = parent_id;
    wd_sent = 0;
    wd_overheard = 0;
    wd_has_sibling = 0;
  }
  wd_sent++;
}

void ids_watchdog_on_overheard(uint16_t sender_id, uint16_t receiver_id) {
  if (!ids_watchdog_sampling_active()) {
    return;
  }
  if (sender_id == 0 || wd_parent_id == 0) {
    return;
  }
  if (sender_id == wd_parent_id) {
    wd_overheard++;
  } else if (receiver_id == wd_parent_id) {
    wd_has_sibling = 1;
  }
}

uint16_t ids_watchdog_tick(void) {
  uint16_t suspect = 0;
  if (!ids_watchdog_sampling_active()) {
    return 0;
  }
  if (wd_parent_id == 0 || wd_parent_id == IDS_ROOT_ID) {
    return 0;
  }
  if (wd_sent >= IDS_WATCHDOG_MIN_SAMPLES) {
    if (wd_overheard == 0) {
      printf(
          "IDS blackhole-suspect (local): parent %u got %u pkts, forwarded 0\n",
          wd_parent_id, wd_sent);
      if (wd_has_sibling) {
        suspect = wd_parent_id;
      } else {
        printf("IDS blackhole-CONFIRMED (lone child): node %u, no siblings to "
               "corroborate\n",
               wd_parent_id);
      }
    }
    wd_sent = 0;
    wd_overheard = 0;
  }
  return suspect;
}
