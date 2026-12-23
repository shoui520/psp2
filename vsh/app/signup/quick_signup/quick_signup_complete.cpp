#include "quick_signup_complete.h"
#include "quick_signup_internal.h"
#include "quick_signup_model.h"
#include <widget/w_scene.h>
#include "msg_dialog_util.h"

using namespace paf;

SignupCompleteScene::SignupCompleteScene() : SignupPageBase(IDParam(0x6CD7E7B8U))
{
}

void SignupCompleteScene::OnCreate()
{
	m_header.Init(m_scene, IDParam(0x61816B53U));
	m_footer.Init(m_scene, new MemberCallback1<SignupCompleteScene, int32_t>(
		this, &SignupCompleteScene::OnButtonPressed));
	m_footer.SetButtonVisible(1, true);
	m_footer.SetNextLabel(IDParam(0x805BECA6U));

	QuickSignupAccount *account = g_signupAccount;
	wstring message = MsgDialogFormat(QuickSignupGetString(IDParam(0x05885930U)), account->m_onlineId.m_buf);
	m_scene->FindChild(IDParam(0x19F34EE1U), 0)->SetString(message);
}

void SignupCompleteScene::SetupCloseTransition()
{
	if (m_result != 0) {
		SignupPageBase::SetupCloseTransition();
		return;
	}
	g_signupTransitionMode = 1;
	SigninExtPlayCommonSE(0);
}
