/**
 * @file lists.h
 * @brief Fast singly linked list of ints: arena allocation, cache-friendly
 *        nodes, prefetching traversal and advanced list algorithms.
 *
 * C23 features are used where the compiler provides them (nullptr,
 * bool/true/false without <stdbool.h>, [[nodiscard]], typeof, constexpr,
 * _Static_assert, [[maybe_unused]]); every one of them has a C17 fallback,
 * so the library also builds with MSVC in C17 mode.
 */
#ifndef LISTS_H
#define LISTS_H
#include <stddef.h>
#include <stdio.h>
#if !defined(__STDC_VERSION__) || __STDC_VERSION__ < 202311L
#include <stdbool.h>
#define LISTS_NULLPTR NULL
#else
#define LISTS_NULLPTR nullptr
#endif
#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 202311L && !defined(_MSC_VER)
#define LISTS_NODISCARD [[nodiscard]]
#define LISTS_MAYBE_UNUSED [[maybe_unused]]
#define LISTS_TYPEOF(x) typeof(x)
#else
#define LISTS_NODISCARD
#define LISTS_MAYBE_UNUSED
#if defined(__GNUC__) || defined(__clang__)
#define LISTS_TYPEOF(x) __typeof__(x)
#else
#define LISTS_TYPEOF(x) void *
#endif
#endif
#ifdef __cplusplus
extern "C" {
#endif
/** @brief Library ABI version. */
#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 202311L && !defined(_MSC_VER)
static constexpr size_t lists_abi_version = 1;
#else
enum { lists_abi_version = 1 };
#endif
/** @brief One list node. 24 bytes: value, access frequency, arena slot. */
typedef struct lists_node {
  int value;                 /**< Stored value. */
  unsigned freq;             /**< Adaptive access counter (AI layer). */
  int arena_index;           /**< Slot inside arena chunk, -1 if malloc'd. */
  int reserved;              /**< Padding / future use. */
  struct lists_node *next;   /**< Next node or null. */
} lists_node_t;
_Static_assert(sizeof(lists_node_t) <= 32, "node must stay cache friendly");
typedef struct lists_arena lists_arena_t; /**< Opaque arena allocator. */
/** @brief List handle. Zero-initialise or call lists_init(). */
typedef struct lists {
  lists_node_t *head;  /**< First node. */
  lists_node_t *tail;  /**< Last node, kept for O(1) push_back. */
  size_t size;         /**< Number of nodes. */
  lists_arena_t *arena;/**< Optional arena, null for malloc nodes. */
} lists_t;

/** @brief Initialise an empty malloc-backed list. O(1). */
void lists_init(lists_t *list);
/** @brief Initialise with arena allocation (chunk_nodes per chunk, 0 = 1024).
 *  Nodes are allocated sequentially in chunks: cache friendly, bulk free.
 *  @return false on allocation failure. */
LISTS_NODISCARD bool lists_init_arena(lists_t *list, size_t chunk_nodes);
/** @brief Free all nodes (and the arena). List becomes empty. O(n) or O(chunks). */
void lists_clear(lists_t *list);
/** @brief Number of nodes. O(1). */
LISTS_NODISCARD size_t lists_size(const lists_t *list);
/** @brief True when empty. O(1). */
LISTS_NODISCARD bool lists_empty(const lists_t *list);


/** @brief Prepend value. O(1). @return false on allocation failure. */
LISTS_NODISCARD bool lists_push_front(lists_t *list, int value);


/** @brief Append value using the tail pointer. O(1). */
LISTS_NODISCARD bool lists_push_back(lists_t *list, int value);


/** @brief Remove head, store it in *out when out is non-null. O(1). */
LISTS_NODISCARD bool lists_pop_front(lists_t *list, int *out);


/** @brief Remove first node equal to value. O(n). @return true if removed. */
LISTS_NODISCARD bool lists_remove(lists_t *list, int value);


/** @brief Find first node equal to value, null when absent. O(n), prefetched. */
LISTS_NODISCARD lists_node_t *lists_find(lists_t *list, int value);


/** @brief Print values to stream as "1 2 3\n". O(n). */
void lists_print(const lists_t *list, FILE *stream);


/** @brief Reverse in place. O(n) time, O(1) memory. */
void lists_reverse(lists_t *list);


/** @brief Floyd tortoise-and-hare cycle detection. O(n) time, O(1) memory. */
LISTS_NODISCARD bool lists_has_cycle(const lists_t *list);


/** @brief Concatenate src onto dst in O(1); src becomes empty.
 *  Both lists must use the same allocator (both malloc or same arena). */
LISTS_NODISCARD bool lists_merge(lists_t *dst, lists_t *src);


/** @brief Bottom-up merge sort: O(n log n) time, O(1) extra memory, stable. */
void lists_sort_merge(lists_t *list);


/** @brief Natural (Timsort-like) sort: detects ascending/descending runs,
 *  reverses descending runs, merges run pairs. O(n) on sorted data,
 *  O(n log n) worst case, O(1) extra memory, stable for ascending runs. */
void lists_sort_natural(lists_t *list);


/** @brief LSD radix sort, base 256, 4 passes over signed ints.
 *  O(n) time, O(1) extra memory (256 bucket heads/tails), stable. */
void lists_sort_radix(lists_t *list);


/** @brief Insertion sort for tiny lists. O(n^2), O(1) memory, stable. */
void lists_sort_insertion(lists_t *list);


/** @brief Merge k sorted lists into dst (must be empty) with a binary
 *  min-heap: O(N log k) time, O(k) memory. Sources become empty.
 *  All lists must share the same allocator. */
LISTS_NODISCARD bool lists_merge_k(lists_t *dst, lists_t *lists[], size_t k);


/** @brief SIMD membership scan over arena values (AVX2 where available,
 *  scalar fallback). O(n) but vectorised and cache friendly; only valid
 *  for arena-backed lists. @return false for malloc-backed lists. */
LISTS_NODISCARD bool lists_arena_contains(const lists_t *list, int value);

#ifdef __cplusplus
}
#endif
#endif /* LISTS_H */
