#include "quick_signup_app.h"
#include "signin_ext_internal.h"

QuickSignupApp::QuickSignupApp()
	: m_finishCallback(NULL), m_state(NULL), m_result(0)
{
	QuickSignupEnvInit();
	QuickSignupBackgroundCreate();
}

QuickSignupApp::~QuickSignupApp()
{
	QuickSignupBackgroundDestroy();
	QuickSignupCloseAllPages();
	QuickSignupEnvTerm();
}

void QuickSignupApp::Start(Callback1<int32_t> *callback)
{
	m_finishCallback = callback;
	QuickSignupModelsInit();
	QuickSignupAccountCreate();
	m_state = new SignupInitState();
	Callback1<int32_t> *step = new MemberCallback1<QuickSignupApp, int32_t>(
		this, &QuickSignupApp::OnStateFinished);
	m_state->CreateScene();
	m_state->m_scene->Start(step);
}

void QuickSignupApp::Abort()
{
	if (m_state != NULL)
		m_state->m_scene->Abort();
}

void QuickSignupApp::OnStateFinished(int32_t result, void *)
{
	QuickSignupState *state = m_state;
	if (state->m_scene != NULL) {
		delete state->m_scene;
		state->m_scene = NULL;
	}
	QuickSignupState *next = state->Next(&result);
	delete m_state;
	m_state = next;

	if (m_state == NULL) {
		if (result == 1) {
			QuickSignupAccountDestroy();
			QuickSignupModelsTerm();
			Callback1<int32_t> *callback = m_finishCallback;
			if (callback != NULL) {
				m_finishCallback = NULL;
				callback->Invoke(m_result);
				delete callback;
			}
			return;
		}
		m_result = result;
		m_state = new SignupTermState();
	}

	Callback1<int32_t> *step = new MemberCallback1<QuickSignupApp, int32_t>(
		this, &QuickSignupApp::OnStateFinished);
	m_state->CreateScene();
	m_state->m_scene->Start(step);
}

QuickSignupState *SignupInitState::Next(int32_t *result)
{
	return *result == 0 ? new SignupCountryState() : NULL;
}

QuickSignupState *SignupCountryState::Next(int32_t *result)
{
	return *result == 0 ? new SignupCompleteState() : NULL;
}

QuickSignupState *SignupCompleteState::Next(int32_t *result)
{
	return *result == 0 ? new SignupTermState() : NULL;
}

QuickSignupState *SignupTermState::Next(int32_t *)
{
	return NULL;
}
