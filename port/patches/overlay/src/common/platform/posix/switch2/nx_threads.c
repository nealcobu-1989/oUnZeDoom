// Copyright 2026 UZDoom for Switch 2 contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// nx_threads.c - keeps a list of every thread UZDoom starts, so the exit can tell which ones are still running.
//
// An NRO runs inside the homebrew loader's process. A thread still running when UZDoom returns to the loader keeps
// executing code that the loader is about to replace, and the console crashes. The kernel's thread list is not
// available to homebrew started this way, so the port counts threads itself: the link wraps libnx's threadCreate and
// threadExit (-Wl,--wrap=...); every thread, pthread or std::thread included, goes through threadCreate. pthread_create
// is wrapped too, to see which code asked for a pthread or std::thread.
// For each one we keep its entry point and the call stack that created it, and mark it finished when it ends.
#include <switch.h>
#include <string.h>
#include <unwind.h>
#include <stdint.h>
#include <pthread.h>
#include <stdlib.h>
#include "nx_hal.h"

// TPIDR_EL0 bridge, original Switch only (from RDoom NX patch 0014, via UZDoom NX2; GPLv3).
// libnx is built with -mtp=soft: thread-local data is found through __aarch64_read_tp(), and TPIDR_EL0 stays 0.
// Mesa's NVK for Switch links Rust code (NAK, its shader compiler) built for aarch64-linux, which reads TPIDR_EL0
// directly, so its first thread-local access would fault. Both agree on the TLS layout once TPIDR_EL0 holds the
// value __aarch64_read_tp() returns, and the kernel saves the register per thread: it is set once on the main thread
// (constructor below) and at the start of every thread (thread_trampoline). Switch 2's libounce handles this itself.
#if defined(__SWITCH__) && !defined(__SWITCH2__)
extern void *__aarch64_read_tp(void);
static inline void tls_bridge(void)
{
	void *tp = __aarch64_read_tp();
	__asm__ volatile("msr tpidr_el0, %0" : : "r"(tp) : "memory");
}
__attribute__((constructor(101))) static void tls_bridge_main(void) { tls_bridge(); }
#else
static inline void tls_bridge(void) {}
#endif

#define NX_MAX_THREADS 128
#define NX_FRAMES 6

typedef struct
{
	Thread *thread;
	ThreadFunc entry;
	void *arg;
	uintptr_t frames[NX_FRAMES];
	void *(*pt_start)(void *);   // for pthreads (std::thread too): the start routine,
	uintptr_t pt_caller;         // who called pthread_create,
	uintptr_t pt_run;            // and for std::thread, the _M_run of its state object (names the lambda or class)
	volatile int state;   // 0 free, 1 running, 2 finished
} nx_thread_rec;

static nx_thread_rec s_threads[NX_MAX_THREADS];
static Mutex s_lock;
static __thread nx_thread_rec *s_self;
static __thread void *(*s_pending_start)(void *);
static __thread void *s_pending_arg;
static __thread uintptr_t s_pending_caller;

int __real_pthread_create(pthread_t *th, const pthread_attr_t *attr, void *(*start)(void *), void *arg);
Result __real_threadClose(Thread *t);
Result __real_threadCreate(Thread *t, ThreadFunc entry, void *arg, void *stack_mem, size_t stack_sz, int prio, int cpuid);
NX_NORETURN void __real_threadExit(void);

typedef struct { uintptr_t *out; int n, skip; } bt_state;
static _Unwind_Reason_Code bt_step(struct _Unwind_Context *ctx, void *p)
{
	bt_state *s = (bt_state *)p;
	uintptr_t pc = _Unwind_GetIP(ctx);
	if (!pc) return _URC_END_OF_STACK;
	if (s->skip > 0) { s->skip--; return _URC_NO_REASON; }
	s->out[s->n++] = pc;
	return s->n >= NX_FRAMES ? _URC_END_OF_STACK : _URC_NO_REASON;
}

// Reads a pointer only if the memory behind it is mapped and readable.
static uintptr_t peek(uintptr_t a)
{
	if (a < 0x10000 || (a & 7)) return 0;
	MemoryInfo mi; u32 pi;
	if (R_FAILED(svcQueryMemory(&mi, &pi, a)) || !(mi.perm & Perm_R) || a + 8 > mi.addr + mi.size) return 0;
	return *(uintptr_t *)a;
}

int __wrap_pthread_create(pthread_t *th, const pthread_attr_t *attr, void *(*start)(void *), void *arg)
{
	s_pending_start = start; s_pending_arg = arg; s_pending_caller = (uintptr_t)__builtin_return_address(0);
	int rc = __real_pthread_create(th, attr, start, arg);
	s_pending_start = NULL;
	return rc;
}

static void thread_trampoline(void *p)
{
	tls_bridge();
	nx_thread_rec *r = (nx_thread_rec *)p;
	s_self = r;
	r->entry(r->arg);
	r->state = 2;
}

typedef struct { ThreadFunc entry; void *arg; } untracked_entry;
static void untracked_trampoline(void *p)
{
	untracked_entry u = *(untracked_entry *)p;
	free(p);
	tls_bridge();
	u.entry(u.arg);
}

Result __wrap_threadCreate(Thread *t, ThreadFunc entry, void *arg, void *stack_mem, size_t stack_sz, int prio, int cpuid)
{
	nx_thread_rec *r = NULL;
	mutexLock(&s_lock);
	for (int i = 0; i < NX_MAX_THREADS && !r; i++)
		if (s_threads[i].state != 1) r = &s_threads[i];
	if (r)
	{
		memset(r, 0, sizeof *r);
		r->thread = t; r->entry = entry; r->arg = arg; r->state = 1;
		if (s_pending_start)
		{
			r->pt_start = s_pending_start; r->pt_caller = s_pending_caller;
			uintptr_t vt = peek((uintptr_t)s_pending_arg);   // std::thread passes its _State object
			r->pt_run = vt ? peek(vt + 16) : 0;
			s_pending_start = NULL;
		}
	}
	mutexUnlock(&s_lock);
	if (!r)   // list full: untracked, but the new thread still needs the TLS bridge on the original Switch
	{
#if defined(__SWITCH__) && !defined(__SWITCH2__)
		untracked_entry *u = (untracked_entry *)malloc(sizeof *u);
		if (u)
		{
			u->entry = entry; u->arg = arg;
			Result urc = __real_threadCreate(t, untracked_trampoline, u, stack_mem, stack_sz, prio, cpuid);
			if (R_FAILED(urc)) free(u);
			return urc;
		}
#endif
		return __real_threadCreate(t, entry, arg, stack_mem, stack_sz, prio, cpuid);
	}

	bt_state s = { r->frames, 0, 1 };
	_Unwind_Backtrace(bt_step, &s);
	Result rc = __real_threadCreate(t, thread_trampoline, r, stack_mem, stack_sz, prio, cpuid);
	if (R_FAILED(rc)) r->state = 0;
	return rc;
}

// A thread closed without having run (or after it ended) no longer counts.
Result __wrap_threadClose(Thread *t)
{
	mutexLock(&s_lock);
	for (int i = 0; i < NX_MAX_THREADS; i++)
		if (s_threads[i].thread == t && s_threads[i].state == 1) s_threads[i].state = 0;
	mutexUnlock(&s_lock);
	return __real_threadClose(t);
}

// pthread_exit and an entry point that returns both end here.
NX_NORETURN void __wrap_threadExit(void)
{
	if (s_self) s_self->state = 2;
	__real_threadExit();
}

int nxhal_threads_report(void)
{
	int alive = 0;
	extern int main(int, char **);
	for (int i = 0; i < NX_MAX_THREADS; i++)
	{
		nx_thread_rec *r = &s_threads[i];
		if (r->state != 1) continue;
		if (!alive++) nxhal_log("Exit: threads still running (main is at %p):\n", (void *)main);
		nxhal_log("Exit:   entry %p arg %p", (void *)r->entry, r->arg);
		if (r->pt_start) nxhal_log(", pthread start %p from %p run %p", (void *)r->pt_start, (void *)r->pt_caller, (void *)r->pt_run);
		nxhal_log(", created from");
		for (int f = 0; f < NX_FRAMES && r->frames[f]; f++) nxhal_log(" %p", (void *)r->frames[f]);
		nxhal_log("\n");
	}
	if (!alive) nxhal_log("Exit: no other threads are running\n");
	return alive;
}
