#include "lists.h"
#include <assert.h>
#include <stdlib.h>

int main(void){
  lists_t l; lists_init(&l); int v=0;
  assert(!lists_pop_front(&l,&v));
  assert(lists_push_back(&l,10)); assert(lists_push_back(&l,20));
  assert(lists_pop_front(&l,&v) && v==10);
  assert(lists_pop_front(&l,LISTS_NULLPTR));
  assert(lists_empty(&l) && l.tail==LISTS_NULLPTR);
  lists_clear(&l); return 0;
}
