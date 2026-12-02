#ifndef TPOOL_H
#define TPOOL_H
#include <pthread.h>
#include <stdalign.h>
#include <stdatomic.h>
#include <stdint.h>

typedef struct {
  pthread_t thread;
  void *data;
  uint8_t id;

} thread_t;

typedef void (*worker_fn)(thread_t *);

typedef struct {
  atomic_uint generation;
  thread_t *threads;
  atomic_uintptr_t work;
  atomic_uintptr_t *data;
  uint8_t thread_count;
  atomic_bool running;

  alignas(64) atomic_uint active_workers;
} pool_t;

void pool_init(pool_t *pool, uint8_t thread_count);
void pool_dispatch_wait(pool_t *pool, worker_fn work, void *data);
void pool_destroy(pool_t *pool);

#endif
