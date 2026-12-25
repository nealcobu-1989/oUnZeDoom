/* libounze - thread tracker.
 * Copyright (c) 2026 oUnZe contributors
 * SPDX-License-Identifier: Zlib
 *
 * An NRO runs inside the homebrew loader's process: a thread still running when the program returns to the loader
 * runs code that is about to be replaced, and the console crashes. The kernel's thread list is not available to
 * homebrew started this way, so libounze keeps its own: the link wraps libnx's threadCreate, threadClose and
 * threadExit (every thread, pthreads and std::thread included, is created by threadCreate) and pthread_create (to
 * record which code asked for a pthread). Each record keeps the entry point and the call stack that created it.
 */
#include <switch.h>
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unwind.h>
#include "ounze/ounze.h"

#define TABLE_SIZE 128
#define FRAMES 6

enum { REC_FREE, REC_RUNNING, REC_DONE };

typedef struct rec
{
	Thread *thread;
	ThreadFunc entry;
	void *arg;
	uintptr_t created_from[FRAMES];
	void *(*pthread_start)(void *);
	uintptr_t pthread_caller;
	volatile int state;
	struct rec *next;          /* records allocated after the table filled up */
	bool heap;
} rec;

static rec s_table[TABLE_SIZE];
static rec *s_extra;
static Mutex s_lock;
static void (*volatile s_start_hook)(void);
static __thread rec *t_self;
static __thread void *(*t_pending_start)(void *);
static __thread uintptr_t t_pending_caller;

Result __real_threadCreate(Thread *t, ThreadFunc entry, void *arg, void *stack_mem, size_t stack_sz, int prio, int cpuid);
Result __real_threadClose(Thread *t);
NX_NORETURN void __real_threadExit(void);
int __real_pthread_create(pthread_t *th, const pthread_attr_t *attr, void *(*start)(void *), void *arg);

void ounze_threads_set_start_hook(void (*hook)(void)) { s_start_hook = hook; }

typedef struct { uintptr_t *out; int n, skip; } walk_state;
static _Unwind_Reason_Code walk(struct _Unwind_Context *ctx, void *p)
{
	walk_state *w = (walk_state *)p;
	uintptr_t pc = _Unwind_GetIP(ctx);
	if (!pc) return _URC_END_OF_STACK;
	if (w->skip > 0) { w->skip--; return _URC_NO_REASON; }
	w->out[w->n++] = pc;
	return w->n >= FRAMES ? _URC_END_OF_STACK : _URC_NO_REASON;
}

int __wrap_pthread_create(pthread_t *th, const pthread_attr_t *attr, void *(*start)(void *), void *arg)
{
	t_pending_start = start;
	t_pending_caller = (uintptr_t)__builtin_return_address(0);
	int rc = __real_pthread_create(th, attr, start, arg);
	t_pending_start = NULL;
	return rc;
}

static void run_tracked(void *p)
{
	rec *r = (rec *)p;
	t_self = r;
	void (*hook)(void) = s_start_hook;
	if (hook) hook();
	r->entry(r->arg);
	r->state = REC_DONE;
}

static rec *take_record(void)
{
	for (int i = 0; i < TABLE_SIZE; i++)
		if (s_table[i].state != REC_RUNNING) { memset(&s_table[i], 0, sizeof s_table[i]); return &s_table[i]; }
	for (rec *r = s_extra; r; r = r->next)
		if (r->state != REC_RUNNING)
		{
			rec *keep = r->next;
			memset(r, 0, sizeof *r);
			r->next = keep;
			r->heap = true;
			return r;
		}
	rec *r = (rec *)calloc(1, sizeof *r);
	if (!r) return NULL;
	r->heap = true;
	r->next = s_extra;
	s_extra = r;
	return r;
}

Result __wrap_threadCreate(Thread *t, ThreadFunc entry, void *arg, void *stack_mem, size_t stack_sz, int prio, int cpuid)
{
	mutexLock(&s_lock);
	rec *r = take_record();
	if (r)
	{
		r->thread = t;
		r->entry = entry;
		r->arg = arg;
		r->state = REC_RUNNING;
		if (t_pending_start)
		{
			r->pthread_start = t_pending_start;
			r->pthread_caller = t_pending_caller;
			t_pending_start = NULL;
		}
	}
	mutexUnlock(&s_lock);
	if (!r) return __real_threadCreate(t, entry, arg, stack_mem, stack_sz, prio, cpuid);   /* out of memory */

	walk_state w = { r->created_from, 0, 1 };
	_Unwind_Backtrace(walk, &w);
	Result rc = __real_threadCreate(t, run_tracked, r, stack_mem, stack_sz, prio, cpuid);
	if (R_FAILED(rc)) r->state = REC_FREE;
	return rc;
}

/* A thread closed without having run, or after it ended, no longer counts. */
Result __wrap_threadClose(Thread *t)
{
	mutexLock(&s_lock);
	for (int i = 0; i < TABLE_SIZE; i++)
		if (s_table[i].thread == t && s_table[i].state == REC_RUNNING) s_table[i].state = REC_FREE;
	for (rec *r = s_extra; r; r = r->next)
		if (r->thread == t && r->state == REC_RUNNING) r->state = REC_FREE;
	mutexUnlock(&s_lock);
	return __real_threadClose(t);
}

/* pthread_exit, and an entry point that returns, end here. */
NX_NORETURN void __wrap_threadExit(void)
{
	if (t_self) t_self->state = REC_DONE;
	__real_threadExit();
}

static void report_one(const rec *r)
{
	ounze_log("Exit:   entry %p arg %p", (void *)r->entry, r->arg);
	if (r->pthread_start) ounze_log(", pthread start %p from %p", (void *)r->pthread_start, (void *)r->pthread_caller);
	ounze_log(", created from");
	for (int f = 0; f < FRAMES && r->created_from[f]; f++) ounze_log(" %p", (void *)r->created_from[f]);
	ounze_log("\n");
}

int ounze_threads_running(void)
{
	int n = 0;
	mutexLock(&s_lock);
	for (int i = 0; i < TABLE_SIZE; i++) n += s_table[i].state == REC_RUNNING;
	for (rec *r = s_extra; r; r = r->next) n += r->state == REC_RUNNING;
	mutexUnlock(&s_lock);
	return n;
}

int ounze_threads_report(void)
{
	extern int main(int, char **);
	int n = 0;
	mutexLock(&s_lock);
	for (int i = 0; i < TABLE_SIZE; i++)
		if (s_table[i].state == REC_RUNNING)
		{
			if (!n++) ounze_log("Exit: threads still running (main is at %p):\n", (void *)main);
			report_one(&s_table[i]);
		}
	for (rec *r = s_extra; r; r = r->next)
		if (r->state == REC_RUNNING)
		{
			if (!n++) ounze_log("Exit: threads still running (main is at %p):\n", (void *)main);
			report_one(r);
		}
	mutexUnlock(&s_lock);
	if (!n) ounze_log("Exit: no other threads are running\n");
	return n;
}
