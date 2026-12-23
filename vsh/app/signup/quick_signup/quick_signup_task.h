#pragma once

#include "signin_ext_internal.h"
#include "quick_signup_dialog.h"

paf::job::JobQueue *QuickSignupGetJobQueue();
void *QuickSignupAlloc(SceSize size);
void QuickSignupFree(void *ptr);

class QuickSignupCommerceInitTask : public JobTask {
public:
	explicit QuickSignupCommerceInitTask(Callback1<int32_t> *callback);
	virtual ~QuickSignupCommerceInitTask() {}
	virtual int32_t Run();
};

class QuickSignupCommerceTermTask : public JobTask {
public:
	explicit QuickSignupCommerceTermTask(Callback1<int32_t> *callback);
	virtual ~QuickSignupCommerceTermTask() {}
	virtual int32_t Run();
};

template <typename Scene>
class QuickSignupTaskCallback : public Callback1<int32_t> {
public:
	typedef void (Scene::*Method)(int32_t, void *);

	QuickSignupTaskCallback(Scene *scene, Method method, void *userData = NULL)
		: m_scene(scene), m_method(method), m_userData(userData)
	{
	}

	virtual ~QuickSignupTaskCallback() {}

	virtual void Invoke(int32_t result)
	{
		if (m_scene->m_result != 0x7FFFFFFF) {
			m_scene->Finish();
			return;
		}
		if (result == -1) {
			QuickSignupPopupClose(-2);
			return;
		}
		if (m_scene != NULL && m_method != NULL)
			(m_scene->*m_method)(result, m_userData);
	}

	Scene *m_scene;
	Method m_method;
	void *m_userData;
};

void QuickSignupStartClockTask(Callback1<int32_t> *callback);

class SignupRegTask : public JobTask {
public:
	explicit SignupRegTask(Callback1<int32_t> *callback);
	virtual ~SignupRegTask();
};

class SignupPreferencesTask : public SignupRegTask {
public:
	explicit SignupPreferencesTask(Callback1<int32_t> *callback) : SignupRegTask(callback) {}
	virtual ~SignupPreferencesTask() {}
	virtual int32_t Run();
};

class SignupCreateAccountTask : public JobTask {
public:
	explicit SignupCreateAccountTask(Callback1<int32_t> *callback);
	virtual ~SignupCreateAccountTask() {}
	virtual int32_t Run();
	virtual void Cancel();
	virtual void OnComplete(int32_t result);

private:
	static int32_t Random();
	char *m_password;
	SceSize m_recvSize;
};

class SignupRegisterAccountTask : public SignupRegTask {
public:
	SignupRegisterAccountTask(Callback1<int32_t> *callback, const paf::string &signInId,
				  const paf::string &password, const paf::string &onlineId, uint64_t accountId)
		: SignupRegTask(callback), m_signInId(signInId), m_password(password), m_onlineId(onlineId),
		  m_accountId(accountId)
	{
	}
	virtual ~SignupRegisterAccountTask() {}
	virtual int32_t Run();

private:
	paf::string m_signInId;
	paf::string m_password;
	paf::string m_onlineId;
	uint64_t m_accountId;
};
