#include <stddef.h>
#include <std/string.h>
#include <common/encoded_string.h>
#include <thread/thread.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "tel_sim_gui.h"
#include "tel_dialog_callback_object.h"

namespace telephony {
namespace settings {

namespace {

enum {
	kEventPageOpened = 0x1000A,
	kEventPageClosed = 0x1000B,
	kEventDialogCanceled = 0x1000C,
	kEventSimPinLockOn = 0x10013,
	kEventSimPinLockOff = 0x10014,
	kEventPinChange = 0x10015,
	kEventVerifyPin = 0x10016,
	kEventError = 0x10020
};

} /* namespace */

/* 0x81108228 */
TelProgressDialog::TelProgressDialog()
	: TelGuiObservable("TelProgressDialog"),
	  m_maxCount(0), m_reserved(0), m_dialogId(-1), m_progressBar(NULL)
{
}

/* 0x8110829A / 0x81108318 */
TelProgressDialog::~TelProgressDialog()
{
}

/* 0x81108328 */
const char *TelProgressDialog::GetPageId()
{
	return "telephony_progress_dialog";
}

/* 0x81108332 */
void TelProgressDialog::Open(const void *param)
{
	const TelProgressDialogParam *p = static_cast<const TelProgressDialogParam *>(param);

	m_maxCount = p->maxCount;
	m_reserved = p->reserved;
	m_progressBar = NULL;

	if (m_dialogId >= 0) {
		paf::thread::RMutex::main_thread_mutex.Lock();
		SceCommonGuiDialog_BC311DC0(m_dialogId);
		paf::thread::RMutex::main_thread_mutex.Unlock();
	}

	TelDialogCallbackObject *cb = new (telGetAllocator()) TelDialogCallbackObject();

	if (cb != NULL) {
		cb->AddObserver(this);
		CommonGuiLayoutDialogParam dlgParam;

		dlgParam.layout = SceCommonGuiDialog_446F8B49;
		dlgParam.text = GetPlugin()->GetString(paf::IDParam(0x632B6733u)); /* "msg_wait" */
		dlgParam.handler = cb;
		dlgParam.resourcePlugin = GetPlugin();

		paf::thread::RMutex::main_thread_mutex.Lock();
		m_dialogId = SceCommonGuiDialog_CCFCD9A6(&dlgParam);
		if (m_dialogId >= 0) {
			paf::ui::Widget *w = SceCommonGuiDialog_8947FC23(m_dialogId, 18);

			if (w != NULL && w->IsInherit(paf::ui::ProgressBar::TypeName()))
				m_progressBar = static_cast<paf::ui::ProgressBar *>(w);
			if (m_progressBar != NULL) {
				m_progressBar->SetLabelMode(paf::ui::ProgressBar::LABEL_MODE_MANUAL);
				m_progressBar->SetMaxValue((SceInt32)m_maxCount);
				paf::string s = telFormatString("%u/%u", 0, m_maxCount);
				paf::common::EncodedString enc;
				ScePafMisc_09BAD2FF(&enc, s,
						    paf::common::EncodedString::Encoding_Utf8);
				paf::wstring ws(ScePafMisc_53948F03(&enc));
				ScePafMisc_B45A7521(&enc);

				m_progressBar->GetLabelWidget()->SetString(ws);
				m_progressBar->SetBarAnim(200.0f, 39);
			}
		}
		paf::thread::RMutex::main_thread_mutex.Unlock();
	}
}

/* 0x81108642 */
void TelProgressDialog::Close()
{
	paf::thread::RMutex::main_thread_mutex.Lock();
	SceCommonGuiDialog_BC311DC0(m_dialogId);
	m_dialogId = -1;
	paf::thread::RMutex::main_thread_mutex.Unlock();
}

/* 0x8110866A */
void TelProgressDialog::Update(const void *param)
{
	const TelProgressUpdateParam *p = static_cast<const TelProgressUpdateParam *>(param);
	SceUInt32 cur = p->currentCount;

	if (m_progressBar != NULL) {
		m_progressBar->SetValue((SceInt32)cur, true,
					paf::ui::ProgressBar::BAR_FORE);
		paf::common::EncodedString enc;
		paf::wstring ws(ScePafMisc_53948F03(
			ScePafMisc_09BAD2FF(&enc, telFormatString("%u/%u", cur, m_maxCount),
					    paf::common::EncodedString::Encoding_Utf8)));
		ScePafMisc_B45A7521(&enc);

		m_progressBar->GetLabelWidget()->SetString(ws);
	}
}

/* 0x81108730 */
void TelProgressDialog::OnNotify(const TelEventInfo &event)
{
	if (event.GetEventId() == kEventDialogCanceled)
		NotifyObservers(event);
}

/* 0x811087F0 */
TelSimGui::TelSimGui()
	: TelGuiObservable("SceTelSetSimGui"), m_client(NULL), m_permitSimCardLock(false)
{
}

/* 0x81108856 / 0x811088C6 */
TelSimGui::~TelSimGui()
{
}

/* 0x811088D6 */
const char *TelSimGui::GetPageId()
{
	return "telephony_sim_settings";
}

/* 0x811088E0 */
void TelSimGui::Open(const void *param)
{
	m_permitSimCardLock = *static_cast<const bool *>(param);
	UIManager::open("telephony_misc_gui.xml", GetPageId(), 0);
}

/* 0x81108904 */
void TelSimGui::Close()
{
}

/* 0x81108906 */
void TelSimGui::Update(const void *param)
{
	switch (*static_cast<const int *>(param)) {
	case 1:
		UIManager::reloadElement("switch_sim_pin_lock", false);
		break;
	case 2:
		UIManager::reloadElement("button_pin_change", false);
		break;
	default:
		break;
	}
}

/* 0x81104E60 (shared) */
void TelSimGui::OnPageOpen()
{
	TelStringObject pageId(GetPageId());
	TelPageEvent ev(kEventPageOpened, -1, -1);
	ev.SetData(pageId);

	NotifyObservers(ev);
}

/* 0x81107494 (shared) */
void TelSimGui::OnPageClose()
{
	TelStringObject pageId(GetPageId());
	TelPageEvent ev(kEventPageClosed, -1, -1);
	ev.SetData(pageId);

	NotifyObservers(ev);
}

/* 0x8110893C */
SceInt32 TelSimGui::OnPreCreate(const char *elementId, Element *element)
{
	if (sce_paf_strncmp(elementId, "switch_sim_pin_lock",
			    sce_paf_strlen("switch_sim_pin_lock")) == 0) {
		bool enabled = false;
		int err = m_client->IsPinProtected(&enabled);

		if (err != 0) {
			TelEventInfo ev(kEventError, err, -1);

			NotifyObservers(ev);
		} else {
			SceAppSettings_736A13B1(element, enabled ? "1" : "0");
		}
	}
	return 0;
}

/* 0x811089E6 */
SceInt32 TelSimGui::OnPostCreate(const char *elementId, paf::ui::Widget *widget)
{
	(void)widget;
	if (sce_paf_strncmp(elementId, "button_pin_change",
			    sce_paf_strlen("button_pin_change")) == 0) {
		int status = 0;
		int err = m_client->GetPinStatus(&status);

		if (err != 0) {
			TelEventInfo ev(kEventError, err, -1);

			NotifyObservers(ev);
		} else if (status != 0) {
			UIManager::enableElement(elementId);
		} else {
			UIManager::disableElement(elementId);
		}
	} else {
		sce_paf_strncmp(elementId, "switch_sim_pin_lock",
				sce_paf_strlen("switch_sim_pin_lock"));
	}
	return 0;
}

/* 0x81108A94 */
SceInt32 TelSimGui::OnPress(const char *elementId, const char *newValue, paf::ui::Widget *widget)
{
	(void)widget;
	if (sce_paf_strncmp(elementId, "switch_sim_pin_lock",
			    sce_paf_strlen("switch_sim_pin_lock")) == 0) {
		char ch = *newValue;

		if (!m_permitSimCardLock && ch == '1') {
			CommonGuiLayoutDialogParam dlgParam;

			dlgParam.resourcePlugin = GetPlugin();
			dlgParam.layout = SceCommonGuiDialog_AF75CA6D;
			dlgParam.text = GetPlugin()->GetString(paf::IDParam(0x71633739u));
			dlgParam.wait = true;
			int id = SceCommonGuiDialog_CCFCD9A6(&dlgParam);

			SceCommonGuiDialog_BC311DC0(id);
			UIManager::reloadElement("switch_sim_pin_lock", false);
		} else if (ch == '0') {
			TelEventInfo ev(kEventSimPinLockOff, -1, -1);

			NotifyObservers(ev);
		} else if (ch == '1') {
			TelEventInfo ev(kEventSimPinLockOn, -1, -1);

			NotifyObservers(ev);
		}
	} else if (sce_paf_strncmp(elementId, "button_verify_pin",
				   sce_paf_strlen("button_verify_pin")) == 0) {
		TelEventInfo ev(kEventVerifyPin, -1, -1);

		NotifyObservers(ev);
	} else if (sce_paf_strncmp(elementId, "button_pin_change",
				   sce_paf_strlen("button_pin_change")) == 0) {
		TelEventInfo ev(kEventPinChange, -1, -1);

		NotifyObservers(ev);
	}
	return 0;
}

/* 0x811091F8 (shared) */
int TelSimGui::Initialize(TelSetShellServiceClientWrapper *client)
{
	RegisterHandler(this);
	m_client = client;
	return 0;
}

/* 0x8110111C (shared) */
int TelSimGui::Terminate()
{
	UnregisterHandler(this);
	return 0;
}

} /* namespace settings */
} /* namespace telephony */
