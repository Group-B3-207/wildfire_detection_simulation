#include "ids_consensus.h"
#include <stdio.h>

#define IDS_ROOT_ID 1u

#define IDS_MAX_SUSPECTS 4u
#define IDS_MAX_ACCUSERS 4u
#define IDS_CONSENSUS_THRESHOLD 2u

typedef struct {
  uint16_t suspect_id;
  uint16_t accusers[IDS_MAX_ACCUSERS];
  uint8_t accuser_count;
  uint8_t confirmed;
} ids_suspect_t;

static ids_suspect_t suspects[IDS_MAX_SUSPECTS];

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
    printf("IDS blackhole_CONFIRMED by consensus: node %u, %u independent "
           "accusers\n",
           suspect_id, s->accuser_count);
  }
}
