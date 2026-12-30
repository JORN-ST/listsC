#include "lists.h"
#include <assert.h>
#include <stdlib.h>

int main(void){
  lists_t a; assert(lists_init_arena(&a,3));
  for(int i=0;i<1000;i++) assert(lists_push_back(&a,i));
  assert(lists_size(&a)==1000 && lists_head(&a)->value==0 && lists_tail(&a)->value==999);
  int expect=0;
  for(lists_node_t*n=lists_head(&a);n;n=lists_next(&a,n)) assert(n->value==expect++);
  lists_clear(&a); return 0;
}
