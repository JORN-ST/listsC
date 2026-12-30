#include "lists.h"
#include <assert.h>
#include <stdlib.h>

static unsigned rng=12345;
static int next_rand(void){ rng=rng*1664525u+1013904223u; return (int)(rng>>8)%200001-100000; }
int main(void){
  lists_t a; assert(lists_init_arena(&a,1024));
  for(int i=0;i<50000;i++) assert(lists_push_back(&a,next_rand()));
  lists_sort_merge(&a);
  assert(lists_size(&a)==50000);
  for(lists_node_t*n=lists_head(&a);n&&lists_next(&a,n);n=lists_next(&a,n)) assert(n->value<=lists_next(&a,n)->value);
  lists_clear(&a);
  lists_t e; lists_init(&e); lists_sort_merge(&e); lists_clear(&e);
  return 0;
}
