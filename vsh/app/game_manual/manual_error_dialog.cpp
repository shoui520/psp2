/* The error of the manual: on a page of its own, or in the system's error dialog. */
#include <stddef.h>
#include <scetypes.h>
#include <common/char_encoding.h>
#include <common_gui_dialog/common_gui_dialog.h>
#include <kernel/error_driver.h>
#include <widget/w_scene.h>
#include <widget/w_text.h>
#include "manual.h"
#include "manual_ids.h"

using namespace paf;

/* calls a function with the dialog's error when a button is pressed */
class ManualDialogHandler : public CommonGuiDialogHandler {
public:
	typedef void (*Callback)(int32_t id, int32_t button, void *userdata, int32_t error);

	ManualDialogHandler(Callback callback, void *userdata, int32_t error)
		: m_callback(callback), m_userdata(userdata), m_error(error)
	{
	}
	virtual ~ManualDialogHandler()
	{
	}

	virtual void operator()(SceInt32 id, SceInt32 button)
	{
		if (m_callback != NULL)
			m_callback(id, button, m_userdata, m_error);
	}

	Callback m_callback;
	void *m_userdata;
	int32_t m_error;
};

ManualErrorDialog::ManualErrorDialog(ManualApp *app) : m_app(app), m_dialogId(-1)
{
}

ManualErrorDialog::~ManualErrorDialog()
{
	ui::Scene *page = m_app->m_plugin->PageRoot(IDParam(MANUAL_ID_PAGE_ERROR));
	if (page != NULL && m_dialogId != -1)
		SceCommonGuiDialog_BC311DC0(m_dialogId);
	m_app = NULL;
}

int32_t ManualErrorDialog::OpenDialog(int32_t error, uint32_t message)
{
	CommonGuiMessageDialogParam param;
	int32_t showCode = 0;
	int32_t showHexCode = 0;

	param.resourcePlugin = m_app->m_plugin;
	param.message = m_app->m_plugin->GetString(IDParam(MANUAL_ID_MSG_ERROR));
	param.title.format = m_app->m_plugin->GetString(IDParam(message));
	if (param.title.format.empty()) {
		showCode = 1;
		param.type = error;
		showHexCode = 2;
	}
	param.defaultButton = showCode;
	param.cancelButton = showHexCode;

	int32_t ret = SceCommonGuiDialog_A6422883(m_app->m_plugin, &param,
						  new ManualDialogHandler(OnButton, this, error),
						  NULL);
	if (ret < 0)
		return ret;
	return ret;
}

/* "An error has occurred." and the error's code */
void ManualErrorDialog::GetErrorText(wstring &text, int32_t error)
{
	char code[16];

	text = m_app->m_plugin->GetString(IDParam(MANUAL_ID_MSG_ERROR));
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

void ManualErrorDialog::Show(int32_t error, IDParam message, bool simple)
{
	m_app->HideViewer();

	Plugin::PageCloseParam closeParam;
	closeParam.fade = true;
	closeParam.fade_time_ms = 500.0f;
	closeParam.transition_type = Plugin::TransitionType_None;
	closeParam.timer = NULL;
	m_app->m_plugin->PageClose(IDParam(MANUAL_ID_PAGE_MAIN), closeParam);

	Plugin::PageOpenParam openParam;
	openParam.fade = true;
	openParam.fade_time_ms = 1000.0f;
	openParam.transition_type = Plugin::TransitionType_None;
	openParam.timer = NULL;
	ui::Scene *page = m_app->m_plugin->PageOpen(IDParam(MANUAL_ID_PAGE_ERROR), openParam);
	if (page == NULL)
		return;

	if (simple) {
		ui::Text *text = MANUAL_FIND_CHILD(page, ui::Text, MANUAL_ID_ERROR_TEXT);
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
	} else {
		m_dialogId = OpenDialog(error, message.GetIDHash());
	}
}

void ManualErrorDialog::OnButton(int32_t id, int32_t button, void *userdata, int32_t error)
{
	ManualErrorDialog *dialog = static_cast<ManualErrorDialog *>(userdata);

	if (id != -1) {
		SceCommonGuiDialog_BC311DC0(id);
		dialog->m_dialogId = -1;
	}
	dialog->m_app->OnDialog(id, button, MANUAL_EVENT_EXIT);
}
