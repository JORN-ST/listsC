#include "lists_skip.h"
#include <stdlib.h>
#include <string.h>
static unsigned rng_next(lists_skip_t *s) {
  unsigned x = s->rng ? s->rng : 0x9E3779B9u;
  x ^= x << 13; x ^= x >> 17; x ^= x << 5;
  s->rng = x; return x;
}
static int random_level(lists_skip_t *s) {
  int level = 1;
  while (level < LISTS_SKIP_MAX_LEVEL && (rng_next(s) & 3u) == 0) level++;
  return level;
}
bool lists_skip_init(lists_skip_t *skip, unsigned seed) {
  skip->head = (lists_skip_node_t *)calloc(1, sizeof(lists_skip_node_t));
  if (!skip->head) return false;
  skip->level = 1; skip->size = 0; skip->rng = seed ? seed : 0x1234567u;
  return true;
}
bool lists_skip_insert(lists_skip_t *skip, int value) {
  lists_skip_node_t *update[LISTS_SKIP_MAX_LEVEL];
  lists_skip_node_t *n = skip->head;
  for (int i = skip->level - 1; i >= 0; i--) {
    while (n->forward[i] && n->forward[i]->value < value) n = n->forward[i];
    update[i] = n;
  }
  int level = random_level(skip);
  if (level > skip->level) {
    for (int i = skip->level; i < level; i++) update[i] = skip->head;
    skip->level = level;
  }
  lists_skip_node_t *node =
      (lists_skip_node_t *)calloc(1, sizeof(lists_skip_node_t));
  if (!node) return false;
  node->value = value;
  for (int i = 0; i < level; i++) {
    node->forward[i] = update[i]->forward[i];
    update[i]->forward[i] = node;
  }
  skip->size++;
  return true;
}
bool lists_skip_contains(const lists_skip_t *skip, int value) {
  lists_skip_node_t *n = skip->head;
  for (int i = skip->level - 1; i >= 0; i--)
    while (n->forward[i] && n->forward[i]->value < value) n = n->forward[i];
  n = n->forward[0];
  return n && n->value == value;
}
bool lists_skip_remove(lists_skip_t *skip, int value) {
  lists_skip_node_t *update[LISTS_SKIP_MAX_LEVEL];
  lists_skip_node_t *n = skip->head;
  for (int i = skip->level - 1; i >= 0; i--) {
    while (n->forward[i] && n->forward[i]->value < value) n = n->forward[i];
    update[i] = n;
  }
  n = n->forward[0];
  if (!n || n->value != value) return false;
  for (int i = 0; i < skip->level; i++) {
    if (update[i]->forward[i] != n) break;
    update[i]->forward[i] = n->forward[i];
  }
  free(n); skip->size--;
  while (skip->level > 1 && !skip->head->forward[skip->level - 1])
    skip->level--;
  return true;
}
void lists_skip_clear(lists_skip_t *skip) {
  lists_skip_node_t *n = skip->head;
  while (n) { lists_skip_node_t *next = n->forward[0]; free(n); n = next; }
  skip->head = LISTS_NULLPTR; skip->level = 1; skip->size = 0;
}
