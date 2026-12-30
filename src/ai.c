#include "lists_ai.h"
#include <math.h>
#include <stdlib.h>
void lists_ai_init(lists_ai_t *ai) {
  ai->accesses = ai->hits = ai->total_steps = 0;
  ai->decay = 0.99;
}
lists_node_t *lists_ai_access(lists_ai_t *ai, lists_t *list, int value) {
  ai->accesses++;
  lists_node_t *prev = LISTS_NULLPTR, *n = list->head;
  unsigned long long steps = 0;
  while (n) {
    steps++;
    if (n->value == value) {
      ai->hits++; ai->total_steps += steps;
      n->freq++;
      /* move-to-front when learned frequency says it is hot, or the
       * walk was long enough that promotion pays off immediately */
      if (prev && (n->freq >= 2 || steps > 8)) {
        prev->next = n->next;
        if (list->tail == n) list->tail = prev;
        n->next = list->head;
        list->head = n;
      }
      return n;
    }
    prev = n; n = n->next;
  }
  ai->total_steps += steps;
  return LISTS_NULLPTR;
}
bool lists_ai_predict_hot(const lists_ai_t *ai, const lists_t *list,
                          int value) {
  (void)ai;
  if (!list->size) return false;
  unsigned long long total_freq = 0;
  lists_node_t *found = LISTS_NULLPTR;
  for (lists_node_t *n = list->head; n; n = n->next) {
    total_freq += n->freq;
    if (n->value == value) found = n;
  }
  if (!found || !total_freq) return false;
  double avg = (double)total_freq / (double)list->size;
  return (double)found->freq > avg;
}
lists_sort_kind_t lists_ai_choose_sort(const lists_t *list) {
  size_t n = list->size;
  if (n < 48) return LISTS_SORT_INSERTION;
  /* sample distribution features */
  size_t sampled = 0, descents = 0, runs = 1;
  int mn = 0, mx = 0, prev = 0;
  bool first = true;
  for (lists_node_t *node = list->head; node && sampled < 4096;
       node = node->next, sampled++) {
    if (first) { mn = mx = prev = node->value; first = false; continue; }
    if (node->value < prev) { descents++; runs++; }
    if (node->value < mn) mn = node->value;
    if (node->value > mx) mx = node->value;
    prev = node->value;
  }
  double descent_ratio = sampled ? (double)descents / (double)sampled : 0.0;
  double range = (double)mx - (double)mn;
  /* lightweight feature model (decision scores, tuned on benchmarks) */
  if (descent_ratio < 0.02 || descent_ratio > 0.98) return LISTS_SORT_NATURAL;
  if (runs * 16 < sampled) return LISTS_SORT_NATURAL;
  if (n >= 4096 && range < (double)n * 64.0) return LISTS_SORT_RADIX;
  if (n >= 65536) return LISTS_SORT_RADIX;
  return LISTS_SORT_MERGE;
}
lists_sort_kind_t lists_ai_sort(lists_t *list) {
  lists_sort_kind_t kind = lists_ai_choose_sort(list);
  switch (kind) {
    case LISTS_SORT_INSERTION: lists_sort_insertion(list); break;
    case LISTS_SORT_NATURAL: lists_sort_natural(list); break;
    case LISTS_SORT_RADIX: lists_sort_radix(list); break;
    case LISTS_SORT_MERGE: default: lists_sort_merge(list); break;
  }
  return kind;
}
#ifndef LISTS_HAVE_ONNX
bool lists_ai_onnx_choose(const char *model_path, const float features[4],
                          lists_sort_kind_t *out) {
  (void)model_path; (void)features; (void)out;
  return false; /* lightweight C fallback is used by callers */
}
#endif
