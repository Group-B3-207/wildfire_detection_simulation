#include "ids.h"
#include <stdio.h>

#define IDS_ROOT_ID 1u
#define IDS_WATCHDOG_MIN_SAMPLES 3u

#define IDS_MAX_SUSPECTS 4u
#define IDS_MAX_ACCUSERS 4u
#define IDS_CONSENSUS_THRESHOLD 2u

static uint16_t wd_parent_id = 0;
static uint16_t wd_sent = 0;
static uint16_t wd_overheard = 0;
static uint8_t wd_has_sibling = 0;

typedef struct {
  uint16_t suspect_id;
  uint16_t accusers[IDS_MAX_ACCUSERS];
  uint8_t accuser_count;
  uint8_t confirmed;
} ids_suspect_t;

static ids_suspect_t suspects[IDS_MAX_SUSPECTS];

void ids_watchdog_on_sent_to_parent(uint16_t parent_id) {
  if (parent_id != wd_parent_id) {
    wd_parent_id = parent_id;
    wd_sent = 0;
    wd_overheard = 0;
    wd_has_sibling = 0;
  }
  wd_sent++;
}

void ids_watchdog_on_overheard(uint16_t sender_id, uint16_t receiver_id) {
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
  if (wd_parent_id == 0 || wd_parent_id == IDS_ROOT_ID) {
    return 0;
  }
  if (wd_sent >= IDS_WATCHDOG_MIN_SAMPLES) {
    if (wd_overheard == 0) {
      printf("IDS blackhole-suspect (local): parent %u got %u pkts, forwarded 0\n",
             wd_parent_id, wd_sent);
      if (wd_has_sibling) {
        suspect = wd_parent_id;
      } else {
        printf("IDS blackhole-CONFIRMED (lone child): node %u, no siblings to corroborate\n",
               wd_parent_id);
      }
    }
    wd_sent = 0;
    wd_overheard = 0;
  }
  return suspect;
}

static ids_suspect_t *find_or_add_suspect(uint16_t suspect_id) {
  uint8_t i;
  for (i = 0; i < IDS_MAX_SUSPECTS; i++) {
    if (suspects[i].suspect_id == suspect_id) {
      return &suspects[i];
    }
  }
  for (i = 0; i < IDS_MAX_SUSPECTS; i++) {
    if (suspects[i].suspect_id == 0) {
      suspects[i].suspect_id = suspect_id;
      suspects[i].accuser_count = 0;
      suspects[i].confirmed = 0;
      return &suspects[i];
    }
  }
  return NULL;
}

void ids_consensus_on_accusation(uint16_t accuser_id, uint16_t suspect_id) {
  uint8_t i;
  ids_suspect_t *s;

  if (accuser_id == 0 || suspect_id == 0 || suspect_id == IDS_ROOT_ID) {
    return;
  }

  s = find_or_add_suspect(suspect_id);
  if (s == NULL) {
    return;
  }

  for (i = 0; i < s->accuser_count; i++) {
    if (s->accusers[i] == accuser_id) {
      return;
    }
  }

  if (s->accuser_count < IDS_MAX_ACCUSERS) {
    s->accusers[s->accuser_count] = accuser_id;
    s->accuser_count++;
  }

  printf("IDS consensus: node %u accused by %u (total %u accusers)\n",
         suspect_id, accuser_id, s->accuser_count);

  if (!s->confirmed && s->accuser_count >= IDS_CONSENSUS_THRESHOLD) {
    s->confirmed = 1;
    printf("IDS blackhole_CONFIRMED by consensus: node %u, %u independent accusers\n",
           suspect_id, s->accuser_count);
  }
}
