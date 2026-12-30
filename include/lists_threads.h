#ifndef LISTS_THREADS_H
#define LISTS_THREADS_H
#include "lists.h"
#ifdef __cplusplus
extern "C" {
#endif
/** Number of physical CPU cores (not SMT threads).
 *  Linux: unique (physical id, core id) in /proc/cpuinfo.
 *  Windows: GetLogicalProcessorInformation RelationProcessorCore.
 *  Fallback: online CPUs. At least 1. */
unsigned lists_physical_cores(void);
/** Parallel merge sort: split into chunks, sort in a thread pool
 *  (pthreads / Win32 threads), merge. threads=0 = one thread per physical core; capped at physical cores.
 *  Task dispatch uses a C17 atomic counter. */
void lists_sort_merge_parallel(lists_t *list, unsigned threads);
#ifdef __cplusplus
}
#endif
#endif
