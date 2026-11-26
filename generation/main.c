#include "lib/t_pool.h"
#include <bits/time.h>
#include <pthread.h>
#include <stdio.h>
#include <time.h>

void pool_init(pool_t *pool, uint8_t thread_count);
void pool_dispatch_wait(pool_t *pool, worker_fn work, void *data);
void pool_destroy(pool_t *pool);

typedef void (*worker_fn)(thread_t *);
static void work(thread_t *t) {
  pool_t *pool = (pool_t *)t->data;

  char command[56] = {};
  for (int i = t->id; i < 20; i += pool->thread_count + 1) {
    printf("Thread: %i Index: %i\n", t->id, i);
    int a = sprintf(command, "/home/user/contiki-ng/headless.sh %i >NUL 2>&1",
                    500 + i);
    command[a] = 0;
    FILE *fp = popen(command, "re");

    pclose(fp);
  }

  printf("Thread done: %i\n", t->id);
}
int main() {

  pool_t pool;
  int thread_count = 8;
  struct timespec start, end;
  clock_gettime(CLOCK_MONOTONIC, &start);
  pool_init(&pool, thread_count);
  pool_dispatch_wait(&pool, work, NULL);
  clock_gettime(CLOCK_MONOTONIC, &end);
  double elapsed =
      (end.tv_sec - start.tv_sec) + (end.tv_nsec - start.tv_nsec) / 1e9;
  printf("Total time: %f\n", elapsed);
  pool_destroy(&pool);
}
