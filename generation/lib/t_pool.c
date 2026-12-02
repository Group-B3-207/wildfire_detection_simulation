#include "t_pool.h"
#include <emmintrin.h>
#include <immintrin.h>
#include <pthread.h>
#include <sched.h>
#include <stdalign.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdlib.h>

void *worker_proc(void *arg) {
  thread_t *t = (thread_t *)arg;
  pool_t *pool = (pool_t *)t->data;
  uint8_t id = t->id;
  uint8_t count = pool->thread_count;
  uint64_t last_generation = 0;
  uint64_t spins;
  while (atomic_load(&pool->running)) {
    spins = 0;
    while (last_generation == atomic_load(&pool->generation)) {
      if (!atomic_load(&pool->running)) {
        return NULL;
      }
      if (spins < 50000) {
        _mm_pause();
        spins += 1;
      } else {
        sched_yield();
      }
    }
    last_generation = atomic_load(&pool->generation);
    if (pool->work) {
      ((worker_fn)pool->work)(t);
    }
    atomic_fetch_sub(&pool->active_workers, 1);
  }
  return NULL;
}

void pool_init(pool_t *pool, uint8_t thread_count) {
  atomic_store(&pool->running, true);
  atomic_store(&pool->generation, 0);
  atomic_store(&pool->active_workers, 0);
  pool->thread_count = thread_count - 1;
  pool->threads = malloc((pool->thread_count) * sizeof(thread_t));
  uint8_t count = pool->thread_count;
  for (int i = 0; i < count; i++) {
    pool->threads[i].id = i;
    pool->threads[i].data = pool;
    pthread_create(&pool->threads[i].thread, NULL, worker_proc,
                   &pool->threads[i]);
  }
}

void pool_dispatch_wait(pool_t *pool, worker_fn work, void *data) {
  pool->data = data;
  pool->work = (uintptr_t)work;
  atomic_store(&pool->active_workers, pool->thread_count);
  atomic_fetch_add(&pool->generation, 1);
  thread_t t = {.id = pool->thread_count, .data = pool};
  work(&t);
  while (atomic_load(&pool->active_workers) > 0) {
    _mm_pause();
  }
}

void pool_destroy(pool_t *pool) {
  atomic_store(&pool->running, false);
  for (int i = 0; i < pool->thread_count; i++) {
    pthread_join(pool->threads[i].thread, NULL);
  }
  free(pool->threads);
}
