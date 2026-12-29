#pragma once

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <buffer/buffer.h>
#include <common/shared_ptr.h>
#include <graphics/surface/surface.h>
#include <graphics/surface/surface_pool.h>
#include <job/job.h>
#include <std/string>
#include <thread/thread.h>

#define SIGNUP_ERROR_NOMEM		(-2136014847)	/* 0x80AF0001 */
#define SIGNUP_ERROR_HTTP_STATUS	(-2136014846)	/* 0x80AF0002 */
#define SIGNUP_ERROR_BUSY		(-2136014815)	/* 0x80AF0021 */

class Callback0 {
public:
	virtual ~Callback0() {}
	virtual void Invoke() = 0;
};

template <typename FirstT>
class Callback1 {
public:
	virtual ~Callback1() {}
	virtual void Invoke(FirstT value1) = 0;
};

template <typename FirstT, typename SecondT>
class Callback2 {
public:
	virtual ~Callback2() {}
	virtual void Invoke(FirstT value1, SecondT value2) = 0;
};

template <typename FirstT, typename SecondT, typename ThirdT>
class Callback3 {
public:
	virtual ~Callback3() {}
	virtual void Invoke(FirstT value1, SecondT value2, ThirdT value3) = 0;
};

template <typename Ret, typename FirstT, typename SecondT, typename ThirdT>
class FuncCallback3 {
public:
	virtual ~FuncCallback3() {}
	virtual Ret Invoke(FirstT value1, SecondT value2, ThirdT value3) = 0;
};

template <typename Obj, typename UserArg = void *>
class MemberCallback0 : public Callback0 {
public:
	typedef void (Obj::*Method)(UserArg);

	MemberCallback0(Obj *obj, Method method, UserArg arg = (UserArg)0)
		: m_obj(obj), m_method(method), m_arg(arg)
	{
	}

	virtual ~MemberCallback0() {}

	virtual void Invoke()
	{
		if (m_obj != NULL && m_method != NULL)
			(m_obj->*m_method)(m_arg);
	}

	Obj *m_obj;
	Method m_method;
	UserArg m_arg;
};

template <typename Obj, typename FirstT, typename UserArg = void *>
class MemberCallback1 : public Callback1<FirstT> {
public:
	typedef void (Obj::*Method)(FirstT, UserArg);

	MemberCallback1(Obj *obj, Method method, UserArg arg = (UserArg)0)
		: m_obj(obj), m_method(method), m_arg(arg)
	{
	}

	virtual ~MemberCallback1() {}

	virtual void Invoke(FirstT value1)
	{
		if (m_obj != NULL && m_method != NULL)
			(m_obj->*m_method)(value1, m_arg);
	}

	Obj *m_obj;
	Method m_method;
	UserArg m_arg;
};

template <typename Obj, typename FirstT, typename SecondT, typename UserArg = void *>
class MemberCallback2 : public Callback2<FirstT, SecondT> {
public:
	typedef void (Obj::*Method)(FirstT, SecondT, UserArg);

	MemberCallback2(Obj *obj, Method method, UserArg arg = (UserArg)0)
		: m_obj(obj), m_method(method), m_arg(arg)
	{
	}

	virtual ~MemberCallback2() {}

	virtual void Invoke(FirstT value1, SecondT value2)
	{
		if (m_obj != NULL && m_method != NULL)
			(m_obj->*m_method)(value1, value2, m_arg);
	}

	Obj *m_obj;
	Method m_method;
	UserArg m_arg;
};

template <typename Obj, typename FirstT, typename SecondT, typename ThirdT, typename UserArg = void *>
class MemberCallback3 : public Callback3<FirstT, SecondT, ThirdT> {
public:
	typedef void (Obj::*Method)(FirstT, SecondT, ThirdT, UserArg);

	MemberCallback3(Obj *obj, Method method, UserArg arg = (UserArg)0)
		: m_obj(obj), m_method(method), m_arg(arg)
	{
	}

	virtual ~MemberCallback3() {}

	virtual void Invoke(FirstT value1, SecondT value2, ThirdT value3)
	{
		if (m_obj != NULL && m_method != NULL)
			(m_obj->*m_method)(value1, value2, value3, m_arg);
	}

	Obj *m_obj;
	Method m_method;
	UserArg m_arg;
};

template <typename Obj, typename Ret, typename FirstT, typename SecondT, typename ThirdT, typename UserArg = void *>
class MemberFuncCallback3 : public FuncCallback3<Ret, FirstT, SecondT, ThirdT> {
public:
	typedef Ret (Obj::*Method)(FirstT, SecondT, ThirdT, UserArg);

	MemberFuncCallback3(Obj *obj, Method method, UserArg arg = (UserArg)0)
		: m_obj(obj), m_method(method), m_arg(arg)
	{
	}

	virtual ~MemberFuncCallback3() {}

	virtual Ret Invoke(FirstT value1, SecondT value2, ThirdT value3)
	{
		return (m_obj->*m_method)(value1, value2, value3, m_arg);
	}

	Obj *m_obj;
	Method m_method;
	UserArg m_arg;
};

class SignupPowerTickGuard {
public:
	SignupPowerTickGuard();
	virtual ~SignupPowerTickGuard();
	void Enable();
	void Disable();
	static void OnTick(void *userData);

private:
	bool m_registered;
};

class SignupTaskBase {
public:
	explicit SignupTaskBase(Callback1<int32_t> *callback);
	virtual ~SignupTaskBase();
	virtual void Start() = 0;
	virtual void Abort() = 0;
	virtual void Complete(int32_t result);
	virtual void OnComplete(int32_t result);

protected:
	Callback1<int32_t> *m_callback;
};

class SignupJobTask : public SignupTaskBase, public paf::job::JobItem {
public:
	SignupJobTask(paf::job::JobQueue *queue, Callback1<int32_t> *callback, const char *name);
	virtual ~SignupJobTask();
	virtual void Start();
	virtual void Abort();
	virtual void Complete(int32_t result);
	virtual void Finish(int32_t result);

protected:
	paf::job::JobQueue *m_jobQueue;
};

void SignupJobQueueInit();
void SignupJobQueueTerm();
void *SignupMalloc(SceSize size);
void SignupFree(void *ptr);
paf::common::SharedPtr<paf::HeapAllocBuffer> SignupAllocBuffer(SceSize size);
paf::graph::SurfacePool *SignupGetSurfacePool();
paf::job::JobQueue *SignupGetJobQueue();

void SignupEventManagerCreate();
void SignupEventManagerDestroy();
void SignupEventSend(int32_t eventId, const paf::string &extraParams);
void SignupEventCancelAll();
void SignupEventEnqueueCallback(Callback0 *callback);
void SignupEventRefreshSessionId();
bool SignupEventIsBusy();

typedef Callback3<const char *, int32_t, paf::intrusive_ptr<paf::graph::Surface> >
	SignupImageLoadCallback;

struct SignupImageExtentRequest {
	int32_t width;
	int32_t height;
};

void SignupImageManagerCreate(paf::graph::SurfacePool *pool);
void SignupImageManagerDestroy();
void SignupImageRequest(const char *url, SignupImageLoadCallback *callback,
			const SignupImageExtentRequest *extent);
void SignupImageCancelAll(Callback0 *onCanceled);
void SignupImageClearAll();

void SignupPlayCommonSE(int32_t index, float volume);
bool SignupTaskIsRunning();
void SignupTaskCancel();
void SignupTaskStart(SignupTaskBase *task);
