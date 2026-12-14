/*
 * AuthController base class and its error dialog handler (0x810006E2..0x81000A3C).
 */
#include <stddef.h>
#include <stdint.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "msg_dialog_util.h"
#include "auth_plugin.h"

using namespace paf;

class AuthErrorDialogHandler : public CommonGuiDialogHandler {
public:
	AuthErrorDialogHandler(AuthController *controller) : m_controller(controller)
	{
	}

	virtual ~AuthErrorDialogHandler()
	{
	}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		m_controller->OnErrorDismissed(value);
	}

private:
	AuthController *m_controller;
};

AuthController::AuthController(AuthView *view, PasscodeModel *model, AuthPluginListener *listener,
			       int32_t priority)
	: m_view(view), m_model(model), m_listener(listener), m_dialogId(-1), m_priority(priority)
{
}

AuthController::~AuthController()
{
}

int32_t AuthController::Start()
{
	int32_t err = CheckPrecondition();

	if (err != 0)
		return err;

	return m_view->Open(wstring(GetPrompt()));
}

void AuthController::Finish(int32_t result)
{
	if (m_dialogId != -1) {
		SceCommonGuiDialog_BC311DC0(m_dialogId);
		m_dialogId = -1;
	}
	m_view->Close(result);
}

void AuthController::OnViewResult(int32_t event, const string &input)
{
	switch (event) {
	case 0:
		OnSubmit(input);
		break;
	case 1:
	case 3:
		if (m_dialogId != -1) {
			SceCommonGuiDialog_BC311DC0(m_dialogId);
			m_dialogId = -1;
		}
		m_view->Close(event);
		break;
	default:
		break;
	}
}

void AuthController::OnViewClosed(int32_t result)
{
	m_listener->OnAuthComplete(result);
}

void AuthController::ShowErrorDialog(const IDParam &msgId, const wchar_t *arg)
{
	Plugin *plugin = Plugin::Find("auth_plugin");
	wstring msg(plugin->GetString(msgId));

	if (arg != L"")
		msg = MsgDialogFormat(msg.c_str(), arg);

	CommonGuiLayoutDialogParam param;

	param.resourcePlugin = plugin;
	param.text = msg;
	param.layout = SceCommonGuiDialog_AF75CA6D;
	param.priority = m_priority;
	param.handler = new AuthErrorDialogHandler(this);
	param.soundId = 0xD74A54E5;
	m_dialogId = SceCommonGuiDialog_CCFCD9A6(&param);
}

void AuthController::CloseErrorDialog(int32_t dialogId)
{
	m_dialogId = -1;
	SceCommonGuiDialog_BC311DC0(dialogId);
}
