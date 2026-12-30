#include "lists.h"
#include <assert.h>
#include <stdlib.h>

int main(void){
  lists_t l; lists_init(&l);
  for(int i=0;i<10;i++) assert(lists_push_back(&l,i));
  assert(!lists_has_cycle(&l));
  lists_tail(&l)->next = lists_head(&l)->next; /* create cycle */
  assert(lists_has_cycle(&l));
  lists_tail(&l)->next = LISTS_NIL; /* break before clear */
  lists_clear(&l); return 0;
}
