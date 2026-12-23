/* Lumel 2.0 automatic memory manager, part 0 (placed before runtime_core.h).
 *
 * A conservative mark-sweep collector owns every runtime allocation in the
 * 2.0 build. Root words are found on the C stack, in saved registers
 * (setjmp), and in registered globals/static root ranges. Objects that form
 * reference cycles are reclaimed. Collection runs automatically when the
 * managed heap passes a growing threshold, or on memory.collect(). Spawned
 * task threads are not stopped; automatic collection waits until all task
 * threads have joined (or explicit collection returns false while they run).
 *
 * This file is compiled before the malloc/calloc/realloc/free macros are
 * defined, so its own bookkeeping calls use the real C library.
 */
#ifndef LM2_GC_H
#define LM2_GC_H
#ifndef _WIN32
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#ifndef _DEFAULT_SOURCE
#define _DEFAULT_SOURCE 1
#endif
#ifndef _GNU_SOURCE
#define _GNU_SOURCE 1
#endif
#ifdef __APPLE__
#ifndef _DARWIN_C_SOURCE
#define _DARWIN_C_SOURCE 1
#endif
#endif
#endif
#ifdef _WIN32
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#define _CRT_SECURE_NO_WARNINGS
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <shellapi.h>
#include <process.h>
#include <psapi.h>
#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "psapi.lib")
#else
#include <unistd.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <sys/resource.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <dirent.h>
#include <time.h>
#include <errno.h>
#include <limits.h>
#include <pthread.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <math.h>
#include <ctype.h>
#include <stdint.h>
#include <setjmp.h>
#include <time.h>

#define LM2_GC_MAGIC 0x4C4D3247U

#if defined(_MSC_VER)
#define LM2_GC_NOINLINE __declspec(noinline)
#elif defined(__GNUC__) || defined(__clang__)
#define LM2_GC_NOINLINE __attribute__((noinline))
#else
#define LM2_GC_NOINLINE
#endif

typedef struct Lm2GcHdr {
    size_t size;
    struct Lm2GcHdr* next;
    struct Lm2GcHdr* prev;
    unsigned int magic;
    unsigned int mark;
} Lm2GcHdr;

typedef struct Lm2GcRoot {
    void* start;
    size_t bytes;
} Lm2GcRoot;

typedef struct Lm2GcRange {
    uintptr_t start;
    uintptr_t end;
    Lm2GcHdr* h;
} Lm2GcRange;

/* On Darwin, jmp_buf is an int array (4-byte alignment), but setjmp stores
 * the callee-saved registers at 8-byte offsets from the buffer start. Wrap
 * it so the buffer is pointer-aligned and the scan reads whole registers. */
typedef union {
    jmp_buf jb;
    void* align_ptr;
    double align_num;
} Lm2GcJmpBuf;

static Lm2GcHdr* lm2_gc_list = NULL;
static size_t lm2_gc_used = 0;
static size_t lm2_gc_live = 0;
static size_t lm2_gc_peak = 0;
static size_t lm2_gc_threshold = 1u * 1024u * 1024u;
static size_t lm2_gc_min_threshold = 1u * 1024u * 1024u;
static unsigned long long lm2_gc_allocs = 0;
static unsigned long long lm2_gc_collections = 0;
static unsigned long long lm2_gc_freed_blocks = 0;
static int lm2_gc_ready = 0;
static int lm2_gc_running = 0;
static int lm2_gc_stress = 0;
static int lm2_gc_fixed_threshold = 0;
static double lm2_gc_time_ms = 0.0;
static uintptr_t lm2_gc_addr_lo = (uintptr_t)-1;
static uintptr_t lm2_gc_addr_hi = 0;
static long lm2_gc_active_tasks = 0;
static uintptr_t lm2_gc_stack_lo = 0;
static uintptr_t lm2_gc_stack_hi = 0;
static Lm2GcRoot* lm2_gc_roots = NULL;
static size_t lm2_gc_nroots = 0, lm2_gc_rootcap = 0;

#ifdef _WIN32
static CRITICAL_SECTION lm2_gc_cs;
static LONG lm2_gc_cs_state = 0; /* 0 = off, 1 = starting, 2 = ready */
static void lm2_gc_lock(void) {
    if (lm2_gc_cs_state != 2) {
        if (InterlockedCompareExchange(&lm2_gc_cs_state, 1, 0) == 0) {
            InitializeCriticalSection(&lm2_gc_cs);
            InterlockedExchange(&lm2_gc_cs_state, 2);
        } else {
            while (lm2_gc_cs_state != 2) Sleep(0);
        }
    }
    EnterCriticalSection(&lm2_gc_cs);
}
static void lm2_gc_unlock(void) { LeaveCriticalSection(&lm2_gc_cs); }
#else
static pthread_mutex_t lm2_gc_mu = PTHREAD_MUTEX_INITIALIZER;
static void lm2_gc_lock(void) { pthread_mutex_lock(&lm2_gc_mu); }
static void lm2_gc_unlock(void) { pthread_mutex_unlock(&lm2_gc_mu); }
#endif

static void lm2_gc_capture_stack(void) {
    volatile char marker;
    uintptr_t here = (uintptr_t)&marker;
#ifdef _WIN32
    ULONG_PTR lo = 0, hi = 0;
    GetCurrentThreadStackLimits(&lo, &hi);
    lm2_gc_stack_lo = (uintptr_t)lo;
    lm2_gc_stack_hi = (uintptr_t)hi;
#elif defined(__linux__)
    pthread_attr_t attr;
    if (pthread_getattr_np(pthread_self(), &attr) == 0) {
        void* addr = NULL;
        size_t sz = 0;
        if (pthread_attr_getstack(&attr, &addr, &sz) == 0) {
            lm2_gc_stack_lo = (uintptr_t)addr;
            lm2_gc_stack_hi = lm2_gc_stack_lo + (uintptr_t)sz;
        }
        pthread_attr_destroy(&attr);
    }
    if (!lm2_gc_stack_lo || here < lm2_gc_stack_lo || here >= lm2_gc_stack_hi) {
        lm2_gc_stack_lo = here > (8u * 1024u * 1024u) ? here - 8u * 1024u * 1024u : 0;
        lm2_gc_stack_hi = here + 1024u * 1024u;
    }
#elif defined(__APPLE__)
    {
        void* top = pthread_get_stackaddr_np(pthread_self());
        size_t sz = pthread_get_stacksize_np(pthread_self());
        lm2_gc_stack_hi = (uintptr_t)top;
        lm2_gc_stack_lo = lm2_gc_stack_hi - (uintptr_t)sz;
    }
#else
    lm2_gc_stack_lo = here > (8u * 1024u * 1024u) ? here - 8u * 1024u * 1024u : 0;
    lm2_gc_stack_hi = here + 1024u * 1024u;
#endif
}

/* Put the scan start in its own non-inlined frame. The scan then covers
 * the full frame of the collector and every caller, even when the
 * collector itself is inlined into its caller. */
static LM2_GC_NOINLINE void lm2_gc_stack_probe(uintptr_t* out) {
    volatile char marker;
    *out = (uintptr_t)&marker;
}

static void lm2_gc_report(void) {
    fprintf(stderr, "[gc] collections=%llu time=%.1fms live=%zu peak=%zu allocs=%llu freed=%llu\n",
            lm2_gc_collections, lm2_gc_time_ms, lm2_gc_live, lm2_gc_peak, lm2_gc_allocs, lm2_gc_freed_blocks);
}

static void lm2_gc_init(void) {
    const char* stress;
    lm2_gc_lock();
    lm2_gc_capture_stack();
    stress = getenv("LUMEL_GC_STRESS");
    if (stress && stress[0] && stress[0] != '0') lm2_gc_stress = 1;
    {
        const char* rep = getenv("LUMEL_GC_REPORT");
        if (rep && rep[0] && rep[0] != '0') atexit(lm2_gc_report);
    }
    {
        const char* th = getenv("LUMEL_GC_THRESHOLD_KB");
        if (th && atoi(th) > 0) {
            lm2_gc_min_threshold = (size_t)atoi(th) * 1024u;
            lm2_gc_threshold = lm2_gc_min_threshold;
            lm2_gc_fixed_threshold = 1;
        }
    }
    lm2_gc_ready = 1;
    lm2_gc_unlock();
}

static void lm2_gc_add_root(void* start, size_t bytes) {
    if (!start || !bytes) return;
    lm2_gc_lock();
    if (lm2_gc_nroots >= lm2_gc_rootcap) {
        size_t nc = lm2_gc_rootcap ? lm2_gc_rootcap * 2 : 64;
        Lm2GcRoot* nr = (Lm2GcRoot*)realloc(lm2_gc_roots, sizeof(Lm2GcRoot) * nc);
        if (!nr) {
            lm2_gc_unlock();
            fprintf(stderr, "lumel ran out of memory.\n");
            exit(1);
        }
        lm2_gc_roots = nr;
        lm2_gc_rootcap = nc;
    }
    lm2_gc_roots[lm2_gc_nroots].start = start;
    lm2_gc_roots[lm2_gc_nroots].bytes = bytes;
    lm2_gc_nroots++;
    lm2_gc_unlock();
}

static int lm2_gc_range_cmp(const void* a, const void* b) {
    const Lm2GcRange* x = (const Lm2GcRange*)a;
    const Lm2GcRange* y = (const Lm2GcRange*)b;
    if (x->start < y->start) return -1;
    if (x->start > y->start) return 1;
    return 0;
}

static Lm2GcHdr* lm2_gc_find_range(Lm2GcRange* ranges, size_t n, uintptr_t p) {
    size_t lo = 0, hi = n;
    if (n == 0 || p < lm2_gc_addr_lo || p >= lm2_gc_addr_hi) return NULL;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (ranges[mid].start <= p) lo = mid + 1;
        else hi = mid;
    }
    if (lo == 0) return NULL;
    {
        Lm2GcRange* r = &ranges[lo - 1];
        return p < r->end ? r->h : NULL;
    }
}

typedef struct Lm2GcMarkCtx {
    Lm2GcRange* ranges;
    size_t nranges;
    Lm2GcHdr** work;
    size_t nwork, workcap;
} Lm2GcMarkCtx;

static void lm2_gc_mark_value(Lm2GcMarkCtx* ctx, uintptr_t w) {
    Lm2GcHdr* h = lm2_gc_find_range(ctx->ranges, ctx->nranges, w);
    if (!h || h->mark) return;
    h->mark = 1;
    if (ctx->nwork >= ctx->workcap) {
        size_t nc = ctx->workcap ? ctx->workcap * 2 : 256;
        Lm2GcHdr** nw = (Lm2GcHdr**)realloc(ctx->work, sizeof(Lm2GcHdr*) * nc);
        if (!nw) {
            /* Stopping the trace here would let live children be swept. */
            fprintf(stderr, "lumel ran out of memory.\n");
            exit(1);
        }
        ctx->work = nw;
        ctx->workcap = nc;
    }
    ctx->work[ctx->nwork++] = h;
}
static void lm2_gc_scan_words(Lm2GcMarkCtx* ctx, void* start, size_t bytes) {
    uintptr_t p = (uintptr_t)start;
    uintptr_t end = p + bytes;
    uintptr_t step = sizeof(void*);
    p = (p + step - 1) & ~(step - 1);
    for (; p + step <= end; p += step) {
        uintptr_t w;
        memcpy(&w, (void*)p, sizeof(w));
        if (w) lm2_gc_mark_value(ctx, w);
    }
}

static LM2_GC_NOINLINE void lm2_gc_collect_locked(void) {
    Lm2GcHdr* h;
    size_t n = 0, i, used_before;
    Lm2GcRange* ranges;
    Lm2GcMarkCtx ctx;
    Lm2GcJmpBuf regs;
    uintptr_t here;
    if (!lm2_gc_ready || lm2_gc_running) return;
    lm2_gc_running = 1;
    used_before = lm2_gc_used;
    {
        clock_t t0 = clock();
    (void)setjmp(regs.jb);
    lm2_gc_stack_probe(&here);
    for (h = lm2_gc_list; h; h = h->next) n++;
    ranges = n ? (Lm2GcRange*)malloc(sizeof(Lm2GcRange) * n) : NULL;
    if (n && !ranges) {
        lm2_gc_running = 0;
        return;
    }
    i = 0;
    for (h = lm2_gc_list; h; h = h->next) {
        ranges[i].start = (uintptr_t)((char*)h + sizeof(Lm2GcHdr));
        ranges[i].end = ranges[i].start + h->size;
        ranges[i].h = h;
        h->mark = 0;
        i++;
    }
    if (n) qsort(ranges, n, sizeof(Lm2GcRange), lm2_gc_range_cmp);
    ctx.ranges = ranges;
    ctx.nranges = n;
    ctx.work = NULL;
    ctx.nwork = 0;
    ctx.workcap = 0;
    /* Saved registers (setjmp spills callee-saved registers here). */
    lm2_gc_scan_words(&ctx, &regs, sizeof(regs));
    /* Registered global/static roots. */
    for (i = 0; i < lm2_gc_nroots; i++) {
        lm2_gc_scan_words(&ctx, lm2_gc_roots[i].start, lm2_gc_roots[i].bytes);
    }
    /* Conservative stack scan: current frame up to the stack high address. */
    if (lm2_gc_stack_hi > here) {
        lm2_gc_scan_words(&ctx, (void*)here, (size_t)(lm2_gc_stack_hi - here));
    } else if (lm2_gc_stack_lo && here > lm2_gc_stack_lo) {
        lm2_gc_scan_words(&ctx, (void*)lm2_gc_stack_lo, (size_t)(here - lm2_gc_stack_lo));
    }
    while (ctx.nwork > 0) {
        Lm2GcHdr* o = ctx.work[--ctx.nwork];
        lm2_gc_scan_words(&ctx, (char*)o + sizeof(Lm2GcHdr), o->size);
    }
    free(ctx.work);
    /* Sweep. */
    {
        Lm2GcHdr* cur = lm2_gc_list;
        Lm2GcHdr* prev = NULL;
        size_t live = 0;
        while (cur) {
            Lm2GcHdr* nxt = cur->next;
            if (!cur->mark) {
                if (prev) prev->next = nxt;
                else lm2_gc_list = nxt;
                if (nxt) nxt->prev = prev;
                lm2_gc_freed_blocks++;
                cur->magic = 0;
                free(cur);
            } else {
                cur->mark = 0;
                live += cur->size;
                prev = cur;
            }
            cur = nxt;
        }
        lm2_gc_used = live;
        lm2_gc_live = live;
    }
    free(ranges);
    lm2_gc_collections++;
    lm2_gc_threshold = lm2_gc_live * 2;
    if (lm2_gc_threshold < lm2_gc_min_threshold) lm2_gc_threshold = lm2_gc_min_threshold;
    /* If at least half of the heap survived, the program is building a live
     * working set, not making garbage. Wait for a larger heap before the next
     * collection. Programs that make mostly garbage keep the lower threshold
     * and a small peak. */
    if (!lm2_gc_fixed_threshold && lm2_gc_live * 2 >= used_before && lm2_gc_threshold < 8u * 1024u * 1024u) {
        lm2_gc_threshold = 8u * 1024u * 1024u;
    }
    if (lm2_gc_stress) lm2_gc_threshold = 0;
    lm2_gc_running = 0;
        lm2_gc_time_ms += (double)(clock() - t0) * 1000.0 / (double)CLOCKS_PER_SEC;
    }
}

static void lm2_gc_maybe_collect_locked(void) {
    if (!lm2_gc_ready || lm2_gc_running) return;
    if (lm2_gc_active_tasks > 0) return;
    if (lm2_gc_stress || lm2_gc_used > lm2_gc_threshold) lm2_gc_collect_locked();
}

/* Allocate while the heap lock is held and without collecting. */
static void* lm2_gc_alloc_locked(size_t n, int zero) {
    Lm2GcHdr* h;
    void* raw;
    if (n == 0) n = 1;
    raw = malloc(sizeof(Lm2GcHdr) + n);
    if (!raw) {
        lm2_gc_unlock();
        fprintf(stderr, "lumel ran out of memory.\n");
        exit(1);
    }
    h = (Lm2GcHdr*)raw;
    h->size = n;
    h->prev = NULL;
    h->next = lm2_gc_list;
    if (lm2_gc_list) lm2_gc_list->prev = h;
    h->magic = LM2_GC_MAGIC;
    h->mark = 0;
    {
        uintptr_t pa = (uintptr_t)((char*)h + sizeof(Lm2GcHdr));
        if (pa < lm2_gc_addr_lo) lm2_gc_addr_lo = pa;
        if (pa + n > lm2_gc_addr_hi) lm2_gc_addr_hi = pa + n;
    }
    lm2_gc_list = h;
    lm2_gc_used += n;
    lm2_gc_allocs++;
    if (lm2_gc_used > lm2_gc_peak) lm2_gc_peak = lm2_gc_used;
    if (zero) memset((char*)raw + sizeof(Lm2GcHdr), 0, n);
    return (char*)raw + sizeof(Lm2GcHdr);
}

static void* lm2_gc_malloc(size_t n) {
    void* p;
    lm2_gc_lock();
    lm2_gc_maybe_collect_locked();
    p = lm2_gc_alloc_locked(n, 1);
    lm2_gc_unlock();
    return p;
}

static void* lm2_gc_calloc(size_t count, size_t size) {
    size_t total;
    void* p;
    if (size != 0 && count > ((size_t)-1) / size) {
        fprintf(stderr, "lumel ran out of memory.\n");
        exit(1);
    }
    total = count * size;
    p = lm2_gc_malloc(total);
    /* lm2_gc_malloc already zeroes the payload. */
    return p;
}

static void lm2_gc_free(void* p) {
    (void)p; /* Reclaimed by the collector. */
}

static void* lm2_gc_realloc(void* p, size_t n) {
    Lm2GcHdr* old;
    void* np;
    size_t oldsize, keep;
    if (!p) return lm2_gc_malloc(n);
    if (n == 0) n = 1;
    old = (Lm2GcHdr*)((char*)p - sizeof(Lm2GcHdr));
    if (old->magic != LM2_GC_MAGIC) {
        /* Pointer not from this heap: allocate a fresh block. */
        return lm2_gc_malloc(n);
    }
    lm2_gc_lock();
    oldsize = old->size;
    /* No collection runs during realloc, so the old block stays valid. */
    np = lm2_gc_alloc_locked(n, 0);
    keep = oldsize < n ? oldsize : n;
    memcpy(np, p, keep);
    if (n > oldsize) memset((char*)np + oldsize, 0, n - oldsize);
    if (old->prev) old->prev->next = old->next;
    else lm2_gc_list = old->next;
    if (old->next) old->next->prev = old->prev;
    if (lm2_gc_used >= oldsize) lm2_gc_used -= oldsize; else lm2_gc_used = 0;
    old->magic = 0;
    free(old);
    lm2_gc_freed_blocks++;
    lm2_gc_unlock();
    return np;
}

static int lm2_gc_collect(void) {
    int ok = 0;
    lm2_gc_lock();
    if (lm2_gc_ready && !lm2_gc_running && lm2_gc_active_tasks == 0) {
        lm2_gc_collect_locked();
        ok = 1;
    }
    lm2_gc_unlock();
    return ok;
}

static void lm2_gc_after_join(void) {
    lm2_gc_lock();
    lm2_gc_maybe_collect_locked();
    lm2_gc_unlock();
}

static void lm2_gc_thread_start(void) {
    lm2_gc_lock();
    lm2_gc_active_tasks++;
    lm2_gc_unlock();
}
static void lm2_gc_thread_end(void) {
    lm2_gc_lock();
    if (lm2_gc_active_tasks > 0) lm2_gc_active_tasks--;
    lm2_gc_unlock();
}

static double lm2_gc_used_bytes(void) {
    double v;
    lm2_gc_lock();
    v = (double)lm2_gc_used;
    lm2_gc_unlock();
    return v;
}
static double lm2_gc_peak_bytes(void) {
    double v;
    lm2_gc_lock();
    v = (double)lm2_gc_peak;
    lm2_gc_unlock();
    return v;
}
static double lm2_gc_alloc_count(void) {
    double v;
    lm2_gc_lock();
    v = (double)lm2_gc_allocs;
    lm2_gc_unlock();
    return v;
}
static double lm2_gc_collection_count(void) {
    double v;
    lm2_gc_lock();
    v = (double)lm2_gc_collections;
    lm2_gc_unlock();
    return v;
}
static double lm2_gc_os_peak_kb(void) {
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS pmc;
    memset(&pmc, 0, sizeof(pmc));
    if (GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc))) {
        return (double)(pmc.PeakWorkingSetSize / 1024u);
    }
    return 0.0;
#else
    struct rusage ru;
    if (getrusage(RUSAGE_SELF, &ru) == 0) return (double)ru.ru_maxrss;
    return 0.0;
#endif
}

#undef _WIN32_WINNT
#define malloc lm2_gc_malloc
#define calloc lm2_gc_calloc
#define realloc lm2_gc_realloc
#define free lm2_gc_free

#endif
