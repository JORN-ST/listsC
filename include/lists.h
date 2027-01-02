/**
 * @file lists.h
 * @brief Fast singly linked list of ints: arena allocation, cache-friendly
 *        nodes, prefetching traversal and advanced list algorithms.
 *
 * C17 is the baseline (also for MSVC). C23 features are used only when
 * the compiler provides them (nullptr, bool/true/false without
 * <stdbool.h>, [[nodiscard]], typeof, constexpr, [[maybe_unused]]);
 * every one of them has a C17 fallback.
 */
#ifndef LISTS_H
#define LISTS_H
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#ifndef __cplusplus
#include <stdatomic.h>
#endif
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
#ifdef __cplusplus
#define LISTS_ALIGNAS(x) alignas(x)
#define LISTS_ALIGNOF(x) alignof(x)
typedef size_t lists_atomic_size_t;
#else
#define LISTS_ALIGNAS(x) _Alignas(x)
#define LISTS_ALIGNOF(x) _Alignof(x)
/** @brief Atomic counter type (C11/C17 <stdatomic.h>). */
typedef _Atomic size_t lists_atomic_size_t;
#endif
/** @brief 32-bit offset of a node inside the arena (node index, not a
 *  byte offset). LISTS_NIL terminates a chain. Offsets stay valid when
 *  the arena grows and reallocates, unlike raw node pointers. */
typedef uint32_t lists_offset_t;
/** @brief Null offset: end of chain / empty list. */
#define LISTS_NIL UINT32_MAX
/** @brief One list node. 16 bytes, 16-byte aligned (_Alignas, C11/C17):
 *  value, access frequency and 32-bit arena offsets instead of a
 *  64-bit next pointer, so twice as many nodes fit in a cache line. */
typedef struct lists_node {
  LISTS_ALIGNAS(16) int value;   /**< Stored value. */
  unsigned freq;                 /**< Adaptive access counter (AI layer). */
  lists_offset_t next;           /**< Next node offset or LISTS_NIL. */
  lists_offset_t arena_index;    /**< Own slot inside the arena. */
} lists_node_t;
#ifdef __cplusplus
static_assert(sizeof(lists_node_t) == 16, "offset node must stay 16 bytes");
static_assert(LISTS_ALIGNOF(lists_node_t) == 16, "node must stay 16-byte aligned");
#else
_Static_assert(sizeof(lists_node_t) == 16, "offset node must stay 16 bytes");
_Static_assert(LISTS_ALIGNOF(lists_node_t) == 16, "node must stay 16-byte aligned");
#endif
typedef struct lists_arena lists_arena_t; /**< Opaque arena allocator. */
/** @brief List handle. Zero-initialise or call lists_init().
 *  head/tail are 32-bit arena offsets; resolve them with lists_head(),
 *  lists_tail() and lists_next() instead of dereferencing offsets. */
typedef struct lists {
  lists_offset_t head; /**< First node offset or LISTS_NIL. */
  lists_offset_t tail; /**< Last node offset, kept for O(1) push_back. */
  size_t size;         /**< Number of nodes. */
  lists_arena_t *arena;/**< Arena owning every node (created lazily). */
  lists_atomic_size_t op_count; /**< Atomic mutating-operation counter. */
} lists_t;

/** @brief Node at an arena offset, or null for LISTS_NIL/out of range.
 *  The pointer is invalidated by the next push that grows the arena;
 *  the offset itself stays valid. */
LISTS_NODISCARD lists_node_t *lists_node_at(const lists_t *list,
                                            lists_offset_t offset);
/** @brief First node or null when empty. */
LISTS_NODISCARD lists_node_t *lists_head(const lists_t *list);
/** @brief Last node or null when empty. */
LISTS_NODISCARD lists_node_t *lists_tail(const lists_t *list);
/** @brief Node after @p node or null at the end of the chain. */
LISTS_NODISCARD lists_node_t *lists_next(const lists_t *list,
                                         const lists_node_t *node);

/** @brief Initialise an empty list. Nodes live in an arena created
 *  lazily on the first push, linked by 32-bit offsets. O(1). */
void lists_init(lists_t *list);
/** @brief Initialise with a pre-sized arena (initial capacity in nodes,
 *  0 = 65536; the arena grows in blocks of at least 65536 nodes,
 *  doubling beyond that). Nodes are allocated
 *  sequentially in one contiguous block: cache friendly, bulk free.
 *  @return false on allocation failure. */
LISTS_NODISCARD bool lists_init_arena(lists_t *list, size_t chunk_nodes);
/** @brief Free all nodes (and the arena). List becomes empty. O(1). */
void lists_clear(lists_t *list);
/** @brief Number of nodes. O(1). */
LISTS_NODISCARD size_t lists_size(const lists_t *list);
/** @brief True when empty. O(1). */
LISTS_NODISCARD bool lists_empty(const lists_t *list);
/** @brief Mutating operations so far, read atomically (C17 atomics). */
LISTS_NODISCARD size_t lists_op_count(const lists_t *list);


/** @brief Prepend value. O(1). @return false on allocation failure. */
LISTS_NODISCARD bool lists_push_front(lists_t *list, int value);


/** @brief Prepend a long value (cast to int). O(1). */
LISTS_NODISCARD bool lists_push_front_long(lists_t *list, long value);
/** @brief Prepend an unsigned value (cast to int). O(1). */
LISTS_NODISCARD bool lists_push_front_unsigned(lists_t *list, unsigned value);
#ifndef __cplusplus
/** @brief Type-generic prepend via C11/C17 _Generic: dispatches int,
 *  long and unsigned int to the matching push_front function. */
#define lists_push_front_generic(list, value)                                  \
  _Generic((value), int: lists_push_front, long: lists_push_front_long,        \
           unsigned int: lists_push_front_unsigned,                            \
           default: lists_push_front)((list), (value))
#endif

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


/** @brief Concatenate src onto dst; src becomes empty. O(1) when both
 *  lists share one arena, otherwise values are copied into dst's arena
 *  in O(n). @return false on self-merge or allocation failure (src unchanged). */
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
 *  Use distinct lists. On allocation failure all list contents are preserved.
 *  Reacquire node pointers after the call, even on failure. */
LISTS_NODISCARD bool lists_merge_k(lists_t *dst, lists_t *lists[], size_t k);


/** @brief Membership scan over arena values. Uses the hand-written SSE2
 *  assembly kernel (x86-64, LISTS_ENABLE_SSE2_ASM) where built, else
 *  AVX2 intrinsics, else scalar C. O(n) but vectorised and cache
 *  friendly. Every list is arena-backed, so this always applies. */
LISTS_NODISCARD bool lists_arena_contains(const lists_t *list, int value);

/** @brief Scalar C reference for lists_arena_contains() (benchmark
 *  baseline and portable fallback). Same contract. */
LISTS_NODISCARD bool lists_arena_contains_scalar(const lists_t *list,
                                                 int value);
#ifdef LISTS_HAVE_SSE2_ASM
/** @brief SSE2 assembly scan kernel (src/arena_scan_sse2.S): index of
 *  the first element equal to @p needle in @p values[0..n), or -1.
 *  16 ints/iteration, prefetchnta ahead, no out-of-bounds reads. */
long lists_arena_scan_sse2(const int *values, size_t n, int needle);
/** @brief AVX2 assembly scan kernel, same contract as the SSE2 kernel.
 *  Call only when lists_simd_level() reports LISTS_SIMD_AVX2. */
long lists_arena_scan_avx2(const int *values, size_t n, int needle);
#ifdef LISTS_HAVE_AVX512_ASM
/** @brief Optional AVX-512 assembly scan kernel (LISTS_ENABLE_AVX512_ASM,
 *  off by default), same contract. Call only at LISTS_SIMD_AVX512. */
long lists_arena_scan_avx512(const int *values, size_t n, int needle);
#endif
#endif
/** @brief Runtime SIMD level detected via CPUID (+OSXSAVE/XCR0 for AVX2). */
typedef enum {
  LISTS_SIMD_NONE = 0, /**< No usable SIMD: scalar C path. */
  LISTS_SIMD_SSE2 = 1, /**< SSE2 assembly kernel dispatched. */
  LISTS_SIMD_AVX2 = 2, /**< AVX2 assembly kernel dispatched. */
  LISTS_SIMD_AVX512 = 3 /**< Optional AVX-512 assembly kernel dispatched. */
} lists_simd_t;
/** @brief Detect (once, cached) and return the SIMD dispatch level.
 *  When SIMD is detected the arena scan uses the assembly kernels
 *  instead of native C. */
lists_simd_t lists_simd_level(void);

#ifdef __cplusplus
}
#endif
#endif /* LISTS_H */
