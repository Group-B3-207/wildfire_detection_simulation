#ifndef RPL_ROUTES_H_
#define RPL_ROUTES_H_

#include <stdint.h>
#include "sys/clock.h"
#include "stb_ds.h"

#define MAX_HOPS   13
#define MAX_ROUTES 16

struct route {
  uint8_t parent_id;        /* parent node in this route (not the bs but the first node in it) */
  uint8_t path[MAX_HOPS];   /* packet route through the nodes */
  uint8_t total_nodes;      /* how many nodes form the route*/
};

struct node_routes {
  clock_time_t timestamp;               /* last routes update */
  struct route route[MAX_ROUTES];      /* 16 possible routes */
  uint8_t last_parent_id;               /* last used node as a parent */
  uint8_t number_of_routes;
};

#endif /* RPL_ROUTES_H_ */