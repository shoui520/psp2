#include "quick_signup_complete.h"
#include "quick_signup_app.h"
#include "quick_signup_task.h"
#include "quick_signup_country_scene.h"

void SignupCountryState::CreateScene()
{
	m_scene = new SignupCountryScene();
}

void SignupCompleteState::CreateScene()
{
	m_scene = new SignupCompleteScene();
}

QuickSignupScene::QuickSignupScene() : m_finishCallback(NULL), m_result(0x7FFFFFFF)
{
}

QuickSignupScene::~QuickSignupScene()
{
}

void QuickSignupScene::Start(Callback1<int32_t> *callback)
{
	m_finishCallback = callback;
}

void QuickSignupScene::Finish(void)
{
	if (SigninExtTaskIsRunning()) {
		SigninExtTaskCancel();
		return;
	}
	QuickSignupCloseAllDialogs();
	if (m_finishCallback != NULL) {
		Callback1<int32_t> *callback = m_finishCallback;
		m_finishCallback = NULL;
		callback->Invoke(m_result);
		delete callback;
	}
}

void QuickSignupScene::Abort(void)
{
	m_result = -2;
	Finish();
}
