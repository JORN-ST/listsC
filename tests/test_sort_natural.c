#include "lists.h"
#include <assert.h>
#include <stdlib.h>

static unsigned rng=999;
static int next_rand(void){ rng=rng*1664525u+1013904223u; return (int)(rng>>8)%100000; }
int main(void){
  lists_t a; assert(lists_init_arena(&a,512));
  for(int i=0;i<20000;i++) assert(lists_push_back(&a,next_rand()));
  lists_sort_natural(&a);
  for(lists_node_t*n=lists_head(&a);n&&lists_next(&a,n);n=lists_next(&a,n)) assert(n->value<=lists_next(&a,n)->value);
  lists_clear(&a);
  lists_t d; lists_init(&d);
  for(int i=100;i>0;i--) assert(lists_push_back(&d,i));
  lists_sort_natural(&d);
  assert(lists_head(&d)->value==1 && lists_tail(&d)->value==100);
  lists_clear(&d); return 0;
}
