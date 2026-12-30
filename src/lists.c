#include "lists.h"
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
/* Arena: nodes, a parallel int values[] array (SIMD-scannable) and a
 * valid[] bitmap live in one chunk allocation, so sequential allocation
 * is cache friendly and bulk free is O(chunks). */
struct lists_arena {
  size_t chunk_nodes;
  struct lists_chunk *chunks;
  lists_node_t *free_list;
};
typedef struct lists_chunk {
  struct lists_chunk *next;
  size_t used;
  size_t capacity;
  lists_node_t *nodes;
  int *values;
  unsigned char *valid;
} lists_chunk_t;
LISTS_MAYBE_UNUSED static lists_chunk_t *arena_new_chunk(lists_arena_t *a) {
  size_t n = a->chunk_nodes;
  size_t bytes = sizeof(lists_chunk_t) + n * sizeof(lists_node_t) +
                 n * sizeof(int) + n;
  lists_chunk_t *c = (lists_chunk_t *)malloc(bytes);
  if (!c) return LISTS_NULLPTR;
  c->next = a->chunks; c->used = 0; c->capacity = n;
  c->nodes = (lists_node_t *)(c + 1);
  c->values = (int *)(c->nodes + n);
  c->valid = (unsigned char *)(c->values + n);
  memset(c->valid, 0, n);
  a->chunks = c;
  return c;
}
LISTS_MAYBE_UNUSED static lists_node_t *node_new(lists_t *list, int value) {
  lists_node_t *node;
  if (list->arena) {
    lists_arena_t *a = list->arena;
    if (a->free_list) {
      node = a->free_list; a->free_list = node->next;
      /* recover chunk values slot through arena_index is not enough to
       * find the chunk; store values pointer recovery via search is
       * avoided by keeping slot valid flag update in node_free path. */
    } else {
      lists_chunk_t *c = a->chunks;
      if (!c || c->used == c->capacity) c = arena_new_chunk(a);
      if (!c) return LISTS_NULLPTR;
      node = &c->nodes[c->used];
      node->arena_index = (int)c->used;
      c->values[c->used] = value;
      c->valid[c->used] = 1;
      c->used++;
      node->value = value; node->freq = 0; node->reserved = 0;
      node->next = LISTS_NULLPTR;
      return node;
    }
    for (lists_chunk_t *c = a->chunks; c; c = c->next) {
      if (node >= c->nodes && node < c->nodes + c->capacity) {
        c->values[node->arena_index] = value;
        c->valid[node->arena_index] = 1;
        break;
      }
    }
    node->value = value; node->freq = 0; node->next = LISTS_NULLPTR;
    return node;
  }
  node = (lists_node_t *)malloc(sizeof(*node));
  if (!node) return LISTS_NULLPTR;
  node->value = value; node->freq = 0; node->arena_index = -1;
  node->reserved = 0; node->next = LISTS_NULLPTR;
  return node;
}
LISTS_MAYBE_UNUSED static void node_free(lists_t *list, lists_node_t *node) {
  if (list->arena) {
    /* mark slot invalid so SIMD arena scan stays correct */
    for (lists_chunk_t *c = list->arena->chunks; c; c = c->next) {
      if (node >= c->nodes && node < c->nodes + c->capacity) {
        c->valid[node->arena_index] = 0;
        break;
      }
    }
    node->next = list->arena->free_list;
    list->arena->free_list = node;
  } else {
    free(node);
  }
}

void lists_init(lists_t *list) {
  list->head = list->tail = LISTS_NULLPTR; list->size = 0;
  list->arena = LISTS_NULLPTR;
  atomic_init(&list->op_count, 0);
}
size_t lists_op_count(const lists_t *list) {
  return atomic_load((lists_atomic_size_t *)&list->op_count);
}
static void count_op(lists_t *list) { atomic_fetch_add(&list->op_count, 1); }
bool lists_init_arena(lists_t *list, size_t chunk_nodes) {
  lists_init(list);
  list->arena = (lists_arena_t *)calloc(1, sizeof(lists_arena_t));
  if (!list->arena) return false;
  list->arena->chunk_nodes = chunk_nodes ? chunk_nodes : 1024;
  return true;
}
void lists_clear(lists_t *list) {
  if (list->arena) {
    lists_chunk_t *c = list->arena->chunks;
    while (c) { lists_chunk_t *next = c->next; free(c); c = next; }
    free(list->arena);
  } else {
    lists_node_t *n = list->head;
    while (n) { lists_node_t *next = n->next; free(n); n = next; }
  }
  list->head = list->tail = LISTS_NULLPTR; list->size = 0;
  list->arena = LISTS_NULLPTR;
  atomic_store(&list->op_count, 0);
}
size_t lists_size(const lists_t *list) { return list->size; }
bool lists_empty(const lists_t *list) { return list->size == 0; }


bool lists_push_front(lists_t *list, int value) {
  lists_node_t *n = node_new(list, value);
  if (!n) return false;
  n->next = list->head; list->head = n;
  if (!list->tail) list->tail = n;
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
  lists_node_t *n = node_new(list, value);
  if (!n) return false;
  if (list->tail) list->tail->next = n; else list->head = n;
  list->tail = n; list->size++;
  count_op(list);
  return true;
}


bool lists_pop_front(lists_t *list, int *out) {
  if (!list->head) return false;
  lists_node_t *n = list->head;
  if (out) *out = n->value;
  list->head = n->next;
  if (!list->head) list->tail = LISTS_NULLPTR;
  list->size--;
  node_free(list, n);
  count_op(list);
  return true;
}


bool lists_remove(lists_t *list, int value) {
  lists_node_t *prev = LISTS_NULLPTR, *n = list->head;
  while (n) {
    LISTS_PREFETCH(n->next);
    if (n->value == value) {
      if (prev) prev->next = n->next; else list->head = n->next;
      if (list->tail == n) list->tail = prev;
      list->size--;
      node_free(list, n);
      count_op(list);
      return true;
    }
    prev = n; n = n->next;
  }
  return false;
}


lists_node_t *lists_find(lists_t *list, int value) {
  for (lists_node_t *n = list->head; n; n = n->next) {
    LISTS_PREFETCH(n->next);
    if (n->value == value) return n;
  }
  return LISTS_NULLPTR;
}


void lists_print(const lists_t *list, FILE *stream) {
  bool first = true;
  for (lists_node_t *n = list->head; n; n = n->next) {
    fprintf(stream, first ? "%d" : " %d", n->value);
    first = false;
  }
  fputc('\n', stream);
}


void lists_reverse(lists_t *list) {
  lists_node_t *prev = LISTS_NULLPTR, *n = list->head;
  list->tail = list->head;
  while (n) {
    LISTS_TYPEOF(n) next = n->next;
    LISTS_PREFETCH(next);
    n->next = prev; prev = n; n = next;
  }
  list->head = prev;
}


bool lists_has_cycle(const lists_t *list) {
  lists_node_t *slow = list->head, *fast = list->head;
  while (fast && fast->next) {
    slow = slow->next;
    fast = fast->next->next;
    if (slow == fast) return true;
  }
  return false;
}


bool lists_merge(lists_t *dst, lists_t *src) {
  if (dst->arena != src->arena) return false;
  if (!src->head) return true;
  if (dst->tail) dst->tail->next = src->head; else dst->head = src->head;
  dst->tail = src->tail;
  dst->size += src->size;
  src->head = src->tail = LISTS_NULLPTR; src->size = 0;
  return true;
}
/* Merge two sorted node chains; branchless-style selection, prefetched. */
LISTS_MAYBE_UNUSED static lists_node_t *merge_chains(lists_node_t *a, lists_node_t *b,
                                  lists_node_t **tail_out) {
  lists_node_t dummy; dummy.next = LISTS_NULLPTR;
  lists_node_t *tail = &dummy;
  while (a && b) {
    LISTS_PREFETCH(a->next); LISTS_PREFETCH(b->next);
    bool take_a = a->value <= b->value;
    lists_node_t *pick = take_a ? a : b;
    a = take_a ? a->next : a;
    b = take_a ? b : b->next;
    tail->next = pick; tail = pick;
  }
  tail->next = a ? a : b;
  while (tail->next) tail = tail->next;
  *tail_out = tail;
  return dummy.next;
}
LISTS_MAYBE_UNUSED static lists_node_t *split_run(lists_node_t *head, size_t width,
                               lists_node_t **rest) {
  if (!head) { *rest = LISTS_NULLPTR; return LISTS_NULLPTR; }
  lists_node_t *n = head;
  for (size_t i = 1; i < width && n->next; i++) n = n->next;
  *rest = n->next; n->next = LISTS_NULLPTR;
  return head;
}


void lists_sort_merge(lists_t *list) {
  if (list->size < 2) return;
  for (size_t width = 1; width < list->size; width *= 2) {
    lists_node_t *rest = list->head, *out_head = LISTS_NULLPTR;
    lists_node_t *out_tail = LISTS_NULLPTR;
    while (rest) {
      lists_node_t *r1, *r2, *next;
      lists_node_t *a = split_run(rest, width, &r1);
      lists_node_t *b = split_run(r1, width, &next);
      lists_node_t *mtail;
      lists_node_t *merged = merge_chains(a, b, &mtail);
      (void)r2;
      if (out_tail) out_tail->next = merged; else out_head = merged;
      out_tail = mtail;
      rest = next;
    }
    list->head = out_head; list->tail = out_tail;
  }
}


LISTS_MAYBE_UNUSED static lists_node_t *detect_run(lists_node_t *head, lists_node_t **rest) {
  if (!head || !head->next) { *rest = LISTS_NULLPTR; return head; }
  bool descending = head->next->value < head->value;
  lists_node_t *n = head->next;
  while (n->next && (descending ? n->next->value < n->value
                                : n->next->value >= n->value))
    n = n->next;
  *rest = n->next; n->next = LISTS_NULLPTR;
  if (descending) { /* reverse run in place */
    lists_node_t *prev = LISTS_NULLPTR, *cur = head;
    while (cur) { lists_node_t *nx = cur->next; cur->next = prev; prev = cur; cur = nx; }
    return prev;
  }
  return head;
}
void lists_sort_natural(lists_t *list) {
  if (list->size < 2) return;
  for (;;) {
    lists_node_t *rest = list->head, *out_head = LISTS_NULLPTR;
    lists_node_t *out_tail = LISTS_NULLPTR;
    size_t merges = 0;
    while (rest) {
      lists_node_t *r1 = LISTS_NULLPTR, *next = LISTS_NULLPTR;
      lists_node_t *a = detect_run(rest, &r1);
      lists_node_t *b = r1 ? detect_run(r1, &next) : LISTS_NULLPTR;
      if (!r1) next = LISTS_NULLPTR;
      lists_node_t *mtail = LISTS_NULLPTR;
      lists_node_t *merged = b ? merge_chains(a, b, &mtail) : a;
      if (!b) { mtail = merged; while (mtail->next) mtail = mtail->next; }
      else merges++;
      if (out_tail) out_tail->next = merged; else out_head = merged;
      out_tail = mtail;
      rest = next;
    }
    list->head = out_head; list->tail = out_tail;
    if (merges == 0) break;
  }
}


void lists_sort_radix(lists_t *list) {
  if (list->size < 2) return;
  for (int pass = 0; pass < 4; pass++) {
    lists_node_t *heads[256] = {0};
    lists_node_t *tails[256] = {0};
    lists_node_t *n = list->head;
    while (n) {
      lists_node_t *next = n->next;
      LISTS_PREFETCH(next);
      uint32_t key = ((uint32_t)n->value) ^ 0x80000000u;
      unsigned bucket = (key >> (pass * 8)) & 0xFFu;
      n->next = LISTS_NULLPTR;
      if (tails[bucket]) tails[bucket]->next = n; else heads[bucket] = n;
      tails[bucket] = n;
      n = next;
    }
    lists_node_t *head = LISTS_NULLPTR, *tail = LISTS_NULLPTR;
    for (int i = 0; i < 256; i++) {
      if (!heads[i]) continue;
      if (tail) tail->next = heads[i]; else head = heads[i];
      tail = tails[i];
    }
    list->head = head; list->tail = tail;
  }
}


void lists_sort_insertion(lists_t *list) {
  lists_node_t *sorted = LISTS_NULLPTR, *n = list->head;
  while (n) {
    lists_node_t *next = n->next;
    if (!sorted || n->value < sorted->value) {
      n->next = sorted; sorted = n;
    } else {
      lists_node_t *s = sorted;
      while (s->next && s->next->value <= n->value) s = s->next;
      n->next = s->next; s->next = n;
    }
    n = next;
  }
  list->head = sorted;
  list->tail = sorted;
  while (list->tail && list->tail->next) list->tail = list->tail->next;
}


typedef struct { lists_node_t *node; } heap_entry_t;
LISTS_MAYBE_UNUSED static void heap_sift_down(heap_entry_t *h, size_t n, size_t i) {
  for (;;) {
    size_t l = 2*i+1, r = 2*i+2, smallest = i;
    if (l < n && h[l].node->value < h[smallest].node->value) smallest = l;
    if (r < n && h[r].node->value < h[smallest].node->value) smallest = r;
    if (smallest == i) break;
    heap_entry_t tmp = h[i]; h[i] = h[smallest]; h[smallest] = tmp;
    i = smallest;
  }
}
bool lists_merge_k(lists_t *dst, lists_t *lists[], size_t k) {
  if (!dst || dst->head || k == 0) return false;
  for (size_t i = 0; i < k; i++)
    if (lists[i]->arena != dst->arena) return false;
  heap_entry_t *heap = (heap_entry_t *)malloc(k * sizeof(*heap));
  if (!heap) return false;
  size_t hn = 0;
  for (size_t i = 0; i < k; i++) {
    if (lists[i]->head) heap[hn++].node = lists[i]->head;
    dst->size += lists[i]->size;
    lists[i]->head = lists[i]->tail = LISTS_NULLPTR; lists[i]->size = 0;
  }
  for (size_t i = hn/2; i-- > 0;) heap_sift_down(heap, hn, i);
  lists_node_t dummy; dummy.next = LISTS_NULLPTR;
  lists_node_t *tail = &dummy;
  while (hn) {
    lists_node_t *pick = heap[0].node;
    LISTS_PREFETCH(pick->next);
    if (pick->next) { heap[0].node = pick->next; }
    else { heap[0] = heap[--hn]; }
    if (hn) heap_sift_down(heap, hn, 0);
    tail->next = pick; tail = pick;
  }
  tail->next = LISTS_NULLPTR;
  dst->head = dummy.next; dst->tail = dst->head ? tail : LISTS_NULLPTR;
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
  for (lists_chunk_t *c = list->arena->chunks; c; c = c->next)
    for (size_t i = 0; i < c->used; i++)
      if (c->valid[i] && c->values[i] == value) return true;
  return false;
}

bool lists_arena_contains(const lists_t *list, int value) {
  if (!list->arena) return false;
#ifdef LISTS_HAVE_SSE2_ASM
  for (lists_chunk_t *c = list->arena->chunks; c; c = c->next) {
    size_t i = 0;
    while (i < c->used) {
      lists_simd_t simd = lists_simd_level();
      long hit =
#ifdef LISTS_HAVE_AVX512_ASM
          simd == LISTS_SIMD_AVX512
              ? lists_arena_scan_avx512(c->values + i, c->used - i, value)
              :
#endif
          simd == LISTS_SIMD_AVX2
              ? lists_arena_scan_avx2(c->values + i, c->used - i, value)
              : lists_arena_scan_sse2(c->values + i, c->used - i, value);
      if (hit < 0) break;
      i += (size_t)hit;
      if (c->valid[i]) return true;
      i++; /* stale slot: resume after it */
    }
  }
  return false;
#else
  for (lists_chunk_t *c = list->arena->chunks; c; c = c->next) {
    size_t i = 0;
#ifdef LISTS_HAVE_AVX2
    __m256i needle = _mm256_set1_epi32(value);
    for (; i + 8 <= c->used; i += 8) {
      __m256i vals = _mm256_loadu_si256((const __m256i *)(c->values + i));
      __m256i eq = _mm256_cmpeq_epi32(vals, needle);
      unsigned mask = (unsigned)_mm256_movemask_epi8(eq);
      while (mask) {
        unsigned bit = (unsigned)__builtin_ctz(mask);
        if (c->valid[i + bit/4]) return true;
        mask &= mask - 1;
      }
    }
#endif
    for (; i < c->used; i++)
      if (c->valid[i] && c->values[i] == value) return true;
  }
  return false;
#endif
}

