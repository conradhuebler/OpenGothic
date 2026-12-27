// LD_PRELOAD tracker: live heap allocations >= MIN bytes with call stacks; dump on request file (OG_HEAP_LOG.req)
#define _GNU_SOURCE
#include <execinfo.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <malloc.h>
extern void* __libc_malloc(size_t); extern void __libc_free(void*); extern void* __libc_calloc(size_t,size_t);
extern void* __libc_realloc(void*,size_t); extern void* __libc_memalign(size_t,size_t);
#define MIN (16*1024)
#define NB 12
#define CAP (1u<<20)
typedef struct { void* p; size_t size; void* bt[NB]; int n; } Rec;
static Rec* tab; static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER; static __thread int busy; static int on=-1; static char file[512];
static void* watch(void* a) {
  char req[600]; snprintf(req,sizeof req,"%s.req",file);
  for(;;) {
    usleep(200000);
    FILE* f=fopen(req,"r"); if(!f) continue;
    char label[128]={0}; if(!fgets(label,sizeof label,f)) label[0]=0; fclose(f); label[strcspn(label,"\n")]=0;
    char out[700]; snprintf(out,sizeof out,"%s.%s",file,label);
    busy=1;
    FILE* o=fopen(out,"w");
    if(o) {
      FILE* m=fopen("/proc/self/maps","r"); char line[1024];
      while(m && fgets(line,sizeof line,m)) if(strstr(line,"r-xp")||strstr(line,"r--p 00000000")) fprintf(o,"MAPS %s",line);
      if(m) fclose(m);
      struct mallinfo2 mi=mallinfo2();
      fprintf(o,"MALLINFO arena=%zu mmap=%zu inuse=%zu free=%zu\n",mi.arena,mi.hblkhd,mi.uordblks,mi.fordblks);
      pthread_mutex_lock(&mu);
      for(unsigned i=0;i<CAP;++i) if(tab[i].p && tab[i].p!=(void*)1) {
        fprintf(o,"LIVE bytes=%zu bt=",tab[i].size);
        for(int k=0;k<tab[i].n;++k) fprintf(o,"%p ",tab[i].bt[k]);
        fprintf(o,"\n");
        }
      pthread_mutex_unlock(&mu);
      fclose(o);
      }
    busy=0;
    remove(req);
    }
  return 0;
  }
static void init(void) {
  on=0;
  const char* f=getenv("OG_HEAP_LOG"); if(!f) return;
  busy=1;
  strncpy(file,f,sizeof file-1);
  tab=(Rec*)__libc_calloc(CAP,sizeof(Rec));
  void* b[4]; backtrace(b,4);
  pthread_t t; pthread_create(&t,0,watch,0);
  busy=0; on=1;
  }
static unsigned h(void* p){ uint64_t x=(uint64_t)p; x^=x>>17; x*=0x9E3779B97F4A7C15ull; return (unsigned)(x>>40)&(CAP-1); }
static void add(void* p,size_t size) {
  if(on<0) { if(busy) return; init(); }
  if(!on||busy||size<MIN||!p) return;
  busy=1;
  Rec r; r.p=p; r.size=size; r.n=backtrace(r.bt,NB);
  pthread_mutex_lock(&mu);
  unsigned i=h(p); while(tab[i].p && tab[i].p!=(void*)1) i=(i+1)&(CAP-1);
  tab[i]=r;
  pthread_mutex_unlock(&mu);
  busy=0;
  }
static void del(void* p) {
  if(on<=0||!p) return;
  pthread_mutex_lock(&mu);
  unsigned i=h(p);
  while(tab[i].p) { if(tab[i].p==p) { tab[i].p=(void*)1; break; } i=(i+1)&(CAP-1); }
  pthread_mutex_unlock(&mu);
  }
void* malloc(size_t s){ void* p=__libc_malloc(s); add(p,s); return p; }
void* calloc(size_t n,size_t s){ void* p=__libc_calloc(n,s); add(p,n*s); return p; }
void* realloc(void* q,size_t s){ if(q) del(q); void* p=__libc_realloc(q,s); add(p,s); return p; }
void* memalign(size_t a,size_t s){ void* p=__libc_memalign(a,s); add(p,s); return p; }
void* aligned_alloc(size_t a,size_t s){ void* p=__libc_memalign(a,s); add(p,s); return p; }
int posix_memalign(void** o,size_t a,size_t s){ void* p=__libc_memalign(a,s); if(!p) return 12; add(p,s); *o=p; return 0; }
void free(void* p){ del(p); __libc_free(p); }
