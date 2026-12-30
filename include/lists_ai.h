/**
 * @file lists_ai.h
 * @brief Adaptive ("AI") layer: self-organising access with frequency
 *        learning, access prediction and data-driven sort selection.
 *
 * The built-in model is a lightweight C model (exponentially decayed
 * frequency scores + a feature-based sort chooser). An optional ONNX
 * Runtime backend can replace the sort-choice model when built with
 * -DLISTS_WITH_ONNX=ON and a model file is supplied; without it the
 * lightweight C model is used as fallback.
 */
#ifndef LISTS_AI_H
#define LISTS_AI_H
#include "lists.h"
#ifdef __cplusplus
extern "C" {
#endif
/** @brief Sort algorithms the adaptive layer can choose. */
typedef enum {
  LISTS_SORT_INSERTION = 0,
  LISTS_SORT_MERGE,
  LISTS_SORT_NATURAL,
  LISTS_SORT_RADIX
} lists_sort_kind_t;
/** @brief Learned access statistics. */
typedef struct lists_ai {
  unsigned long long accesses;
  unsigned long long hits;
  unsigned long long total_steps;
  double decay; /**< Frequency decay factor in (0,1], default 0.99. */
} lists_ai_t;
/** @brief Initialise adaptive statistics. */
void lists_ai_init(lists_ai_t *ai);
/** @brief Adaptive access: find value, learn its frequency, and apply
 *  move-to-front when the learned score predicts re-access.
 *  @return node or null; steps taken are accumulated in ai. */
lists_node_t *lists_ai_access(lists_ai_t *ai, lists_t *list, int value);
/** @brief Predict whether value will be accessed again soon, from its
 *  learned frequency relative to the list average. */
LISTS_NODISCARD bool lists_ai_predict_hot(const lists_ai_t *ai,
                                          const lists_t *list, int value);
/** @brief Choose a sort algorithm from data distribution features:
 *  size, run structure, value range (sampled). */
LISTS_NODISCARD lists_sort_kind_t lists_ai_choose_sort(const lists_t *list);
/** @brief Sort with the adaptively chosen algorithm; returns the choice. */
lists_sort_kind_t lists_ai_sort(lists_t *list);
/** @brief Optional ONNX Runtime sort-choice model. Returns false when the
 *  backend is not compiled in or the model cannot be loaded, in which
 *  case callers fall back to lists_ai_choose_sort(). Features are
 *  [log2(size), descent_ratio, log2(range+1), run_ratio]. */
LISTS_NODISCARD bool lists_ai_onnx_choose(const char *model_path,
                                          const float features[4],
                                          lists_sort_kind_t *out);
#ifdef __cplusplus
}
#endif
#endif
