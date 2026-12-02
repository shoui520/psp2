/*
 * SetPasscodeController: 2-step enter new and confirm new passcode flow
 * (0x81001070..0x810012E4).
 */
#include <stddef.h>
#include <stdint.h>
#include <std/string.h>
#include "auth_plugin.h"

using namespace paf;

SetPasscodeController::SetPasscodeController(AuthView *view, PasscodeModel *model,
					     AuthPluginListener *listener, int32_t priority)
	: AuthController(view, model, listener, priority), m_step(0)
{
}

SetPasscodeController::~SetPasscodeController()
{
}

void SetPasscodeController::OnErrorDismissed(int32_t dialogId)
{
	CloseErrorDialog(dialogId);
	m_view->SetPrompt(wstring(GetPrompt()));
}

void SetPasscodeController::OnSubmit(const string &input)
{
	if (m_step == 0) {
		m_newPasscode = input;
		++m_step;
		m_view->SetPrompt(wstring(GetPrompt()));
	} else if (m_step == 1) {
		if (sce_paf_strcmp(m_newPasscode.c_str(), input.c_str()) != 0) {
			ShowErrorDialog(IDParam((uint32_t)0xD7729D8F), L"");
			m_step = 0;
		} else {
			if (m_model->Save(input) != 0)
				Finish(-1);
			else
				Finish(0);
			m_step = 0;
		}
	}
}

int32_t SetPasscodeController::CheckPrecondition()
{
	return 0;
}

const wchar_t *SetPasscodeController::GetPrompt()
{
	const wchar_t *ret = L"";

	switch (m_step) {
	case 0:
		ret = m_model->GetSetPrompt();
		break;
	case 1:
		ret = m_model->GetConfirmSetPrompt();
		break;
	default:
		break;
	}
	return ret;
}
