#include "Thread.h"
#include "GaikaiError.h"
#include "gaikai-player.h"

#include <stdio.h>

#define GK_THREAD_FILE "W:\\Build\\J01509657\\vsh\\app\\ps4link\\remoteplay\\Gaikai\\gaikai-utils\\src\\thread\\ThreadVita.cpp"

extern unsigned int threadAffinityMask;
extern "C" SceInt32 SceThreadmgrCoredumpTime_sceKernelExitThread(SceInt32 exitStatus);

static void (*s_threadStartCb)(GaikaiThread *) = NULL;
static void (*s_threadEndCb)(GaikaiThread *) = NULL;

static int threadEntryRunnable(SceSize args, void *argp)
{
	(void)args;
	GaikaiThreadImpl *impl = (GaikaiThreadImpl *)argp;
	if (s_threadStartCb != NULL) {
		s_threadStartCb(impl->m_owner);
	}
	impl->m_runnable->run();
	if (s_threadEndCb != NULL) {
		s_threadEndCb(impl->m_owner);
	}
	SceThreadmgrCoredumpTime_sceKernelExitThread(0);
	return 0;
}

static int threadEntryFunc(SceSize args, void *argp)
{
	(void)args;
	GaikaiThreadImpl *impl = (GaikaiThreadImpl *)argp;
	if (s_threadStartCb != NULL) {
		s_threadStartCb(impl->m_owner);
	}
	impl->m_func(impl->m_arg);
	if (s_threadEndCb != NULL) {
		s_threadEndCb(impl->m_owner);
	}
	SceThreadmgrCoredumpTime_sceKernelExitThread(0);
	return 0;
}

GaikaiThreadImpl::GaikaiThreadImpl(GaikaiThread *owner)
	: m_owner(owner)
	, m_runnable(NULL)
	, m_func(NULL)
	, m_arg(NULL)
	, m_threadId(-1)
{
}

GaikaiThreadImpl::~GaikaiThreadImpl()
{
}

void GaikaiThreadImpl::start(GaikaiRunnable *runnable)
{
	m_runnable = runnable;
	const char *baseName = "GaikaiThreadImpl_NoName";
	if (!m_owner->m_name.empty()) {
		baseName = m_owner->m_name.c_str();
	}
	char buf[32];
	const char *rawName = baseName;
	if (gk_name_prefix != NULL) {
		snprintf(buf, sizeof(buf), "%s%s", gk_name_prefix, baseName);
		rawName = buf;
	}
	std::string name(rawName);

	const int priorities[9] = {
		SCE_KERNEL_DEFAULT_PRIORITY_USER,
		64, 91, 121, 141,
		SCE_KERNEL_DEFAULT_PRIORITY_USER,
		171, 181, 191
	};
	const int affinities[9] = {
		(int)threadAffinityMask,
		SCE_KERNEL_CPU_MASK_USER_0,
		SCE_KERNEL_CPU_MASK_USER_1,
		SCE_KERNEL_CPU_MASK_USER_2,
		(int)threadAffinityMask,
		(int)threadAffinityMask,
		(int)threadAffinityMask,
		(int)threadAffinityMask,
		(int)threadAffinityMask
	};

	SceUID tid = sceKernelCreateThread(
		name.c_str(),
		threadEntryRunnable,
		priorities[m_owner->m_priority],
		0x8000,
		0,
		affinities[m_owner->m_affinity],
		NULL);
	m_threadId = tid;
	if (tid < 0) {
		gk_report_error(1, GK_THREAD_FILE, 104, "<unknown>", tid, "GaikaiThreadImpl::Vita");
		return;
	}
	int res = sceKernelStartThread(tid, sizeof(GaikaiThreadImpl), this);
	if (res != 0) {
		gk_report_error(1, GK_THREAD_FILE, 112, "<unknown>", res, "GaikaiThreadImpl::Vita");
	}
}

void GaikaiThreadImpl::start(void *(*func)(void *), void *arg)
{
	m_func = func;
	m_arg = arg;
	const char *baseName = "GaikaiThreadImpl_NoName";
	if (!m_owner->m_name.empty()) {
		baseName = m_owner->m_name.c_str();
	}
	char buf[32];
	const char *rawName = baseName;
	if (gk_name_prefix != NULL) {
		snprintf(buf, sizeof(buf), "%s%s", gk_name_prefix, baseName);
		rawName = buf;
	}
	std::string name(rawName);

	const int priorities[9] = {
		SCE_KERNEL_DEFAULT_PRIORITY_USER,
		64, 91, 121, 141,
		SCE_KERNEL_DEFAULT_PRIORITY_USER,
		171, 181, 191
	};
	const int affinities[9] = {
		(int)threadAffinityMask,
		SCE_KERNEL_CPU_MASK_USER_0,
		SCE_KERNEL_CPU_MASK_USER_1,
		SCE_KERNEL_CPU_MASK_USER_2,
		(int)threadAffinityMask,
		(int)threadAffinityMask,
		(int)threadAffinityMask,
		(int)threadAffinityMask,
		(int)threadAffinityMask
	};

	SceUID tid = sceKernelCreateThread(
		name.c_str(),
		threadEntryFunc,
		priorities[m_owner->m_priority],
		0x8000,
		0,
		affinities[m_owner->m_affinity],
		NULL);
	m_threadId = tid;
	if (tid < 0) {
		gk_report_error(1, GK_THREAD_FILE, 137, "<unknown>", tid, "GaikaiThreadImpl::Vita");
		return;
	}
	int res = sceKernelStartThread(tid, sizeof(GaikaiThreadImpl), this);
	if (res != 0) {
		gk_report_error(1, GK_THREAD_FILE, 145, "<unknown>", res, "GaikaiThreadImpl::Vita");
	}
}

int GaikaiThreadImpl::join()
{
	if (m_threadId >= 0) {
		int stat = 0;
		if (sceKernelWaitThreadEnd(m_threadId, &stat, NULL) == 0) {
			sceKernelDeleteThread(m_threadId);
			m_threadId = -1;
		}
	}
	return 0;
}

void GaikaiThreadImpl::setStartCallback(void (*cb)(GaikaiThread *))
{
	s_threadStartCb = cb;
}

void GaikaiThreadImpl::setEndCallback(void (*cb)(GaikaiThread *))
{
	s_threadEndCb = cb;
}

void GaikaiThreadImpl::exitThread()
{
	SceThreadmgrCoredumpTime_sceKernelExitThread(0);
}

void GaikaiThreadImpl::onThreadStart()
{
	if (s_threadStartCb != NULL) {
		s_threadStartCb(m_owner);
	}
}

void GaikaiThreadImpl::onThreadEnd()
{
	if (s_threadEndCb != NULL) {
		s_threadEndCb(m_owner);
	}
}

GaikaiThread::GaikaiThread(const std::string &name, int priority, int affinity, int stackSize)
	: m_name(name)
	, m_priority(priority)
	, m_affinity(affinity)
	, m_stackSize(stackSize)
{
	m_impl = new GaikaiThreadImpl(this);
}

GaikaiThread::~GaikaiThread()
{
	delete m_impl;
}

void GaikaiThread::start(GaikaiRunnable *runnable)
{
	m_impl->start(runnable);
}

void GaikaiThread::start(void *(*func)(void *), void *arg)
{
	m_impl->start(func, arg);
}

void GaikaiThread::yield()
{
}

int GaikaiThread::join()
{
	return m_impl->join();
}

void GaikaiThread::exitThread()
{
	GaikaiThreadImpl::exitThread();
}

typedef void (*GaikaiThreadCallback)(GaikaiThread *);

static int s_startCallbackCount = 0;
static int s_endCallbackCount = 0;
static GaikaiThreadCallback s_startCallbacks[32];
static GaikaiThreadCallback s_endCallbacks[32];

static void invokeThreadCallbacks(GaikaiThreadCallback *callbacks, int count, GaikaiThread *thread)
{
	int called = 0;
	for (int i = 0; i < 32; ++i) {
		if (called >= count) {
			break;
		}
		if (callbacks[i] != NULL) {
			callbacks[i](thread);
			++called;
		}
	}
}

static void onThreadStartCallbacks(GaikaiThread *thread)
{
	invokeThreadCallbacks(s_startCallbacks, s_startCallbackCount, thread);
}

static void onThreadEndCallbacks(GaikaiThread *thread)
{
	invokeThreadCallbacks(s_endCallbacks, s_endCallbackCount, thread);
}

static void updateThreadCallbacks(GaikaiThreadCallback *callbacks, int *count, GaikaiThreadCallback cb, bool remove)
{
	if (remove) {
		int seen = 0;
		for (int i = 0; i < 32 && seen < *count; ++i) {
			if (callbacks[i] != NULL) {
				++seen;
			}
			if (callbacks[i] == cb) {
				callbacks[i] = NULL;
				--(*count);
				return;
			}
		}
	} else {
		if (*count < 32) {
			for (int i = 0; i < 32; ++i) {
				if (callbacks[i] == NULL) {
					callbacks[i] = cb;
					++(*count);
					return;
				}
			}
		}
	}
}

void GaikaiThread::registerStartCallback(void (*cb)(GaikaiThread *), bool remove)
{
	updateThreadCallbacks(s_startCallbacks, &s_startCallbackCount, cb, remove);
	GaikaiThreadImpl::setStartCallback(onThreadStartCallbacks);
}

void GaikaiThread::registerEndCallback(void (*cb)(GaikaiThread *), bool remove)
{
	updateThreadCallbacks(s_endCallbacks, &s_endCallbackCount, cb, remove);
	GaikaiThreadImpl::setEndCallback(onThreadEndCallbacks);
}

void GaikaiThread::setName(const std::string &name)
{
	m_name = name;
}

void gk_invoke_thread_callbacks(void (**callbacks)(void *), int count, void *arg)
{
	int invoked = 0;
	for (int i = 0; i < 32; ++i) {
		if (count <= invoked)
			break;
		if (callbacks[i] != NULL) {
			callbacks[i](arg);
			++invoked;
		}
	}
}
