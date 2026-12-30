#include "lists.h"
#if LISTS_ENABLE_AI
#include "lists_ai.h"
#endif
#include "lists_skip.h"
#include <stdio.h>
int main(void) {
  lists_t list;
  if (!lists_init_arena(&list, 1024)) return 1;
  int values[] = {5, 1, 4, 1, 3, 9, 2, 6};
  for (size_t i = 0; i < sizeof(values) / sizeof(values[0]); i++)
    if (!lists_push_back(&list, values[i])) return 1;
  printf("before: "); lists_print(&list, stdout);
#if LISTS_ENABLE_AI
  lists_sort_kind_t kind = lists_ai_sort(&list);
#else
  int kind = 0; lists_sort_merge(&list);
#endif
  printf("after adaptive sort (kind %d): ", (int)kind);
  lists_print(&list, stdout);
  lists_reverse(&list);
  printf("reversed: "); lists_print(&list, stdout);
  lists_skip_t skip;
  if (lists_skip_init(&skip, 42)) {
    for (int i = 0; i < 100; i++) lists_skip_insert(&skip, i * 2);
    printf("skip contains 50: %s\n",
           lists_skip_contains(&skip, 50) ? "yes" : "no");
    lists_skip_clear(&skip);
  }
  lists_clear(&list);
  return 0;
}
