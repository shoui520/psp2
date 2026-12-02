/*
 * ChangePasscodeController: 3-step verify current, enter new, confirm new
 * passcode flow (0x81000A3C..0x81000DA4).
 */
#include <stddef.h>
#include <stdint.h>
#include <std/string.h>
#include "auth_plugin.h"

using namespace paf;

ChangePasscodeController::ChangePasscodeController(AuthView *view, PasscodeModel *model,
						   AuthPluginListener *listener, int32_t priority)
	: AuthController(view, model, listener, priority), m_step(0)
{
}

ChangePasscodeController::~ChangePasscodeController()
{
}

void ChangePasscodeController::OnErrorDismissed(int32_t dialogId)
{
	CloseErrorDialog(dialogId);
	m_view->SetPrompt(wstring(GetPrompt()));
}

void ChangePasscodeController::OnSubmit(const string &input)
{
	if (m_step == 0) {
		if (m_model->Verify(input) != 0) {
			ShowErrorDialog(IDParam((uint32_t)0x386AFA71), L"");
			m_step = 0;
		} else {
			++m_step;
			m_view->SetPrompt(wstring(GetPrompt()));
		}
	} else if (m_step == 1) {
		m_newPasscode = input;
		++m_step;
		m_view->SetPrompt(wstring(GetPrompt()));
	} else if (m_step == 2) {
		if (sce_paf_strcmp(m_newPasscode.c_str(), input.c_str()) != 0) {
			ShowErrorDialog(IDParam((uint32_t)0xD7729D8F), L"");
			m_step = 1;
		} else {
			if (m_model->Save(input) != 0)
				Finish(-1);
			else
				Finish(0);
			m_step = 0;
		}
	}
}

int32_t ChangePasscodeController::CheckPrecondition()
{
	int32_t ret = -3;

	if (m_model->IsSet() == true)
		ret = 0;
	return ret;
}

const wchar_t *ChangePasscodeController::GetPrompt()
{
	const wchar_t *ret = L"";

	switch (m_step) {
	case 0:
		ret = m_model->GetCurrentPasscodePrompt();
		break;
	case 1:
		ret = m_model->GetNewPasscodePrompt();
		break;
	case 2:
		ret = m_model->GetConfirmNewPrompt();
		break;
	default:
		break;
	}
	return ret;
}
