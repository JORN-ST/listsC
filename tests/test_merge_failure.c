#include <assert.h>
#include <stdlib.h>

/* Exercise each allocation in arena growth without changing the library ABI. */
static int fail_at;
static void *test_realloc(void *ptr, size_t bytes) {
  if (fail_at > 0 && --fail_at == 0) return NULL;
  return realloc(ptr, bytes);
}
#define realloc test_realloc
#include "../src/lists.c"
#undef realloc

int main(void) {
  for (int step = 1; step <= 3; ++step) {
    lists_t a, b, out;
    lists_t *inputs[] = {&a, &b};
    assert(lists_init_arena(&a, 1));
    assert(lists_init_arena(&b, 1));
    lists_init(&out);
    assert(lists_push_back(&a, 4));
    assert(lists_push_back(&b, 2));
    fail_at = step;
    assert(!lists_merge_k(&out, inputs, 2));
    assert(fail_at == 0 && !out.arena && !out.size);
    assert(out.head == LISTS_NIL && out.tail == LISTS_NIL);
    for (int i = 0; i < 2; ++i) {
      lists_t *l = inputs[i];
      assert(l->size == 1 && lists_head(l) == lists_tail(l));
      assert(lists_head(l)->value == (i ? 2 : 4));
      assert(!lists_next(l, lists_head(l)));
    }
    assert(lists_merge_k(&out, inputs, 2));
    assert(out.size == 2 && lists_head(&out)->value == 2);
    assert(lists_next(&out, lists_head(&out)) == lists_tail(&out));
    assert(lists_tail(&out)->value == 4 && !lists_next(&out, lists_tail(&out)));
    lists_clear(&a);
    lists_clear(&b);
    lists_clear(&out);
  }
  return 0;
}
