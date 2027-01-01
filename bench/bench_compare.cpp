/* Head-to-head benchmark: listsC vs GLib GSList vs utlist vs std::list vs
 * std::forward_list vs Linux kernel list (userspace port) vs Boost.Intrusive vs folly
 * IntrusiveList vs EASTL list (the last three when found at configure).
 *
 * Same input data (fixed seed), same operations, 5 interleaved rounds with
 * rotating variant order, one warmup pass at 1/10 size. Output CSV:
 * variant,op,size,round,ms   (aggregate medians with compare_median.py)
 *
 * Operations per variant:
 *   build_front - prepend all elements (allocation included)
 *   sort        - sort a list built in input order (construction untimed)
 *   traverse    - sum all values of the sorted list
 *   arena_scan  - listsC only: full arena membership scan, absent needle,
 *                 SSE2 assembly (when built) vs scalar C reference
 */
#include "lists.h"
#include "utlist.h"
#include "kernel_list.h"
#ifdef LISTS_HAVE_BOOST
#include <boost/intrusive/list.hpp>
#endif
#ifdef LISTS_HAVE_FOLLY
#include <folly/container/IntrusiveList.h>
#endif
#ifdef LISTS_HAVE_EASTL
#include <EASTL/list.h>
/* EASTL requires user-provided array new/delete overloads. */
void *operator new[](size_t size, const char *, int, unsigned int,
                     const char *, int) { return std::malloc(size); }
void *operator new[](size_t size, size_t, size_t, const char *, int,
                     unsigned int, const char *, int) {
  return std::malloc(size);
}
#endif
#ifdef LISTS_HAVE_GLIB
#include <glib.h>
#endif
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <forward_list>
#include <list>
#include <vector>

static double now_ms() {
  using namespace std::chrono;
  return duration_cast<duration<double, std::milli>>(
             steady_clock::now().time_since_epoch())
      .count();
}
static unsigned rng_state;
static int next_rand() {
  rng_state = rng_state * 1664525u + 1013904223u;
  return (int)(rng_state >> 8) % 1000000;
}
struct UNode {
  int value;
  UNode *next;
};
static int ucmp(UNode *a, UNode *b) {
  return (a->value > b->value) - (a->value < b->value);
}
#ifdef LISTS_HAVE_GLIB
static gint gcmp(gconstpointer a, gconstpointer b) {
  long x = (long)(intptr_t)a, y = (long)(intptr_t)b;
  return (x > y) - (x < y);
}
#endif
static void emit(const char *variant, const char *op, size_t n, int round,
                 double ms) {
  std::printf("%s,%s,%zu,%d,%.3f\n", variant, op, n, round, ms);
  std::fflush(stdout);
}
static volatile long long sink;

static void run_lists(const std::vector<int> &data, int round, bool radix) {
  const char *name = radix ? "listsC_radix" : "listsC_merge";
  size_t n = data.size();
  lists_t l;
  double t0 = now_ms();
  if (!lists_init_arena(&l, 65536)) std::exit(1);
  for (int v : data)
    if (!lists_push_front(&l, v)) std::exit(1);
  emit(name, "build_front", n, round, now_ms() - t0);
  lists_clear(&l);
  if (!lists_init_arena(&l, 65536)) std::exit(1);
  for (int v : data)
    if (!lists_push_back(&l, v)) std::exit(1);
  t0 = now_ms();
  if (radix) lists_sort_radix(&l); else lists_sort_merge(&l);
  emit(name, "sort", n, round, now_ms() - t0);
  t0 = now_ms();
  long long sum = 0;
  for (lists_node_t *p = lists_head(&l); p; p = lists_next(&l, p)) sum += p->value;
  emit(name, "traverse", n, round, now_ms() - t0);
  sink = sum;
  lists_clear(&l);
}
static void run_utlist(const std::vector<int> &data, int round) {
  size_t n = data.size();
  UNode *head = nullptr;
  double t0 = now_ms();
  for (int v : data) {
    UNode *u = (UNode *)std::malloc(sizeof(UNode));
    u->value = v;
    LL_PREPEND(head, u);
  }
  emit("utlist", "build_front", n, round, now_ms() - t0);
  UNode *u, *tmp;
  LL_FOREACH_SAFE(head, u, tmp) std::free(u);
  head = nullptr;
  for (auto it = data.rbegin(); it != data.rend(); ++it) {
    UNode *node = (UNode *)std::malloc(sizeof(UNode));
    node->value = *it;
    LL_PREPEND(head, node);
  }
  t0 = now_ms();
  LL_SORT(head, ucmp);
  emit("utlist", "sort", n, round, now_ms() - t0);
  t0 = now_ms();
  long long sum = 0;
  LL_FOREACH(head, u) sum += u->value;
  emit("utlist", "traverse", n, round, now_ms() - t0);
  sink = sum;
  LL_FOREACH_SAFE(head, u, tmp) std::free(u);
}
#ifdef LISTS_HAVE_GLIB
static void run_gslist(const std::vector<int> &data, int round) {
  size_t n = data.size();
  GSList *head = nullptr;
  double t0 = now_ms();
  for (int v : data) head = g_slist_prepend(head, GINT_TO_POINTER(v));
  emit("glib_gslist", "build_front", n, round, now_ms() - t0);
  g_slist_free(head);
  head = nullptr;
  for (auto it = data.rbegin(); it != data.rend(); ++it)
    head = g_slist_prepend(head, GINT_TO_POINTER(*it));
  t0 = now_ms();
  head = g_slist_sort(head, gcmp);
  emit("glib_gslist", "sort", n, round, now_ms() - t0);
  t0 = now_ms();
  long long sum = 0;
  for (GSList *p = head; p; p = p->next) sum += GPOINTER_TO_INT(p->data);
  emit("glib_gslist", "traverse", n, round, now_ms() - t0);
  sink = sum;
  g_slist_free(head);
}
#endif
template <class List>
static void run_std(const char *name, const std::vector<int> &data, int round) {
  size_t n = data.size();
  List l;
  double t0 = now_ms();
  for (int v : data) l.push_front(v);
  emit(name, "build_front", n, round, now_ms() - t0);
  l.clear();
  l.assign(data.begin(), data.end());  // input order, outside the timer
  t0 = now_ms();
  l.sort();
  emit(name, "sort", n, round, now_ms() - t0);
  t0 = now_ms();
  long long sum = 0;
  for (int v : l) sum += v;
  emit(name, "traverse", n, round, now_ms() - t0);
  sink = sum;
  if (!std::is_sorted(l.begin(), l.end())) {
    std::fprintf(stderr, "%s sort failed\n", name);
    std::exit(2);
  }
}

struct KNode { int value; struct list_head node; };
static int kcmp(const struct list_head *a, const struct list_head *b) {
  int x = list_entry(a, KNode, node)->value;
  int y = list_entry(b, KNode, node)->value;
  return (x > y) - (x < y);
}
static void run_kernel(const std::vector<int> &data, int round) {
  size_t n = data.size();
  LIST_HEAD(head);
  double t0 = now_ms();
  for (int v : data) {
    KNode *k = (KNode *)std::malloc(sizeof(KNode));
    k->value = v;
    list_add(&k->node, &head);
  }
  emit("kernel_list", "build_front", n, round, now_ms() - t0);
  struct list_head *pos, *tmp;
  list_for_each_safe(pos, tmp, &head) std::free(list_entry(pos, KNode, node));
  INIT_LIST_HEAD(&head);
  for (auto it = data.rbegin(); it != data.rend(); ++it) {
    KNode *k = (KNode *)std::malloc(sizeof(KNode));
    k->value = *it;
    list_add(&k->node, &head);
  }
  t0 = now_ms();
  list_sort_userspace(&head, kcmp);
  emit("kernel_list", "sort", n, round, now_ms() - t0);
  t0 = now_ms();
  long long sum = 0;
  list_for_each(pos, &head) sum += list_entry(pos, KNode, node)->value;
  emit("kernel_list", "traverse", n, round, now_ms() - t0);
  sink = sum;
  list_for_each_safe(pos, tmp, &head) std::free(list_entry(pos, KNode, node));
}
#ifdef LISTS_HAVE_BOOST
struct BNode : boost::intrusive::list_base_hook<> { int value; };
static void run_boost(const std::vector<int> &data, int round) {
  size_t n = data.size();
  boost::intrusive::list<BNode> l;
  double t0 = now_ms();
  for (int v : data) {
    BNode *b = new BNode;
    b->value = v;
    l.push_front(*b);
  }
  emit("boost_intrusive", "build_front", n, round, now_ms() - t0);
  l.clear_and_dispose([](BNode *b) { delete b; });
  for (auto it = data.rbegin(); it != data.rend(); ++it) {
    BNode *b = new BNode;
    b->value = *it;
    l.push_front(*b);
  }
  t0 = now_ms();
  l.sort([](const BNode &a, const BNode &b) { return a.value < b.value; });
  emit("boost_intrusive", "sort", n, round, now_ms() - t0);
  t0 = now_ms();
  long long sum = 0;
  for (const BNode &b : l) sum += b.value;
  emit("boost_intrusive", "traverse", n, round, now_ms() - t0);
  sink = sum;
  l.clear_and_dispose([](BNode *b) { delete b; });
}
#endif
#ifdef LISTS_HAVE_FOLLY
struct FNode { int value; folly::IntrusiveListHook hook; };
static void run_folly(const std::vector<int> &data, int round) {
  size_t n = data.size();
  folly::IntrusiveList<FNode, &FNode::hook> l;
  double t0 = now_ms();
  for (int v : data) {
    FNode *f = new FNode;
    f->value = v;
    l.push_front(*f);
  }
  emit("folly_intrusive", "build_front", n, round, now_ms() - t0);
  l.clear_and_dispose([](FNode *f) { delete f; });
  for (auto it = data.rbegin(); it != data.rend(); ++it) {
    FNode *f = new FNode;
    f->value = *it;
    l.push_front(*f);
  }
  /* folly::IntrusiveList has no sort() API. Workaround measured separately:
   * pointer array + std::sort + relink (allocation of the array included). */
  t0 = now_ms();
  std::vector<FNode *> ptrs;
  ptrs.reserve(n);
  for (FNode &f : l) ptrs.push_back(&f);
  std::sort(ptrs.begin(), ptrs.end(),
            [](const FNode *a, const FNode *b) { return a->value < b->value; });
  l.clear();
  for (auto it = ptrs.rbegin(); it != ptrs.rend(); ++it) l.push_front(**it);
  emit("folly_intrusive", "sort_relink", n, round, now_ms() - t0);
  t0 = now_ms();
  long long sum = 0;
  for (const FNode &f : l) sum += f.value;
  emit("folly_intrusive", "traverse", n, round, now_ms() - t0);
  sink = sum;
  l.clear_and_dispose([](FNode *f) { delete f; });
}
#endif
#ifdef LISTS_HAVE_EASTL
static void run_eastl(const std::vector<int> &data, int round) {
  size_t n = data.size();
  eastl::list<int> l;
  double t0 = now_ms();
  for (int v : data) l.push_front(v);
  emit("eastl_list", "build_front", n, round, now_ms() - t0);
  l.clear();
  for (int v : data) l.push_back(v);
  t0 = now_ms();
  l.sort();
  emit("eastl_list", "sort", n, round, now_ms() - t0);
  t0 = now_ms();
  long long sum = 0;
  for (int v : l) sum += v;
  emit("eastl_list", "traverse", n, round, now_ms() - t0);
  sink = sum;
}
#endif
static void run_arena_scan(const std::vector<int> &data, int round) {
  size_t n = data.size();
  lists_t l;
  if (!lists_init_arena(&l, 65536)) std::exit(1);
  for (int v : data)
    if (!lists_push_back(&l, v)) std::exit(1);
  const int absent = 2000000000;
  double t0 = now_ms();
  volatile int found_c = lists_arena_contains_scalar(&l, absent) ? 1 : 0;
  emit("listsC_arena", "scan_c", n, round, now_ms() - t0);
  t0 = now_ms();
  volatile int found = lists_arena_contains(&l, absent) ? 1 : 0;
  emit("listsC_arena", "scan_dispatch", n, round, now_ms() - t0);
#ifdef LISTS_HAVE_SSE2_ASM
  static std::vector<int> flat;
  if (flat.size() != n) flat = data;
  t0 = now_ms();
  volatile int found_sse2 = lists_arena_scan_sse2(flat.data(), n, absent) >= 0;
  emit("listsC_arena", "scan_sse2_asm", n, round, now_ms() - t0);
  if (lists_simd_level() == LISTS_SIMD_AVX2) {
    t0 = now_ms();
    volatile int found_avx2 = lists_arena_scan_avx2(flat.data(), n, absent) >= 0;
    emit("listsC_arena", "scan_avx2_asm", n, round, now_ms() - t0);
    if (found_avx2) std::exit(2);
  }
  if (found_sse2) std::exit(2);
#endif
  if (found_c || found) std::exit(2);
  lists_clear(&l);
}

int main(int argc, char **argv) {
  size_t n = argc > 1 ? (size_t)std::atol(argv[1]) : 1000000;
  int rounds = argc > 2 ? std::atoi(argv[2]) : 5;
  std::vector<int> data(n);
  rng_state = 12345;
  for (size_t i = 0; i < n; i++) data[i] = next_rand();

  using Runner = void (*)(const std::vector<int> &, int);
  std::vector<Runner> runners = {
      [](const std::vector<int> &d, int r) { run_lists(d, r, false); },
      [](const std::vector<int> &d, int r) { run_lists(d, r, true); },
#ifdef LISTS_HAVE_GLIB
      run_gslist,
#endif
      run_utlist,
      [](const std::vector<int> &d, int r) {
        run_std<std::list<int>>("std_list", d, r);
      },
      [](const std::vector<int> &d, int r) {
        run_std<std::forward_list<int>>("std_forward_list", d, r);
      },
      run_kernel,
#ifdef LISTS_HAVE_BOOST
      run_boost,
#endif
#ifdef LISTS_HAVE_FOLLY
      run_folly,
#endif
#ifdef LISTS_HAVE_EASTL
      run_eastl,
#endif
      run_arena_scan};
  /* warmup at 1/10 size, round = -1 rows are dropped by the aggregator */
  std::vector<int> warm(data.begin(), data.begin() + (long)(n / 10));
  for (Runner r : runners) r(warm, -1);
  for (int round = 0; round < rounds; round++) {
    size_t shift = (size_t)round % runners.size();
    for (size_t k = 0; k < runners.size(); k++)
      runners[(k + shift) % runners.size()](data, round);
  }
  std::fprintf(stderr, "sink=%lld\n", (long long)sink);
  return 0;
}
