#include "lists.h"
#include <assert.h>
#include <stdlib.h>

int main(void){
  lists_t l; lists_init(&l);
  for(int i=0;i<100;i++) assert(lists_push_back(&l,i*2));
  assert(lists_find(&l,50) && lists_find(&l,50)->value==50);
  assert(!lists_find(&l,51));
  lists_clear(&l); return 0;
}
