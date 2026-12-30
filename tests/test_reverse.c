#include "lists.h"
#include <assert.h>
#include <stdlib.h>

int main(void){
  lists_t l; lists_init(&l); lists_reverse(&l);
  for(int i=0;i<5;i++) assert(lists_push_back(&l,i));
  lists_reverse(&l);
  int expect=4;
  for(lists_node_t*n=lists_head(&l);n;n=lists_next(&l,n)) assert(n->value==expect--);
  assert(lists_tail(&l)->value==0);
  lists_clear(&l); return 0;
}
