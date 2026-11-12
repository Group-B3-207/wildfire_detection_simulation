#include "ids.h"
#include <stdio.h>

#define IDS_ROOT_ID 1u
#define IDS_WATCHDOG_MIN_SAMPLES 3u

static uint16_t wd_parent_id = 0;
static uint16_t wd_sent = 0;
static uint16_t wd_overheard = 0;

void ids_watchdog_on_sent_to_parent(uint16_t parent_id) {
  if (parent_id != wd_parent_id) {
    wd_parent_id = parent_id;
    wd_sent = 0;
    wd_overheard = 0;
  }
  wd_sent++;
}

void ids_watchdog_on_overheard(uint16_t sender_id) {
  if (sender_id != 0 && sender_id == wd_parent_id) {
    wd_overheard++;
  }
}

void ids_watchdog_tick(void) {
  if (wd_parent_id == 0 || wd_parent_id == IDS_ROOT_ID) {
    return;
  }
  if (wd_sent >= IDS_WATCHDOG_MIN_SAMPLES) {
    if (wd_overheard == 0) {
      printf("IDS blackhole-alert: parent %u got %u pkts, forwarded 0\n",
             wd_parent_id, wd_sent);
    }
    wd_sent = 0;
    wd_overheard = 0;
  }
}
