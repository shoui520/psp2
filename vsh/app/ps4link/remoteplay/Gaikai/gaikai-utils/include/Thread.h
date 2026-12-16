#ifndef GAIKAI_UTILS_THREAD_H
#define GAIKAI_UTILS_THREAD_H

#include <kernel.h>
#include <string>

class GaikaiRunnable {
public:
	virtual ~GaikaiRunnable() {}
	virtual void run() = 0;
};

class GaikaiThread;

class GaikaiThreadImpl {
public:
	explicit GaikaiThreadImpl(GaikaiThread *owner);
	virtual ~GaikaiThreadImpl();

	void start(GaikaiRunnable *runnable);
	void start(void *(*func)(void *), void *arg);
	int join();
	static void setStartCallback(void (*cb)(GaikaiThread *));
	static void setEndCallback(void (*cb)(GaikaiThread *));
	static void exitThread();
	void onThreadStart();
	void onThreadEnd();

	GaikaiThread *m_owner;
	GaikaiRunnable *m_runnable;
	void *(*m_func)(void *);
	void *m_arg;
	SceUID m_threadId;
};

class GaikaiThread {
public:
	GaikaiThread(const std::string &name, int priority, int affinity, int stackSize);
	virtual ~GaikaiThread();

	void start(GaikaiRunnable *runnable);
	void start(void *(*func)(void *), void *arg);
	void yield();
	void setName(const std::string &name);
	int join();
	static void exitThread();
	static void registerStartCallback(void (*cb)(GaikaiThread *), bool remove);
	static void registerEndCallback(void (*cb)(GaikaiThread *), bool remove);

	GaikaiThreadImpl *m_impl;
	std::string m_name;
	int m_priority;
	int m_affinity;
	int m_stackSize;
};

#endif
