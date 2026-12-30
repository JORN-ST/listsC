#include "lists.h"
#include <assert.h>
#include <stdlib.h>

int main(void){
  lists_t l; lists_init(&l);
  assert(lists_push_front(&l,2)); assert(lists_push_front(&l,1));
  assert(lists_size(&l)==2 && lists_head(&l)->value==1 && lists_tail(&l)->value==2);
  lists_clear(&l);
  lists_t a; assert(lists_init_arena(&a,2));
  for(int i=0;i<100;i++) assert(lists_push_front(&a,i));
  assert(lists_size(&a)==100 && lists_head(&a)->value==99);
  lists_clear(&a); return 0;
}
