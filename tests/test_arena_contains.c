#include "lists.h"
#include <assert.h>
#include <stdlib.h>

int main(void){
  lists_t a; assert(lists_init_arena(&a,16));
  for(int i=0;i<1000;i++) assert(lists_push_back(&a,i*3));
  assert(lists_arena_contains(&a,999));
  assert(!lists_arena_contains(&a,1000));
  assert(lists_remove(&a,999));
  assert(!lists_arena_contains(&a,999));
  lists_t m; lists_init(&m); assert(lists_push_back(&m,1));
  assert(!lists_arena_contains(&m,1));
  lists_clear(&a); lists_clear(&m); return 0;
}
