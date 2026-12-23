#include <common/char_encoding.h>
#include <kernel/error_driver.h>
#include <widget/w_scene.h>
#include <widget/w_text.h>
#include "checker.h"

using namespace paf;

CheckerErrorDialog::CheckerErrorDialog(CheckerApp *app) : m_app(app)
{
}

CheckerErrorDialog::~CheckerErrorDialog()
{
	m_app = NULL;
}

/* "An error has occurred." and the error's code */
void CheckerErrorDialog::GetErrorText(wstring &text, int32_t error)
{
	char code[16];

	text = m_app->m_plugin->GetString(IDParam(CHECKER_ID_MSG_ERROR));
	text += L"\n(";
	sceErrorGetExternalString(code, error);

	{
		string codeText(code);
		wstring wideCode;

		common::Utf8ToUtf16(codeText, &wideCode, 0);
		text.append(wideCode.c_str(), wideCode.length());
	}
	text += L")";
}

void CheckerErrorDialog::Show(int32_t error, IDParam message)
{
	Plugin::PageCloseParam closeParam;
	closeParam.fade = true;
	closeParam.fade_time_ms = 500.0f;
	closeParam.transition_type = Plugin::TransitionType_None;
	closeParam.timer = NULL;
	m_app->m_plugin->PageClose(IDParam(CHECKER_ID_PAGE_MAIN), closeParam);

	Plugin::PageOpenParam openParam;
	openParam.fade = true;
	openParam.fade_time_ms = 1000.0f;
	openParam.transition_type = Plugin::TransitionType_None;
	openParam.timer = NULL;
	ui::Scene *page = m_app->m_plugin->PageOpen(IDParam(CHECKER_ID_PAGE_ERROR), openParam);
	if (page == NULL)
		return;

	ui::Text *text = CHECKER_FIND_CHILD(page, ui::Text, CHECKER_ID_ERROR_TEXT);
	if (text != NULL) {
		wstring string;

		if (message != IDParam(static_cast<uint32_t>(0))) {
			string = m_app->m_plugin->GetString(message);
			text->SetString(string);
		} else {
			GetErrorText(string, error);
			text->SetString(string);
		}
	}
}
