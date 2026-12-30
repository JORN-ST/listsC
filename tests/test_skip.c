#include "lists.h"
#include <assert.h>
#include <stdlib.h>

#include "lists_skip.h"
int main(void){
  lists_skip_t s; assert(lists_skip_init(&s,42));
  for(int i=0;i<10000;i++) assert(lists_skip_insert(&s,(i*37)%10000));
  for(int i=0;i<10000;i++) assert(lists_skip_contains(&s,i));
  assert(!lists_skip_contains(&s,10001));
  assert(lists_skip_remove(&s,5000));
  assert(!lists_skip_contains(&s,5000));
  assert(!lists_skip_remove(&s,5000));
  lists_skip_clear(&s); return 0;
}
