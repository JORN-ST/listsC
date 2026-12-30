#include "lists.h"
#include <assert.h>
#include <stdlib.h>

int main(void){
  lists_t l; lists_init(&l);
  for(int i=0;i<10;i++) assert(lists_push_back(&l,i));
  assert(!lists_has_cycle(&l));
  l.tail->next = l.head->next; /* create cycle */
  assert(lists_has_cycle(&l));
  l.tail->next = LISTS_NULLPTR; /* break before clear */
  lists_clear(&l); return 0;
}
