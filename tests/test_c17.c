#include "lists.h"
#include <assert.h>
#include <stddef.h>
#include <stdint.h>
_Static_assert(_Alignof(lists_node_t) == 16, "node alignment");
_Static_assert(sizeof(lists_node_t) == 16, "offset node size");
int main(void) {
  lists_t list;
  lists_init(&list);
  assert(lists_op_count(&list) == 0);
  assert(lists_push_front_generic(&list, 3));            /* int */
  assert(lists_push_front_generic(&list, 2L));           /* long */
  assert(lists_push_front_generic(&list, 1U));           /* unsigned */
  assert(lists_size(&list) == 3);
  assert(lists_head(&list)->value == 1 && lists_next(&list, lists_head(&list))->value == 2 &&
         lists_tail(&list)->value == 3);
  assert(lists_op_count(&list) == 3);
  int out = 0;
  assert(lists_pop_front(&list, &out) && out == 1);
  assert(lists_op_count(&list) == 4);
  assert(((uintptr_t)(void *)lists_head(&list) % 16) == 0 || list.arena);
  lists_clear(&list);
  assert(lists_op_count(&list) == 0);
  /* arena nodes are 16-byte aligned too */
  assert(lists_init_arena(&list, 64));
  for (int i = 0; i < 100; i++) assert(lists_push_back(&list, i));
  for (lists_node_t *n = lists_head(&list); n; n = lists_next(&list, n))
    assert(((uintptr_t)(void *)n % _Alignof(lists_node_t)) == 0);
  assert(lists_op_count(&list) == 100);
  lists_clear(&list);
  return 0;
}
