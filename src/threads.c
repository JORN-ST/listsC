#include "lists_threads.h"
#include "lists_internal.h"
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
typedef struct { lists_node_t *nodes; lists_offset_t *chunks; size_t n; atomic_size_t next, finished; } job_t;
static lists_offset_t merge2(lists_node_t *nodes, lists_offset_t a, lists_offset_t b){
  lists_offset_t head=LISTS_NIL, tail=LISTS_NIL;
  while(a!=LISTS_NIL&&b!=LISTS_NIL){
    lists_offset_t pick;
    if(nodes[a].value<=nodes[b].value){pick=a;a=nodes[a].next;}
    else{pick=b;b=nodes[b].next;}
    if(tail!=LISTS_NIL)nodes[tail].next=pick;else head=pick;
    tail=pick;
  }
  lists_offset_t rest=a!=LISTS_NIL?a:b;
  if(tail!=LISTS_NIL)nodes[tail].next=rest;else head=rest;
  return head;
}
static lists_offset_t msort(lists_node_t *nodes, lists_offset_t h){
  if(h==LISTS_NIL||nodes[h].next==LISTS_NIL) return h;
  lists_offset_t slow=h,fast=nodes[h].next;
  while(fast!=LISTS_NIL&&nodes[fast].next!=LISTS_NIL){
    slow=nodes[slow].next;fast=nodes[nodes[fast].next].next;}
  lists_offset_t r=nodes[slow].next; nodes[slow].next=LISTS_NIL;
  return merge2(nodes,msort(nodes,h),msort(nodes,r));
}
static void run_job(job_t *j){
  for(;;){ size_t i=atomic_fetch_add(&j->next,1); if(i>=j->n) break;
    j->chunks[i]=msort(j->nodes,j->chunks[i]); }
}
#if defined(_WIN32)
static DWORD WINAPI worker(LPVOID p){
  job_t *job = p;
  run_job(job);
  atomic_fetch_add(&job->finished, 1);
  return 0; }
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
    if(n){ free(buf); return n; }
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
  if(!list||list->size<2) return;
  lists_node_t *nodes=list->arena->nodes;
  if(threads<=1){ list->head=msort(nodes,list->head); }
  else{
    size_t nchunks=threads*4;
    lists_offset_t *chunks=malloc(nchunks*sizeof(*chunks));
    if(!chunks){ list->head=msort(nodes,list->head); }
    else{
      size_t per=(list->size+nchunks-1)/nchunks; size_t ci=0;
      lists_offset_t cur=list->head;
      while(cur!=LISTS_NIL&&ci<nchunks){ chunks[ci++]=cur; size_t k=1;
        while(nodes[cur].next!=LISTS_NIL&&k<per){cur=nodes[cur].next;k++;}
        lists_offset_t nx=nodes[cur].next; nodes[cur].next=LISTS_NIL; cur=nx; }
      nchunks=ci;
      job_t job; job.nodes=nodes; job.chunks=chunks; job.n=nchunks;
      atomic_init(&job.next,0);
      lists_thread_t *th=malloc(threads*sizeof(*th)); unsigned started=0;
      if(th){
#if defined(_WIN32)
        atomic_init(&job.finished, 0);
        for(unsigned i=0;i<threads;i++){
          HANDLE handle=CreateThread(NULL,0,worker,&job,0,NULL);
          if(handle) th[started++]=handle;
        }
        for(unsigned i=0;i<started;i++){
          if(WaitForSingleObject(th[i],INFINITE)!=WAIT_OBJECT_0){
            /* Even on wait failure the job must outlive every worker. */
            while(atomic_load(&job.finished)<started) Sleep(1);
          }
          CloseHandle(th[i]);
        }
#else
        for(unsigned i=0;i<threads;i++) if(pthread_create(&th[started],NULL,worker,&job)==0) started++;
        for(unsigned i=0;i<started;i++) pthread_join(th[i],NULL);
#endif
        free(th);
      }
      if(!started) run_job(&job);
      while(nchunks>1){ size_t w=0;
        for(size_t i=0;i<nchunks;i+=2)
          chunks[w++]=(i+1<nchunks)?merge2(nodes,chunks[i],chunks[i+1]):chunks[i];
        nchunks=w; }
      list->head=chunks[0]; free(chunks);
    }
  }
  list->tail=list->head;
  while(nodes[list->tail].next!=LISTS_NIL) list->tail=nodes[list->tail].next;
}
