#pragma once

#include <stdint.h>

template <typename A1> class Callback1;

class QuickSignupScene {
public:
	QuickSignupScene();
	virtual ~QuickSignupScene();
	virtual void Start(Callback1<int32_t> *callback);
	virtual void Finish();
	virtual void Abort();

	Callback1<int32_t> *m_finishCallback;
	int32_t m_result;
};

class QuickSignupState {
public:
	QuickSignupState() : m_scene(0) {}
	virtual ~QuickSignupState() {}
	virtual void CreateScene() = 0;
	virtual QuickSignupState *Next(int32_t *result) = 0;

	QuickSignupScene *m_scene;
};

class QuickSignupApp {
public:
	QuickSignupApp();
	virtual ~QuickSignupApp();
	void Start(Callback1<int32_t> *callback);
	void Abort();
	void OnStateFinished(int32_t result, void *userData);

private:
	Callback1<int32_t> *m_finishCallback;
	QuickSignupState *m_state;
	int32_t m_result;
};

class SignupInitState : public QuickSignupState {
public:
	virtual void CreateScene();
	virtual QuickSignupState *Next(int32_t *result);
};

class SignupCountryState : public QuickSignupState {
public:
	virtual void CreateScene();
	virtual QuickSignupState *Next(int32_t *result);
};

class SignupCompleteState : public QuickSignupState {
public:
	virtual void CreateScene();
	virtual QuickSignupState *Next(int32_t *result);
};

class SignupTermState : public QuickSignupState {
public:
	virtual void CreateScene();
	virtual QuickSignupState *Next(int32_t *result);
};

void QuickSignupSetLanguageId(int32_t locale);
int32_t QuickSignupGetSystemLocale();
void QuickSignupEnvInit();
void QuickSignupEnvTerm();
void QuickSignupBackgroundCreate();
void QuickSignupBackgroundDestroy();
void QuickSignupCloseAllPages();
void QuickSignupModelsInit();
void QuickSignupModelsTerm();
void QuickSignupAccountCreate();
void QuickSignupAccountDestroy();
