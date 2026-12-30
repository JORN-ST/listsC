/**
 * @file lists_skip.h
 * @brief Skip list: binary-search-like O(log n) expected search on a
 *        sorted linked structure.
 */
#ifndef LISTS_SKIP_H
#define LISTS_SKIP_H
#include "lists.h"
#ifdef __cplusplus
extern "C" {
#endif
#define LISTS_SKIP_MAX_LEVEL 16
typedef struct lists_skip_node {
  int value;
  struct lists_skip_node *forward[LISTS_SKIP_MAX_LEVEL];
} lists_skip_node_t;
/** @brief Skip list handle. */
typedef struct lists_skip {
  lists_skip_node_t *head;
  int level;
  size_t size;
  unsigned rng;
} lists_skip_t;
/** @brief Initialise with RNG seed (0 = fixed default, deterministic). */
LISTS_NODISCARD bool lists_skip_init(lists_skip_t *skip, unsigned seed);
/** @brief Insert value, duplicates allowed. Expected O(log n). */
LISTS_NODISCARD bool lists_skip_insert(lists_skip_t *skip, int value);
/** @brief Binary-search-like membership test. Expected O(log n). */
LISTS_NODISCARD bool lists_skip_contains(const lists_skip_t *skip, int value);
/** @brief Remove one occurrence. Expected O(log n). */
LISTS_NODISCARD bool lists_skip_remove(lists_skip_t *skip, int value);
/** @brief Free all nodes. */
void lists_skip_clear(lists_skip_t *skip);
#ifdef __cplusplus
}
#endif
#endif
