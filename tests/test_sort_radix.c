#include "lists.h"
#include <assert.h>
#include <stdlib.h>

static unsigned rng=4242;
static int next_rand(void){ rng=rng*1664525u+1013904223u; return (int)rng; }
int main(void){
  lists_t a; assert(lists_init_arena(&a,1024));
  assert(lists_push_back(&a,-2147483647-1)); assert(lists_push_back(&a,2147483647));
  assert(lists_push_back(&a,0)); assert(lists_push_back(&a,-1));
  for(int i=0;i<50000;i++) assert(lists_push_back(&a,next_rand()));
  lists_sort_radix(&a);
  for(lists_node_t*n=lists_head(&a);n&&lists_next(&a,n);n=lists_next(&a,n)) assert(n->value<=lists_next(&a,n)->value);
  assert(lists_head(&a)->value==-2147483647-1);
  lists_clear(&a); return 0;
}
