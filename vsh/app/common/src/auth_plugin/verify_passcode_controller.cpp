/*
 * VerifyPasscodeController: verifies an existing passcode with optional
 * screen-lock attempt counting and 60-minute lockout (0x81000DA4..0x81001070).
 */
#include <stddef.h>
#include <stdint.h>
#include <std/stdio.h>
#include "auth_plugin.h"

using namespace paf;

VerifyPasscodeController::VerifyPasscodeController(AuthView *view, PasscodeModel *model,
						   AuthPluginListener *listener, int32_t priority)
	: AuthController(view, model, listener, priority), m_trackLockout(false)
{
}

VerifyPasscodeController::~VerifyPasscodeController()
{
}

void VerifyPasscodeController::EnableLockoutTracking()
{
	m_trackLockout = true;
}

void VerifyPasscodeController::OnErrorDismissed(int32_t dialogId)
{
	CloseErrorDialog(dialogId);
	if (m_model->GetTimesLeft() != 0)
		m_view->SetPrompt(wstring(GetPrompt()));
	else
		Finish(4);
}

void VerifyPasscodeController::OnSubmit(const string &input)
{
	if (m_model->Verify(input) != 0) {
		if (m_trackLockout) {
			m_model->DecrementTimesLeft();
			int32_t left = m_model->GetTimesLeft();
			if (left <= 0) {
				m_model->SetLockout();
				ShowErrorDialog(IDParam((uint32_t)0x4BA5296B), L"");
			} else {
				wchar_t buf[4] = { 0 };
				sce_paf_swprintf(buf, 4, L"%d", left);
				ShowErrorDialog(IDParam((uint32_t)0xA07755BF), buf);
			}
		} else {
			ShowErrorDialog(IDParam((uint32_t)0x386AFA71), L"");
		}
	} else {
		if (m_trackLockout)
			m_model->ResetAttempts();
		Finish(0);
	}
}

int32_t VerifyPasscodeController::CheckPrecondition()
{
	int32_t ret = -3;

	if (m_model->IsSet() == true)
		ret = 0;
	return ret;
}

const wchar_t *VerifyPasscodeController::GetPrompt()
{
	return m_model->GetVerifyPrompt();
}
