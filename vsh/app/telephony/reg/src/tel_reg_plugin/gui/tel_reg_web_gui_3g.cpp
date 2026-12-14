/*
 * tel_reg_web_gui_3g.cpp: TelRegWebGui3g (3.650.011-CEX: 0x810191DC..0x81019693).
 */
#include <stddef.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <thread/thread.h>
#include "tel_shell_service_client_wrapper.h"
#include "tel_shell_service_client_wrapper_factory.h"
#include "tel_reg_dialog_callback_object.h"
#include "tel_reg_web_gui_3g.h"

namespace telephony {
namespace reg {
namespace gui {

using telephony::gui::common::TelShellServiceClientWrapperFactory;

namespace {

/* the job that opens the congratulations dialog */
const uint32_t kCongratulationsJob = 2;

const wchar_t kCongratulationsMessage[] =
	L"Congratulations! You'll be receiving a text notification shortly to confirm your "
	L"activation.\nYour browser will now close.";

} /* namespace */

/* 0x810191DC */
TelRegWebGui3g::TelRegWebGui3g() : m_dialogId(-1), m_smsReceived(false)
{
	TelShellServiceClientWrapperFactory::GetInstance()->AddObserver(this);
}

/* 0x8101922C */
TelRegWebGui3g::~TelRegWebGui3g()
{
	TelShellServiceClientWrapperFactory::GetInstance()->RemoveObserver(this);
}

/* 0x810192CE */
void TelRegWebGui3g::Close()
{
	CancelJob(kCongratulationsJob);
	TelRegWebGui::Close();
}

/* 0x810192E0 */
void TelRegWebGui3g::OnLoadFinished(paf::ui::WebView *view, int state)
{
	TelRegWebGui::OnLoadFinished(view, state);
	if (IsLoadFailed(state) && m_smsReceived) {
		m_smsReceived = false;
		AddJob(kCongratulationsJob);
	}
}

/* 0x8101930E */
void TelRegWebGui3g::OnNotify(const TelEventInfo &event)
{
	switch (event.GetEventId()) {
	case telephony::gui::common::TEL_SHELL_SERVICE_EVENT_SMS_RECEIVED:
		m_smsReceived = true;
		if (m_error != 0)
			AddJob(kCongratulationsJob);
		break;
	case TEL_REG_GUI_EVENT_CANCELED:
	case TEL_REG_GUI_EVENT_ACCEPTED:
		SceCommonGuiDialog_BC311DC0(m_dialogId);
		m_dialogId = -1;
		TelRegWebGui::OnExit(0, NULL, NULL, NULL);
		break;
	}
}

/* 0x81019398 */
TelephonyResult TelRegWebGui3g::ShowCongratulationsDialog(uint32_t jobId)
{
	TelephonyResult ret;
	TelRegDialogCallbackObject *callback = new (telGetAllocator()) TelRegDialogCallbackObject();

	callback->AddObserver(this);

	CommonGuiLayoutDialogParam param;

	param.resourcePlugin = GetPlugin();
	param.text = kCongratulationsMessage;
	param.layout = SceCommonGuiDialog_AF75CA6D;
	param.handler = callback;

	paf::thread::RMutex::main_thread_mutex.Lock();
	if (TelRegGuiPageBase::IsJobCanceled(jobId)) {
		paf::thread::RMutex::main_thread_mutex.Unlock();
		return ret;
	}
	m_dialogId = SceCommonGuiDialog_CCFCD9A6(&param);
	if (m_dialogId < 0) {
		paf::thread::RMutex::main_thread_mutex.Unlock();
		return ret;
	}
	paf::thread::RMutex::main_thread_mutex.Unlock();
	return ret;
}

/* 0x8101958E */
int32_t TelRegWebGui3g::RunJob(uint32_t jobId)
{
	if (jobId == kCongratulationsJob) {
		TelephonyResult ret;

		if (TelRegGuiPageBase::IsJobCanceled(jobId))
			return 0;
		ret = ShowCongratulationsDialog(jobId);
		if (ret.GetCode() != 0)
			return 0;
	}
	return TelRegWebGui::RunJob(jobId);
}

/* 0x8101960C */
void TelRegWebGui3g::OnJobFinished(int32_t result, uint32_t jobId)
{
	TelRegWebGui::OnJobFinished(result, jobId);
}

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */
