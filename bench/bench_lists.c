/* Benchmark: lists vs utlist (vendored bench/utlist.h, BSD licence in file).
 * Output CSV: algorithm,size,ms  (one run; aggregator takes medians) */
#include "lists.h"
#include "lists_ai.h"
#include "lists_skip.h"
#include "utlist.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <limits.h>
static double now_ms(void) {
#ifdef _WIN32
  static long long freq = 0;
  long long counter;
  __declspec(dllimport) int __stdcall QueryPerformanceCounter(long long *);
  __declspec(dllimport) int __stdcall QueryPerformanceFrequency(long long *);
  if (!freq) QueryPerformanceFrequency(&freq);
  QueryPerformanceCounter(&counter);
  return (double)counter * 1000.0 / (double)freq;
#else
  struct timespec ts;
  timespec_get(&ts, TIME_UTC);
  return ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6;
#endif
}
static unsigned rng_state;
static int next_rand(void) {
  rng_state = rng_state * 1664525u + 1013904223u;
  return (int)(rng_state >> 8) % 1000000;
}
typedef struct unode { int value; struct unode *next; } unode_t;
static int ucmp(unode_t *a, unode_t *b) {
  return (a->value > b->value) - (a->value < b->value);
}
static int check_sorted(lists_t *l) {
  for (lists_node_t *n = lists_head(l); n && lists_next(l, n);
       n = lists_next(l, n))
    if (n->value > lists_next(l, n)->value) return 0;
  return 1;
}
static void bench_sort(const char *name, int *data, size_t n, int kind) {
  lists_t l;
  if (!lists_init_arena(&l, 4096)) exit(1);
  for (size_t i = 0; i < n; i++)
    if (!lists_push_back(&l, data[i])) exit(1);
  double t0 = now_ms();
  if (kind == 0) lists_sort_merge(&l);
  else if (kind == 1) lists_sort_natural(&l);
  else if (kind == 2) lists_sort_radix(&l);
  else lists_ai_sort(&l);
  double dt = now_ms() - t0;
  if (!check_sorted(&l)) { fprintf(stderr, "not sorted %s\n", name); exit(1); }
  printf("%s,%zu,%.3f\n", name, n, dt);
  lists_clear(&l);
}
int main(int argc, char **argv) {
  size_t n = argc > 1 ? (size_t)atol(argv[1]) : 100000;
  if (!n || n > INT_MAX || n > SIZE_MAX / sizeof(int)) return 1;
  int *data = (int *)malloc(n * sizeof(int));
  if (!data) return 1;
  rng_state = 12345;
  for (size_t i = 0; i < n; i++) data[i] = next_rand();
  /* push_front arena vs lazy arena vs utlist prepend */
  {
    lists_t l; if (!lists_init_arena(&l, 4096)) return 1;
    double t0 = now_ms();
    for (size_t i = 0; i < n; i++) if (!lists_push_front(&l, data[i])) return 1;
    printf("push_front_arena,%zu,%.3f\n", n, now_ms() - t0);
    lists_clear(&l);
  }
  {
    lists_t l; lists_init(&l);
    double t0 = now_ms();
    for (size_t i = 0; i < n; i++) if (!lists_push_front(&l, data[i])) return 1;
    printf("push_front_lazy_arena,%zu,%.3f\n", n, now_ms() - t0);
    lists_clear(&l);
  }
  {
    unode_t *head = NULL;
    double t0 = now_ms();
    for (size_t i = 0; i < n; i++) {
      unode_t *u = (unode_t *)malloc(sizeof(unode_t));
      u->value = data[i]; LL_PREPEND(head, u);
    }
    printf("utlist_prepend,%zu,%.3f\n", n, now_ms() - t0);
    unode_t *u, *tmp;
    LL_FOREACH_SAFE(head, u, tmp) { free(u); }
  }
  bench_sort("sort_merge", data, n, 0);
  bench_sort("sort_natural", data, n, 1);
  bench_sort("sort_radix", data, n, 2);
  bench_sort("sort_ai", data, n, 3);
  {
    unode_t *head = NULL;
    for (size_t i = 0; i < n; i++) {
      unode_t *u = (unode_t *)malloc(sizeof(unode_t));
      u->value = data[i]; LL_PREPEND(head, u);
    }
    LL_REVERSE(head);
    double t0 = now_ms();
    LL_SORT(head, ucmp);
    printf("utlist_sort,%zu,%.3f\n", n, now_ms() - t0);
    unode_t *u, *tmp;
    LL_FOREACH_SAFE(head, u, tmp) { free(u); }
  }
  /* nearly sorted: natural / AI vs merge */
  for (size_t i = 0; i < n; i++) data[i] = (int)i;
  rng_state = 777;
  for (int i = 0; i < 100; i++) {
    size_t a = (size_t)next_rand() % n, b = (size_t)next_rand() % n;
    int t = data[a]; data[a] = data[b]; data[b] = t;
  }
  bench_sort("sort_merge_nearly_sorted", data, n, 0);
  bench_sort("sort_natural_nearly_sorted", data, n, 1);
  bench_sort("sort_ai_nearly_sorted", data, n, 3);
  /* reverse + find + arena SIMD contains */
  {
    lists_t l; if (!lists_init_arena(&l, 4096)) return 1;
    for (size_t i = 0; i < n; i++) if (!lists_push_back(&l, (int)i)) return 1;
    double t0 = now_ms(); lists_reverse(&l);
    printf("reverse,%zu,%.3f\n", n, now_ms() - t0);
    /* Same keys for both APIs. After reversal list order is the
       opposite of physical slot order. Report total time for 100 calls. */
    const int keys[] = {0, (int)(n / 2), (int)n - 1, -1};
    const char *names[] = {"slot0", "mid", "last_slot", "miss"};
    for (int k = 0; k < 4; ++k) {
      volatile unsigned hits = 0;
      t0 = now_ms();
      for (int i = 0; i < 100; ++i)
        hits += lists_find(&l, keys[k]) != NULL;
      double elapsed = now_ms() - t0;
      if (hits != (keys[k] < 0 ? 0u : 100u)) return 1;
      printf("find_%s_100,%zu,%.3f\n", names[k], n, elapsed);
      hits = 0;
      t0 = now_ms();
      for (int i = 0; i < 100; ++i)
        hits += lists_arena_contains(&l, keys[k]);
      elapsed = now_ms() - t0;
      if (hits != (keys[k] < 0 ? 0u : 100u)) return 1;
      printf("arena_contains_%s_100,%zu,%.3f\n", names[k], n, elapsed);
    }
    lists_clear(&l);
  }
  /* skip list search vs linear find, skewed AI access vs classic */
  {
    lists_skip_t s; if (!lists_skip_init(&s, 42)) return 1;
    for (size_t i = 0; i < n; i++) if (!lists_skip_insert(&s, (int)i)) return 1;
    double t0 = now_ms();
    volatile int hits = 0;
    for (int i = 0; i < 10000; i++)
      hits += lists_skip_contains(&s, (i * 37) % (int)n) ? 1 : 0;
    printf("skip_search_10k,%zu,%.3f\n", n, now_ms() - t0);
    (void)hits;
    lists_skip_clear(&s);
  }
  {
    lists_t l; lists_init(&l);
    for (int i = 0; i < 1000; i++) if (!lists_push_back(&l, i)) return 1;
    lists_ai_t ai; lists_ai_init(&ai);
    double t0 = now_ms();
    for (int i = 0; i < 100000; i++) {
      int v = (i % 10 < 9) ? 999 : (i % 1000); /* skewed hot set */
      lists_ai_access(&ai, &l, v);
    }
    printf("ai_access_skewed_100k,%zu,%.3f\n", l.size, now_ms() - t0);
    lists_clear(&l);
    lists_init(&l);
    for (int i = 0; i < 1000; i++) if (!lists_push_back(&l, i)) return 1;
    t0 = now_ms();
    long long checksum = 0;
    for (int i = 0; i < 100000; i++) {
      int v = (i % 10 < 9) ? 999 : (i % 1000);
      lists_node_t *f = lists_find(&l, v);
      checksum += f ? f->value : -1;
    }
    double elapsed = now_ms() - t0;
    fprintf(stderr, "classic checksum %lld\n", checksum);
    printf("classic_find_skewed_100k,%zu,%.3f\n", l.size, elapsed);
    lists_clear(&l);
  }
  free(data);
  return 0;
}
