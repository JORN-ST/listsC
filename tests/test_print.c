#include "lists.h"
#include <assert.h>
#include <stdlib.h>

#include <string.h>
int main(void){
  lists_t l; lists_init(&l);
  assert(lists_push_back(&l,1)); assert(lists_push_back(&l,2));
  assert(lists_push_back(&l,3));
  FILE *f=tmpfile(); assert(f);
  lists_print(&l,f); rewind(f);
  char buf[32]={0}; assert(fgets(buf,sizeof buf,f));
  assert(strcmp(buf,"1 2 3\n")==0);
  fclose(f); lists_clear(&l); return 0;
}
