#include "quick_signup_app.h"
#include "quick_signup_task.h"
#include "quick_signup_model.h"

class SignupInitScene : public QuickSignupScene {
public:
	virtual ~SignupInitScene() {}
	virtual void Start(Callback1<int32_t> *callback);
	void OnClockComplete(int32_t result, void *userData);
	void StartCommerce();
	void OnCommerceComplete(int32_t result, void *userData);
	void GetCountryList();
	void OnCountryListDone(int32_t result, void *userData);
	void LoadPreferences();
	void OnPreferencesLoaded(int32_t result, void *userData);
	void OnErrorClosed(void *userData);
	void OnRetry(int32_t result, void *userData);
};

void SignupInitState::CreateScene()
{
	m_scene = new SignupInitScene();
}

void SignupInitScene::Start(Callback1<int32_t> *callback)
{
	QuickSignupScene::Start(callback);
	QuickSignupPopupShow(0, NULL, NULL, NULL);
	QuickSignupStartClockTask(new QuickSignupTaskCallback<SignupInitScene>(
		this, &SignupInitScene::OnClockComplete));
}

void SignupInitScene::StartCommerce()
{
	Callback1<int32_t> *callback = new QuickSignupTaskCallback<SignupInitScene>(
		this, &SignupInitScene::OnCommerceComplete);
	SigninExtTaskStart(new QuickSignupCommerceInitTask(callback));
}

void SignupInitScene::OnClockComplete(int32_t result, void *)
{
	if (result < 0) {
		QuickSignupErrorShow(result, NULL,
			new MemberCallback0<SignupInitScene>(this, &SignupInitScene::OnErrorClosed));
		return;
	}

	if (g_signupAccount != NULL) {
		SignupBirthDate date = g_signupAccount->m_birthDate;
		date.SetRange(0, -1, -1);
		g_signupAccount->m_birthDate.CopyFrom(date);
	}
	StartCommerce();
}

void SignupInitScene::OnCommerceComplete(int32_t result, void *)
{
	if (result < 0) {
		QuickSignupErrorShow(result, NULL,
			new MemberCallback0<SignupInitScene>(this, &SignupInitScene::OnErrorClosed));
		return;
	}
	GetCountryList();
}

void SignupInitScene::GetCountryList()
{
	Callback1<int32_t> *callback = new QuickSignupTaskCallback<SignupInitScene>(
		this, &SignupInitScene::OnCountryListDone);
	SigninExtTaskStart(new Commerce2GetCountryListTask(callback));
}

void SignupInitScene::OnCountryListDone(int32_t result, void *)
{
	if (result < 0) {
		QuickSignupErrorShow(result, NULL,
			new MemberCallback0<SignupInitScene>(this, &SignupInitScene::OnErrorClosed));
		return;
	}
	LoadPreferences();
}


void SignupInitScene::OnErrorClosed(void *)
{
	QuickSignupPopupShow(1, NULL, NULL,
		new MemberCallback1<SignupInitScene, int32_t>(this, &SignupInitScene::OnRetry));
}

void SignupInitScene::OnRetry(int32_t result, void *)
{
	if (result == -1) {
		m_result = -1;
		Finish();
		return;
	}
	QuickSignupPopupShow(0, NULL, NULL, NULL);
	QuickSignupStartClockTask(new QuickSignupTaskCallback<SignupInitScene>(
		this, &SignupInitScene::OnClockComplete));
}

void SignupInitScene::LoadPreferences()
{
	Callback1<int32_t> *callback = new QuickSignupTaskCallback<SignupInitScene>(
		this, &SignupInitScene::OnPreferencesLoaded);
	SigninExtTaskStart(new SignupPreferencesTask(callback));
}

void SignupInitScene::OnPreferencesLoaded(int32_t result, void *)
{
	if (result < 0) {
		QuickSignupErrorShow(result, NULL,
			new MemberCallback0<SignupInitScene>(this, &SignupInitScene::OnErrorClosed));
		return;
	}
	QuickSignupPopupClose(-2);
	SigninExtPlayCommonSE(0);
	m_result = 0;
	Finish();
}
