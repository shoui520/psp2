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

#define SIGNUP_ERROR_NOMEM		static_cast<int32_t>(0x80AF0022U)
#define SIGNUP_ERROR_HTTP_STATUS	static_cast<int32_t>(0x81000009U)
#define SIGNUP_ERROR_BUSY		static_cast<int32_t>(0x80AF0021U)
#define SIGNUP_ERROR_NO_PARSER	static_cast<int32_t>(0x80AF0001U)
#define SIGNUP_ERR_COMMERCE_SESSION_EXPIRED	static_cast<int32_t>(0x80551005U)

void SignupCommonDialogDismiss(int32_t result);
void SignupEventRefreshSessionId();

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
class SignupCallback3 {
public:
	virtual ~SignupCallback3() {}
	virtual void Invoke(FirstT value1, SecondT value2, const ThirdT &value3) = 0;
};

template <typename Ret, typename FirstT, typename SecondT, typename ThirdT>
class SignupFuncCallback3 {
public:
	virtual ~SignupFuncCallback3() {}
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

/* Scene helper callbacks: some UI helpers hand out their own derived callback
   type (distinct D1/D0 vtable, base MemberCallback Invoke) */
template <typename Obj>
class SignupPopupResultCallback : public MemberCallback1<Obj, int32_t> {
public:
	typedef typename MemberCallback1<Obj, int32_t>::Method Method;

	SignupPopupResultCallback(Obj *obj, Method method, void *arg = NULL)
		: MemberCallback1<Obj, int32_t>(obj, method, arg)
	{
	}

	virtual ~SignupPopupResultCallback() {}
};

template <typename Obj>
class SignupRowSelectCallback : public MemberCallback1<Obj, int32_t> {
public:
	typedef typename MemberCallback1<Obj, int32_t>::Method Method;

	SignupRowSelectCallback(Obj *obj, Method method, void *arg = NULL)
		: MemberCallback1<Obj, int32_t>(obj, method, arg)
	{
	}

	virtual ~SignupRowSelectCallback() {}
};

template <typename Obj>
class SignupInputTextCallback : public MemberCallback1<Obj, const wchar_t *> {
public:
	typedef typename MemberCallback1<Obj, const wchar_t *>::Method Method;

	SignupInputTextCallback(Obj *obj, Method method, void *arg = NULL)
		: MemberCallback1<Obj, const wchar_t *>(obj, method, arg)
	{
	}

	virtual ~SignupInputTextCallback() {}
};

template <typename Obj>
class SignupRichTextStatusCallback : public MemberCallback1<Obj, int32_t> {
public:
	typedef typename MemberCallback1<Obj, int32_t>::Method Method;

	SignupRichTextStatusCallback(Obj *obj, Method method, void *arg = NULL)
		: MemberCallback1<Obj, int32_t>(obj, method, arg)
	{
	}

	virtual ~SignupRichTextStatusCallback() {}
};

template <typename Obj>
class SignupNavBarCallback : public MemberCallback1<Obj, int32_t> {
public:
	typedef typename MemberCallback1<Obj, int32_t>::Method Method;

	SignupNavBarCallback(Obj *obj, Method method, void *arg = NULL)
		: MemberCallback1<Obj, int32_t>(obj, method, arg)
	{
	}

	virtual ~SignupNavBarCallback() {}
};

template <typename Obj>
class SignupEmailVerifyCallback : public MemberCallback1<Obj, int32_t> {
public:
	typedef typename MemberCallback1<Obj, int32_t>::Method Method;

	SignupEmailVerifyCallback(Obj *obj, Method method, void *arg = NULL)
		: MemberCallback1<Obj, int32_t>(obj, method, arg)
	{
	}

	virtual ~SignupEmailVerifyCallback() {}
};

template <typename Obj>
class SignupLegalFetchCallback : public MemberCallback1<Obj, int32_t> {
public:
	typedef typename MemberCallback1<Obj, int32_t>::Method Method;

	SignupLegalFetchCallback(Obj *obj, Method method, void *arg = NULL)
		: MemberCallback1<Obj, int32_t>(obj, method, arg)
	{
	}

	virtual ~SignupLegalFetchCallback() {}
};

template <typename Obj>
class SignupCvvCallback : public MemberCallback1<Obj, const wchar_t *> {
public:
	typedef typename MemberCallback1<Obj, const wchar_t *>::Method Method;

	SignupCvvCallback(Obj *obj, Method method, void *arg = NULL)
		: MemberCallback1<Obj, const wchar_t *>(obj, method, arg)
	{
	}

	virtual ~SignupCvvCallback() {}
};

template <typename Obj>
class SignupIssueCallback : public MemberCallback1<Obj, const wchar_t *> {
public:
	typedef typename MemberCallback1<Obj, const wchar_t *>::Method Method;

	SignupIssueCallback(Obj *obj, Method method, void *arg = NULL)
		: MemberCallback1<Obj, const wchar_t *>(obj, method, arg)
	{
	}

	virtual ~SignupIssueCallback() {}
};

template <typename Obj>
class SignupEventEnqueuedCallback : public MemberCallback0<Obj> {
public:
	typedef typename MemberCallback0<Obj>::Method Method;

	SignupEventEnqueuedCallback(Obj *obj, Method method, void *arg = NULL)
		: MemberCallback0<Obj>(obj, method, arg)
	{
	}

	virtual ~SignupEventEnqueuedCallback() {}
};

template <typename Obj>
class SignupAddressLookupCallback : public MemberCallback0<Obj> {
public:
	typedef typename MemberCallback0<Obj>::Method Method;

	SignupAddressLookupCallback(Obj *obj, Method method, void *arg = NULL)
		: MemberCallback0<Obj>(obj, method, arg)
	{
	}

	virtual ~SignupAddressLookupCallback() {}
};

/* Standalone Callback2 wrappers (each family has its own abstract base) */
class SignupFullNameRowCallbackBase {
public:
	virtual ~SignupFullNameRowCallbackBase() {}
	virtual void Invoke(int32_t value1, const wchar_t *value2) = 0;
};

class SignupAddressTextCallbackBase {
public:
	virtual ~SignupAddressTextCallbackBase() {}
	virtual void Invoke(int32_t value1, const wchar_t *value2) = 0;
};

class SignupAddressListCallbackBase {
public:
	virtual ~SignupAddressListCallbackBase() {}
	virtual void Invoke(int32_t value1, int32_t value2) = 0;
};

class SignupCardTextCallbackBase {
public:
	virtual ~SignupCardTextCallbackBase() {}
	virtual void Invoke(int32_t value1, const wchar_t *value2) = 0;
};

template <typename Obj>
class SignupPasswordRowCallback : public Callback2<int32_t, const wchar_t *> {
public:
	typedef void (Obj::*Method)(int32_t, const wchar_t *, void *);

	SignupPasswordRowCallback(Obj *obj, Method method, void *arg = NULL)
		: m_obj(obj), m_method(method), m_arg(arg)
	{
	}

	virtual ~SignupPasswordRowCallback() {}

	virtual void Invoke(int32_t value1, const wchar_t *value2)
	{
		if (m_obj != NULL && m_method != NULL)
			(m_obj->*m_method)(value1, value2, m_arg);
	}

	Obj *m_obj;
	Method m_method;
	void *m_arg;
};

template <typename Obj>
class SignupFullNameRowCallback : public SignupFullNameRowCallbackBase {
public:
	typedef void (Obj::*Method)(int32_t, const wchar_t *, void *);

	SignupFullNameRowCallback(Obj *obj, Method method, void *arg = NULL)
		: m_obj(obj), m_method(method), m_arg(arg)
	{
	}

	virtual ~SignupFullNameRowCallback() {}

	virtual void Invoke(int32_t value1, const wchar_t *value2)
	{
		if (m_obj != NULL && m_method != NULL)
			(m_obj->*m_method)(value1, value2, m_arg);
	}

	Obj *m_obj;
	Method m_method;
	void *m_arg;
};

template <typename Obj>
class SignupAddressTextCallback : public SignupAddressTextCallbackBase {
public:
	typedef void (Obj::*Method)(int32_t, const wchar_t *, void *);

	SignupAddressTextCallback(Obj *obj, Method method, void *arg = NULL)
		: m_obj(obj), m_method(method), m_arg(arg)
	{
	}

	virtual ~SignupAddressTextCallback() {}

	virtual void Invoke(int32_t value1, const wchar_t *value2)
	{
		if (m_obj != NULL && m_method != NULL)
			(m_obj->*m_method)(value1, value2, m_arg);
	}

	Obj *m_obj;
	Method m_method;
	void *m_arg;
};

template <typename Obj>
class SignupAddressListCallback : public SignupAddressListCallbackBase {
public:
	typedef void (Obj::*Method)(int32_t, int32_t, void *);

	SignupAddressListCallback(Obj *obj, Method method, void *arg = NULL)
		: m_obj(obj), m_method(method), m_arg(arg)
	{
	}

	virtual ~SignupAddressListCallback() {}

	virtual void Invoke(int32_t value1, int32_t value2)
	{
		if (m_obj != NULL && m_method != NULL)
			(m_obj->*m_method)(value1, value2, m_arg);
	}

	Obj *m_obj;
	Method m_method;
	void *m_arg;
};

template <typename Obj>
class SignupCardTextCallback : public SignupCardTextCallbackBase {
public:
	typedef void (Obj::*Method)(int32_t, const wchar_t *, void *);

	SignupCardTextCallback(Obj *obj, Method method, void *arg = NULL)
		: m_obj(obj), m_method(method), m_arg(arg)
	{
	}

	virtual ~SignupCardTextCallback() {}

	virtual void Invoke(int32_t value1, const wchar_t *value2)
	{
		if (m_obj != NULL && m_method != NULL)
			(m_obj->*m_method)(value1, value2, m_arg);
	}

	Obj *m_obj;
	Method m_method;
	void *m_arg;
};

/* Task result callback: handles completed scenes, cancel and session expiration */
template <typename Scene>
class SignupSceneTaskCallback : public Callback1<int32_t> {
public:
	typedef void (Scene::*Method)(int32_t, void *);

	SignupSceneTaskCallback(Scene *scene, Method method, void *userData = NULL)
		: m_scene(scene), m_method(method), m_userData(userData)
	{
	}

	virtual ~SignupSceneTaskCallback() {}

	virtual void Invoke(int32_t result)
	{
		if (m_scene->m_result != 0x7FFFFFFF) {
			m_scene->Finish();
			return;
		}
		if (result == -1) {
			SignupCommonDialogDismiss(-2);
			return;
		}
		if (result == SIGNUP_ERR_COMMERCE_SESSION_EXPIRED) {
			SignupEventRefreshSessionId();
			m_scene->OnSessionExpired();
			return;
		}
		if (m_scene != NULL && m_method != NULL)
			(m_scene->*m_method)(result, m_userData);
	}

	Scene *m_scene;
	Method m_method;
	void *m_userData;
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
class MemberCallback3 : public SignupCallback3<FirstT, SecondT, ThirdT> {
public:
	typedef void (Obj::*Method)(FirstT, SecondT, const ThirdT &, UserArg);

	MemberCallback3(Obj *obj, Method method, UserArg arg = (UserArg)0)
		: m_obj(obj), m_method(method), m_arg(arg)
	{
	}

	virtual ~MemberCallback3() {}

	virtual void Invoke(FirstT value1, SecondT value2, const ThirdT &value3)
	{
		if (m_obj != NULL && m_method != NULL)
			(m_obj->*m_method)(value1, value2, value3, m_arg);
	}

	Obj *m_obj;
	Method m_method;
	UserArg m_arg;
};

template <typename Obj, typename Ret, typename FirstT, typename SecondT, typename ThirdT, typename UserArg = void *>
class MemberFuncCallback3 : public SignupFuncCallback3<Ret, FirstT, SecondT, ThirdT> {
public:
	typedef Ret (Obj::*Method)(FirstT, SecondT, ThirdT, UserArg);

	MemberFuncCallback3(Obj *obj, Method method, UserArg arg = (UserArg)0)
		: m_obj(obj), m_method(method), m_arg(arg)
	{
	}

	virtual ~MemberFuncCallback3() {}

	virtual Ret Invoke(FirstT value1, SecondT value2, ThirdT value3)
	{
		if (m_obj != NULL && m_method != NULL)
			return (m_obj->*m_method)(value1, value2, value3, m_arg);
		return Ret();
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

typedef SignupCallback3<const char *, int32_t, paf::intrusive_ptr<paf::graph::Surface> >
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
