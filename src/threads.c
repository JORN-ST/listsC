#include "lists_threads.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#if defined(_WIN32)
#include <windows.h>
typedef HANDLE lists_thread_t;
#else
#include <pthread.h>
#include <unistd.h>
typedef pthread_t lists_thread_t;
#endif
#if defined(_MSC_VER)
#include <stdatomic.h>
#else
#include <stdatomic.h>
#endif
typedef struct { lists_node_t **chunks; size_t n; atomic_size_t next; } job_t;
static lists_node_t *merge2(lists_node_t *a, lists_node_t *b){
  lists_node_t dummy={0}; lists_node_t *t=&dummy;
  while(a&&b){ if(a->value<=b->value){t->next=a;a=a->next;}else{t->next=b;b=b->next;} t=t->next; }
  t->next=a?a:b; return dummy.next;
}
static lists_node_t *msort(lists_node_t *h){
  if(!h||!h->next) return h;
  lists_node_t *slow=h,*fast=h->next;
  while(fast&&fast->next){slow=slow->next;fast=fast->next->next;}
  lists_node_t *r=slow->next; slow->next=NULL;
  return merge2(msort(h),msort(r));
}
static void run_job(job_t *j){
  for(;;){ size_t i=atomic_fetch_add(&j->next,1); if(i>=j->n) break;
    j->chunks[i]=msort(j->chunks[i]); }
}
#if defined(_WIN32)
static DWORD WINAPI worker(LPVOID p){ run_job((job_t*)p); return 0; }
#else
static void *worker(void *p){ run_job((job_t*)p); return NULL; }
#endif
unsigned lists_physical_cores(void){
#if defined(_WIN32)
  DWORD len=0; GetLogicalProcessorInformation(NULL,&len);
  SYSTEM_LOGICAL_PROCESSOR_INFORMATION *buf=malloc(len);
  if(buf && GetLogicalProcessorInformation(buf,&len)){
    unsigned n=0; size_t cnt=len/sizeof(*buf);
    for(size_t i=0;i<cnt;i++) if(buf[i].Relationship==RelationProcessorCore) n++;
    free(buf); if(n) return n;
  }
  free(buf);
  SYSTEM_INFO si; GetSystemInfo(&si);
  return si.dwNumberOfProcessors?si.dwNumberOfProcessors:1;
#else
  FILE *f=fopen("/proc/cpuinfo","r");
  if(f){ char line[256]; long phys=-1,core=-1; long seen[256][2]; size_t ns=0;
    while(fgets(line,sizeof line,f)){
      if(sscanf(line,"physical id : %ld",&phys)==1) continue;
      if(sscanf(line,"core id : %ld",&core)==1){
        int dup=0; for(size_t i=0;i<ns;i++) if(seen[i][0]==phys&&seen[i][1]==core) dup=1;
        if(!dup&&ns<256){seen[ns][0]=phys;seen[ns][1]=core;ns++;}
      }
    }
    fclose(f); if(ns) return (unsigned)ns;
  }
  long n=sysconf(_SC_NPROCESSORS_ONLN);
  return n>0?(unsigned)n:1;
#endif
}
void lists_sort_merge_parallel(lists_t *list, unsigned threads){
#if LISTS_ONE_THREAD_PER_CORE
  unsigned cap=lists_physical_cores(); /* one thread per physical core */
#else
#if defined(_WIN32)
  SYSTEM_INFO si; GetSystemInfo(&si); unsigned cap=si.dwNumberOfProcessors?si.dwNumberOfProcessors:1;
#else
  long on=sysconf(_SC_NPROCESSORS_ONLN); unsigned cap=on>0?(unsigned)on:1;
#endif
#endif
  if(threads==0||threads>cap) threads=cap;
  if(!list||!list->head||!list->head->next) return;
  if(threads<=1){ list->head=msort(list->head); }
  else{
    size_t nchunks=threads*4;
    lists_node_t **chunks=malloc(nchunks*sizeof(*chunks));
    if(!chunks){ list->head=msort(list->head); }
    else{
      size_t total=0; for(lists_node_t *c=list->head;c;c=c->next) total++;
      size_t per=(total+nchunks-1)/nchunks; size_t ci=0;
      lists_node_t *cur=list->head;
      while(cur&&ci<nchunks){ chunks[ci++]=cur; size_t k=1;
        while(cur->next&&k<per){cur=cur->next;k++;}
        lists_node_t *nx=cur->next; cur->next=NULL; cur=nx; }
      nchunks=ci;
      job_t job; job.chunks=chunks; job.n=nchunks; atomic_init(&job.next,0);
      lists_thread_t *th=malloc(threads*sizeof(*th)); unsigned started=0;
      if(th){
#if defined(_WIN32)
        for(unsigned i=0;i<threads;i++){ th[i]=CreateThread(NULL,0,worker,&job,0,NULL); if(th[i]) started++; }
        if(started) WaitForMultipleObjects(started,th,TRUE,INFINITE);
        for(unsigned i=0;i<started;i++) CloseHandle(th[i]);
#else
        for(unsigned i=0;i<threads;i++) if(pthread_create(&th[started],NULL,worker,&job)==0) started++;
        for(unsigned i=0;i<started;i++) pthread_join(th[i],NULL);
#endif
        free(th);
      }
      if(!started) run_job(&job);
      while(nchunks>1){ size_t w=0;
        for(size_t i=0;i<nchunks;i+=2)
          chunks[w++]=(i+1<nchunks)?merge2(chunks[i],chunks[i+1]):chunks[i];
        nchunks=w; }
      list->head=chunks[0]; free(chunks);
    }
  }
  list->tail=list->head;
  while(list->tail&&list->tail->next) list->tail=list->tail->next;
}
