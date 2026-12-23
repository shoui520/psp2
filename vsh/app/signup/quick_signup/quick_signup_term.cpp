#include "quick_signup_app.h"
#include "quick_signup_task.h"

class SignupTermScene : public QuickSignupScene {
public:
	virtual ~SignupTermScene() {}
	virtual void Start(Callback1<int32_t> *callback);
	virtual void Abort();
	void OnComplete(int32_t result, void *userData);
};

void SignupTermState::CreateScene()
{
	m_scene = new SignupTermScene();
}

void SignupTermScene::Start(Callback1<int32_t> *callback)
{
	QuickSignupScene::Start(callback);
	Callback1<int32_t> *completion =
		new QuickSignupTaskCallback<SignupTermScene>(this, &SignupTermScene::OnComplete);
	SigninExtTaskStart(new QuickSignupCommerceTermTask(completion));
}

void SignupTermScene::Abort()
{
}

void SignupTermScene::OnComplete(int32_t, void *)
{
	m_result = 1;
	Finish();
}
