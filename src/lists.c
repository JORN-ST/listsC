#include "lists.h"
#include "lists_internal.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#if defined(LISTS_HAVE_SSE2_ASM) && (defined(__x86_64__) || defined(_M_X64))
#include <cpuid.h>
#endif
#if defined(__AVX2__) && (defined(__GNUC__) || defined(__clang__))
#include <immintrin.h>
#define LISTS_HAVE_AVX2 1
#endif
#if (defined(__GNUC__) || defined(__clang__)) && !defined(LISTS_NO_PREFETCH)
#define LISTS_PREFETCH(p) __builtin_prefetch((p), 0, 1)
#else
#define LISTS_PREFETCH(p) ((void)0)
#endif
/* Arena: one contiguous growable block of 16-byte nodes linked by
 * 32-bit offsets, plus a parallel int values[] array (SIMD-scannable)
 * and a valid[] bitmap. Sequential allocation is cache friendly,
 * offsets survive reallocation, bulk free is O(1). The arena grows in
 * large blocks (at least LISTS_ARENA_BLOCK nodes, 1 MiB of nodes) so
 * building a million-node list reallocates only a handful of times. */
#define LISTS_ARENA_BLOCK 65536u
static bool arena_reserve(lists_arena_t *a, size_t capacity) {
  if (capacity <= a->capacity) return true;
  if (capacity > LISTS_NIL) capacity = LISTS_NIL;
  if (capacity > SIZE_MAX / sizeof(*a->nodes)) return false;
  lists_node_t *nodes =
      (lists_node_t *)realloc(a->nodes, capacity * sizeof(*nodes));
  if (!nodes) return false;
  a->nodes = nodes;
  int *values = (int *)realloc(a->values, capacity * sizeof(*values));
  if (!values) return false;
  a->values = values;
  unsigned char *valid =
      (unsigned char *)realloc(a->valid, capacity * sizeof(*valid));
  if (!valid) return false;
  memset(valid + a->capacity, 0, capacity - a->capacity);
  a->valid = valid;
  a->capacity = capacity;
  return true;
}
static bool arena_ensure(lists_t *list) {
  if (list->arena) return true;
  lists_arena_t *a = (lists_arena_t *)calloc(1, sizeof(*a));
  if (!a) return false;
  a->initial = LISTS_ARENA_BLOCK;
  a->free_head = LISTS_NIL;
  list->arena = a;
  return true;
}
/* Allocate a node slot, return its offset or LISTS_NIL on failure. */
static lists_offset_t node_new(lists_t *list, int value) {
  if (!arena_ensure(list)) return LISTS_NIL;
  lists_arena_t *a = list->arena;
  lists_offset_t offset;
  if (a->free_head != LISTS_NIL) {
    offset = a->free_head;
    a->free_head = a->nodes[offset].next;
  } else {
    if (a->used == a->capacity) {
      size_t capacity = a->capacity ? a->capacity * 2 : a->initial;
      if (capacity < a->capacity + LISTS_ARENA_BLOCK)
        capacity = a->capacity + LISTS_ARENA_BLOCK;
      if (!arena_reserve(a, capacity)) return LISTS_NIL;
    }
    if (a->used >= LISTS_NIL) return LISTS_NIL;
    offset = (lists_offset_t)a->used++;
  }
  lists_node_t *node = &a->nodes[offset];
  node->value = value;
  node->freq = 0;
  node->next = LISTS_NIL;
  node->arena_index = offset;
  a->values[offset] = value;
  a->valid[offset] = 1;
  return offset;
}
static void node_free(lists_t *list, lists_offset_t offset) {
  lists_arena_t *a = list->arena;
  a->valid[offset] = 0; /* keep the SIMD arena scan correct */
  a->nodes[offset].next = a->free_head;
  a->free_head = offset;
}

lists_node_t *lists_node_at(const lists_t *list, lists_offset_t offset) {
  return lists__node(list, offset);
}
lists_node_t *lists_head(const lists_t *list) {
  return list->size ? lists__node(list, list->head) : LISTS_NULLPTR;
}
lists_node_t *lists_tail(const lists_t *list) {
  return list->size ? lists__node(list, list->tail) : LISTS_NULLPTR;
}
lists_node_t *lists_next(const lists_t *list, const lists_node_t *node) {
  return node ? lists__node(list, node->next) : LISTS_NULLPTR;
}

void lists_init(lists_t *list) {
  list->head = list->tail = LISTS_NIL;
  list->size = 0;
  list->arena = LISTS_NULLPTR;
  atomic_init(&list->op_count, 0);
}
size_t lists_op_count(const lists_t *list) {
  return atomic_load((lists_atomic_size_t *)&list->op_count);
}
static void count_op(lists_t *list) { atomic_fetch_add(&list->op_count, 1); }
bool lists_init_arena(lists_t *list, size_t chunk_nodes) {
  lists_init(list);
  if (!arena_ensure(list)) return false;
  list->arena->initial = chunk_nodes ? chunk_nodes : 1024;
  return arena_reserve(list->arena, list->arena->initial);
}
void lists_clear(lists_t *list) {
  if (list->arena) {
    free(list->arena->nodes);
    free(list->arena->values);
    free(list->arena->valid);
    free(list->arena);
  }
  list->head = list->tail = LISTS_NIL;
  list->size = 0;
  list->arena = LISTS_NULLPTR;
  atomic_store(&list->op_count, 0);
}
size_t lists_size(const lists_t *list) { return list->size; }
bool lists_empty(const lists_t *list) { return list->size == 0; }

bool lists_push_front(lists_t *list, int value) {
  lists_offset_t offset = node_new(list, value);
  if (offset == LISTS_NIL) return false;
  list->arena->nodes[offset].next = list->size ? list->head : LISTS_NIL;
  list->head = offset;
  if (!list->size) list->tail = offset;
  list->size++;
  count_op(list);
  return true;
}

bool lists_push_front_long(lists_t *list, long value) {
  return lists_push_front(list, (int)value);
}
bool lists_push_front_unsigned(lists_t *list, unsigned value) {
  return lists_push_front(list, (int)value);
}
bool lists_push_back(lists_t *list, int value) {
  lists_offset_t offset = node_new(list, value);
  if (offset == LISTS_NIL) return false;
  if (list->size)
    list->arena->nodes[list->tail].next = offset;
  else
    list->head = offset;
  list->tail = offset;
  list->size++;
  count_op(list);
  return true;
}

bool lists_pop_front(lists_t *list, int *out) {
  if (!list->size) return false;
  lists_offset_t offset = list->head;
  lists_node_t *node = &list->arena->nodes[offset];
  if (out) *out = node->value;
  list->head = node->next;
  if (--list->size == 0) list->tail = LISTS_NIL;
  node_free(list, offset);
  count_op(list);
  return true;
}

bool lists_remove(lists_t *list, int value) {
  lists_node_t *nodes = list->arena ? list->arena->nodes : LISTS_NULLPTR;
  lists_offset_t prev = LISTS_NIL, offset = list->size ? list->head : LISTS_NIL;
  while (offset != LISTS_NIL) {
    lists_offset_t next = nodes[offset].next;
    if (next != LISTS_NIL) LISTS_PREFETCH(&nodes[next]);
    if (nodes[offset].value == value) {
      if (prev != LISTS_NIL)
        nodes[prev].next = next;
      else
        list->head = next;
      if (list->tail == offset) list->tail = prev;
      if (--list->size == 0) list->head = list->tail = LISTS_NIL;
      node_free(list, offset);
      count_op(list);
      return true;
    }
    prev = offset;
    offset = next;
  }
  return false;
}

lists_node_t *lists_find(lists_t *list, int value) {
  if (!list->size) return LISTS_NULLPTR;
  lists_node_t *nodes = list->arena->nodes;
  for (lists_offset_t offset = list->head; offset != LISTS_NIL;
       offset = nodes[offset].next) {
    lists_offset_t next = nodes[offset].next;
    if (next != LISTS_NIL) LISTS_PREFETCH(&nodes[next]);
    if (nodes[offset].value == value) return &nodes[offset];
  }
  return LISTS_NULLPTR;
}

void lists_print(const lists_t *list, FILE *stream) {
  bool first = true;
  if (list->size) {
    const lists_node_t *nodes = list->arena->nodes;
    for (lists_offset_t offset = list->head; offset != LISTS_NIL;
         offset = nodes[offset].next) {
      fprintf(stream, first ? "%d" : " %d", nodes[offset].value);
      first = false;
    }
  }
  fputc('\n', stream);
}

void lists_reverse(lists_t *list) {
  if (list->size < 2) return;
  lists_node_t *nodes = list->arena->nodes;
  lists_offset_t prev = LISTS_NIL, offset = list->head;
  list->tail = list->head;
  while (offset != LISTS_NIL) {
    lists_offset_t next = nodes[offset].next;
    if (next != LISTS_NIL) LISTS_PREFETCH(&nodes[next]);
    nodes[offset].next = prev;
    prev = offset;
    offset = next;
  }
  list->head = prev;
}

bool lists_has_cycle(const lists_t *list) {
  if (list->size < 2) return false;
  const lists_node_t *nodes = list->arena->nodes;
  lists_offset_t slow = list->head, fast = list->head;
  while (fast != LISTS_NIL && nodes[fast].next != LISTS_NIL) {
    slow = nodes[slow].next;
    fast = nodes[nodes[fast].next].next;
    if (slow == fast) return true;
  }
  return false;
}

bool lists_merge(lists_t *dst, lists_t *src) {
  if (!dst || !src || dst == src) return false;
  if (!src->size) return true;
  if (dst->arena && dst->arena == src->arena) {
    /* same arena: O(1) offset splice */
    if (dst->size)
      dst->arena->nodes[dst->tail].next = src->head;
    else
      dst->head = src->head;
    dst->tail = src->tail;
    dst->size += src->size;
  } else {
    /* different arenas: offsets are arena-local, copy the values */
    const lists_node_t *nodes = src->arena->nodes;
    for (lists_offset_t offset = src->head; offset != LISTS_NIL;
         offset = nodes[offset].next)
      if (!lists_push_back(dst, nodes[offset].value)) return false;
    lists_clear(src);
    return true;
  }
  src->head = src->tail = LISTS_NIL;
  src->size = 0;
  return true;
}
/* Merge two sorted offset chains; branchless-style selection, prefetched. */
static lists_offset_t merge_chains(lists_node_t *nodes, lists_offset_t a,
                                   lists_offset_t b,
                                   lists_offset_t *tail_out) {
  lists_offset_t head = LISTS_NIL, tail = LISTS_NIL;
  while (a != LISTS_NIL && b != LISTS_NIL) {
    if (nodes[a].next != LISTS_NIL) LISTS_PREFETCH(&nodes[nodes[a].next]);
    if (nodes[b].next != LISTS_NIL) LISTS_PREFETCH(&nodes[nodes[b].next]);
    bool take_a = nodes[a].value <= nodes[b].value;
    lists_offset_t pick = take_a ? a : b;
    a = take_a ? nodes[a].next : a;
    b = take_a ? b : nodes[b].next;
    if (tail != LISTS_NIL)
      nodes[tail].next = pick;
    else
      head = pick;
    tail = pick;
  }
  lists_offset_t rest = a != LISTS_NIL ? a : b;
  if (tail != LISTS_NIL)
    nodes[tail].next = rest;
  else
    head = tail = rest;
  while (tail != LISTS_NIL && nodes[tail].next != LISTS_NIL)
    tail = nodes[tail].next;
  *tail_out = tail;
  return head;
}
static lists_offset_t split_run(lists_node_t *nodes, lists_offset_t head,
                                size_t width, lists_offset_t *rest) {
  if (head == LISTS_NIL) {
    *rest = LISTS_NIL;
    return LISTS_NIL;
  }
  lists_offset_t offset = head;
  for (size_t i = 1; i < width && nodes[offset].next != LISTS_NIL; i++)
    offset = nodes[offset].next;
  *rest = nodes[offset].next;
  nodes[offset].next = LISTS_NIL;
  return head;
}

void lists_sort_merge(lists_t *list) {
  if (list->size < 2) return;
  lists_node_t *nodes = list->arena->nodes;
  for (size_t width = 1; width < list->size; width *= 2) {
    lists_offset_t rest = list->head, out_head = LISTS_NIL;
    lists_offset_t out_tail = LISTS_NIL;
    while (rest != LISTS_NIL) {
      lists_offset_t r1, next;
      lists_offset_t a = split_run(nodes, rest, width, &r1);
      lists_offset_t b = split_run(nodes, r1, width, &next);
      lists_offset_t mtail;
      lists_offset_t merged = merge_chains(nodes, a, b, &mtail);
      if (out_tail != LISTS_NIL)
        nodes[out_tail].next = merged;
      else
        out_head = merged;
      out_tail = mtail;
      rest = next;
    }
    list->head = out_head;
    list->tail = out_tail;
  }
}

static lists_offset_t detect_run(lists_node_t *nodes, lists_offset_t head,
                                 lists_offset_t *rest) {
  if (head == LISTS_NIL || nodes[head].next == LISTS_NIL) {
    *rest = LISTS_NIL;
    return head;
  }
  lists_offset_t second = nodes[head].next;
  bool descending = nodes[second].value < nodes[head].value;
  lists_offset_t offset = second;
  while (nodes[offset].next != LISTS_NIL &&
         (descending ? nodes[nodes[offset].next].value < nodes[offset].value
                     : nodes[nodes[offset].next].value >= nodes[offset].value))
    offset = nodes[offset].next;
  *rest = nodes[offset].next;
  nodes[offset].next = LISTS_NIL;
  if (descending) { /* reverse run in place */
    lists_offset_t prev = LISTS_NIL, cur = head;
    while (cur != LISTS_NIL) {
      lists_offset_t nx = nodes[cur].next;
      nodes[cur].next = prev;
      prev = cur;
      cur = nx;
    }
    return prev;
  }
  return head;
}
void lists_sort_natural(lists_t *list) {
  if (list->size < 2) return;
  lists_node_t *nodes = list->arena->nodes;
  for (;;) {
    lists_offset_t rest = list->head, out_head = LISTS_NIL;
    lists_offset_t out_tail = LISTS_NIL;
    size_t merges = 0;
    while (rest != LISTS_NIL) {
      lists_offset_t r1 = LISTS_NIL, next = LISTS_NIL;
      lists_offset_t a = detect_run(nodes, rest, &r1);
      lists_offset_t b =
          r1 != LISTS_NIL ? detect_run(nodes, r1, &next) : LISTS_NIL;
      lists_offset_t mtail = LISTS_NIL;
      lists_offset_t merged =
          b != LISTS_NIL ? merge_chains(nodes, a, b, &mtail) : a;
      if (b == LISTS_NIL) {
        mtail = merged;
        while (nodes[mtail].next != LISTS_NIL) mtail = nodes[mtail].next;
      } else {
        merges++;
      }
      if (out_tail != LISTS_NIL)
        nodes[out_tail].next = merged;
      else
        out_head = merged;
      out_tail = mtail;
      rest = next;
    }
    list->head = out_head;
    list->tail = out_tail;
    if (merges == 0) break;
  }
}

void lists_sort_radix(lists_t *list) {
  if (list->size < 2) return;
  lists_node_t *nodes = list->arena->nodes;
  for (int pass = 0; pass < 4; pass++) {
    lists_offset_t heads[256], tails[256];
    for (int i = 0; i < 256; i++) heads[i] = tails[i] = LISTS_NIL;
    lists_offset_t offset = list->head;
    while (offset != LISTS_NIL) {
      lists_offset_t next = nodes[offset].next;
      if (next != LISTS_NIL) LISTS_PREFETCH(&nodes[next]);
      uint32_t key = ((uint32_t)nodes[offset].value) ^ 0x80000000u;
      unsigned bucket = (key >> (pass * 8)) & 0xFFu;
      nodes[offset].next = LISTS_NIL;
      if (tails[bucket] != LISTS_NIL)
        nodes[tails[bucket]].next = offset;
      else
        heads[bucket] = offset;
      tails[bucket] = offset;
      offset = next;
    }
    lists_offset_t head = LISTS_NIL, tail = LISTS_NIL;
    for (int i = 0; i < 256; i++) {
      if (heads[i] == LISTS_NIL) continue;
      if (tail != LISTS_NIL)
        nodes[tail].next = heads[i];
      else
        head = heads[i];
      tail = tails[i];
    }
    list->head = head;
    list->tail = tail;
  }
}

void lists_sort_insertion(lists_t *list) {
  if (list->size < 2) return;
  lists_node_t *nodes = list->arena->nodes;
  lists_offset_t sorted = LISTS_NIL, offset = list->head;
  while (offset != LISTS_NIL) {
    lists_offset_t next = nodes[offset].next;
    if (sorted == LISTS_NIL || nodes[offset].value < nodes[sorted].value) {
      nodes[offset].next = sorted;
      sorted = offset;
    } else {
      lists_offset_t s = sorted;
      while (nodes[s].next != LISTS_NIL &&
             nodes[nodes[s].next].value <= nodes[offset].value)
        s = nodes[s].next;
      nodes[offset].next = nodes[s].next;
      nodes[s].next = offset;
    }
    offset = next;
  }
  list->head = sorted;
  list->tail = sorted;
  while (nodes[list->tail].next != LISTS_NIL)
    list->tail = nodes[list->tail].next;
}

typedef struct {
  lists_offset_t offset;
} heap_entry_t;
static void heap_sift_down(const lists_node_t *nodes, heap_entry_t *h,
                           size_t n, size_t i) {
  for (;;) {
    size_t l = 2 * i + 1, r = 2 * i + 2, smallest = i;
    if (l < n && nodes[h[l].offset].value < nodes[h[smallest].offset].value)
      smallest = l;
    if (r < n && nodes[h[r].offset].value < nodes[h[smallest].offset].value)
      smallest = r;
    if (smallest == i) break;
    heap_entry_t tmp = h[i];
    h[i] = h[smallest];
    h[smallest] = tmp;
    i = smallest;
  }
}
bool lists_merge_k(lists_t *dst, lists_t *lists[], size_t k) {
  if (!dst || dst->size || !lists || !k || k > SIZE_MAX / sizeof(heap_entry_t))
    return false;
  /* Reserve all copy slots before transferring ownership or changing links.
   * The first nonempty input supplies the arena for a lazy destination. */
  lists_arena_t *target = dst->arena;
  size_t copies = 0;
  for (size_t i = 0; i < k; ++i) {
    const lists_t *src = lists[i];
    if (!src || src == dst) return false;
    if (!src->size) continue;
    if (!target) target = src->arena;
    if (src->arena != target) {
      if (src->size > LISTS_NIL - copies) return false;
      copies += src->size;
    }
  }
  heap_entry_t *heap = (heap_entry_t *)malloc(k * sizeof(*heap));
  if (!heap) return false;
  if (copies) {
    for (lists_offset_t slot = target->free_head;
         copies && slot != LISTS_NIL; slot = target->nodes[slot].next)
      --copies;
    if (copies > LISTS_NIL - target->used ||
        !arena_reserve(target, target->used + copies)) {
      free(heap);
      return false;
    }
  }
  size_t hn = 0;
  /* Offsets are arena-local: adopt the first source arena when dst has
   * none. Sources in another arena are copied value by value into a
   * temporary chain living in dst's arena, so the heap merge below
   * only ever sees sorted offset chains from one arena. */
  for (size_t i = 0; i < k; i++) {
    if (!lists[i]->size) continue;
    if (!dst->arena) {
      dst->arena = lists[i]->arena;
      lists[i]->arena = LISTS_NULLPTR;
      heap[hn++].offset = lists[i]->head;
      dst->size += lists[i]->size;
      lists[i]->head = lists[i]->tail = LISTS_NIL;
      lists[i]->size = 0;
    } else if (lists[i]->arena == dst->arena) {
      heap[hn++].offset = lists[i]->head;
      dst->size += lists[i]->size;
      lists[i]->head = lists[i]->tail = LISTS_NIL;
      lists[i]->size = 0;
    } else {
      lists_t tmp;
      lists_init(&tmp);
      tmp.arena = dst->arena; /* borrow: never lists_clear(&tmp) */
      const lists_node_t *nodes = lists[i]->arena->nodes;
      for (lists_offset_t offset = lists[i]->head; offset != LISTS_NIL;
           offset = nodes[offset].next) {
        if (!lists_push_back(&tmp, nodes[offset].value)) {
          free(heap);
          return false;
        }
      }
      heap[hn++].offset = tmp.head;
      dst->size += tmp.size;
      lists_clear(lists[i]);
    }
  }
  if (!hn) {
    free(heap);
    return true;
  }
  lists_node_t *nodes = dst->arena->nodes;
  for (size_t i = hn / 2; i-- > 0;) heap_sift_down(nodes, heap, hn, i);
  lists_offset_t head = LISTS_NIL, tail = LISTS_NIL;
  while (hn) {
    lists_offset_t pick = heap[0].offset;
    lists_offset_t next = nodes[pick].next;
    if (next != LISTS_NIL) {
      LISTS_PREFETCH(&nodes[next]);
      heap[0].offset = next;
    } else {
      heap[0] = heap[--hn];
    }
    if (hn) heap_sift_down(nodes, heap, hn, 0);
    if (tail != LISTS_NIL)
      nodes[tail].next = pick;
    else
      head = pick;
    tail = pick;
  }
  nodes[tail].next = LISTS_NIL;
  dst->head = head;
  dst->tail = tail;
  free(heap);
  return true;
}

lists_simd_t lists_simd_level(void) {
#if defined(LISTS_HAVE_SSE2_ASM) && (defined(__x86_64__) || defined(_M_X64))
  static _Atomic int cached = -1;
  int level = atomic_load_explicit(&cached, memory_order_relaxed);
  if (level >= 0) return (lists_simd_t)level;
  level = LISTS_SIMD_NONE;
  unsigned eax, ebx, ecx, edx;
  if (__get_cpuid(1, &eax, &ebx, &ecx, &edx)) {
    if (edx & bit_SSE2) level = LISTS_SIMD_SSE2;
    /* AVX2 needs OSXSAVE + XCR0[2:1] (xmm+ymm state) + leaf 7 EBX.5 */
    if ((ecx & bit_OSXSAVE) && (ecx & bit_AVX)) {
      unsigned xcr0_lo, xcr0_hi;
      __asm__ volatile("xgetbv" : "=a"(xcr0_lo), "=d"(xcr0_hi) : "c"(0));
      if ((xcr0_lo & 0x6) == 0x6 &&
          __get_cpuid_count(7, 0, &eax, &ebx, &ecx, &edx) &&
          (ebx & bit_AVX2)) {
        level = LISTS_SIMD_AVX2;
#ifdef LISTS_HAVE_AVX512_ASM
        /* AVX-512F + opmask/ZMM XCR0 state (bits 5,6,7) */
        if ((ebx & bit_AVX512F) && (xcr0_lo & 0xe6) == 0xe6)
          level = LISTS_SIMD_AVX512;
#endif
      }
    }
  }
  atomic_store_explicit(&cached, level, memory_order_relaxed);
  return (lists_simd_t)level;
#else
  return LISTS_SIMD_NONE;
#endif
}

bool lists_arena_contains_scalar(const lists_t *list, int value) {
  if (!list->arena) return false;
  const lists_arena_t *a = list->arena;
  for (size_t i = 0; i < a->used; i++)
    if (a->valid[i] && a->values[i] == value) return true;
  return false;
}

bool lists_arena_contains(const lists_t *list, int value) {
  if (!list->arena) return false;
  const lists_arena_t *a = list->arena;
#ifdef LISTS_HAVE_SSE2_ASM
  size_t i = 0;
  while (i < a->used) {
    lists_simd_t simd = lists_simd_level();
    long hit =
#ifdef LISTS_HAVE_AVX512_ASM
        simd == LISTS_SIMD_AVX512
            ? lists_arena_scan_avx512(a->values + i, a->used - i, value)
            :
#endif
        simd == LISTS_SIMD_AVX2
            ? lists_arena_scan_avx2(a->values + i, a->used - i, value)
            : lists_arena_scan_sse2(a->values + i, a->used - i, value);
    if (hit < 0) break;
    i += (size_t)hit;
    if (a->valid[i]) return true;
    i++; /* stale slot: resume after it */
  }
  return false;
#else
  size_t i = 0;
#ifdef LISTS_HAVE_AVX2
  __m256i needle = _mm256_set1_epi32(value);
  for (; i + 8 <= a->used; i += 8) {
    __m256i vals = _mm256_loadu_si256((const __m256i *)(a->values + i));
    __m256i eq = _mm256_cmpeq_epi32(vals, needle);
    unsigned mask = (unsigned)_mm256_movemask_epi8(eq);
    while (mask) {
      unsigned bit = (unsigned)__builtin_ctz(mask);
      if (a->valid[i + bit / 4]) return true;
      mask &= mask - 1;
    }
  }
#endif
  for (; i < a->used; i++)
    if (a->valid[i] && a->values[i] == value) return true;
  return false;
#endif
}
