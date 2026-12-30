/* Internal arena layout shared by lists.c, ai.c and threads.c.
 * Nodes live in one contiguous, growable arena block and link to each
 * other with 32-bit offsets (node indices), never with pointers, so
 * the chain survives arena reallocation. A parallel int values[]
 * array plus a valid[] bitmap mirror the nodes for the SIMD scan. */
#ifndef LISTS_INTERNAL_H
#define LISTS_INTERNAL_H
#include "lists.h"
struct lists_arena {
  lists_node_t *nodes;     /**< Contiguous node block, capacity entries. */
  int *values;             /**< Parallel values for the SIMD scan. */
  unsigned char *valid;    /**< 1 where the slot holds a live node. */
  size_t capacity;         /**< Allocated slots. */
  size_t used;             /**< Slots ever handed out (incl. free list). */
  size_t initial;          /**< Initial capacity requested by the user. */
  lists_offset_t free_head;/**< Free-list head offset or LISTS_NIL. */
};
/** Resolve an offset to a node pointer (null for LISTS_NIL). The
 *  pointer is only valid until the arena next grows. */
static inline lists_node_t *lists__node(const lists_t *list,
                                        lists_offset_t offset) {
  if (!list->arena || offset == LISTS_NIL ||
      offset >= list->arena->used)
    return LISTS_NULLPTR;
  return &list->arena->nodes[offset];
}
#endif
