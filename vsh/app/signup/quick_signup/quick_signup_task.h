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
