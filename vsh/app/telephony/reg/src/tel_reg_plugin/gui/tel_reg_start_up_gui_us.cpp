/*
 * tel_reg_start_up_gui_us.cpp: TelRegStartUpGuiUsUs (3.650.011-CEX: 0x81013E20..0x81014BBB).
 */
#define TEL_OBSERVABLE_IMPL_NOINLINE_CTOR
#include <stddef.h>
#include <plugin.h>
#include <graphics/drawobj/draw_obj.h>
#include <graphics/surface/surface.h>
#include <thread/thread.h>
#include <timer/timer.h>
#include <widget/w_button.h>
#include <widget/w_button_base.h>
#include <widget/w_plane.h>
#include <widget/w_text.h>
#include "tel_shell_service_client_wrapper_factory.h"
#include "tel_reg_gui_page_transition.h"
#include "tel_reg_start_up_gui_us.h"

namespace telephony {
namespace reg {
namespace gui {

using telephony::gui::common::TelShellServiceClientWrapperFactory;

namespace {

/* the page's own widgets: the message and OK button come from a template opened into the
   content plane; the icon plane is the page's */
const uint32_t kContentPlane = 0x1C5ECC3F;
const uint32_t kContentTemplate = 0xDE1F402B;
const uint32_t kMessageText = 0x8BA107CC;
const uint32_t kMessageString = 0xEC186A3B;
const uint32_t kOkButton = 0x9C34CBFC;
const uint32_t kOkString = 0xCBB24A2C;
const uint32_t kIconPlane = 0x542C1B80;

/* the OK button's colour */
const float kOkButtonRed = 0.95f;
const float kOkButtonGreen = 0.07f;
const float kOkButtonBlue = 0.23f;
const float kOkButtonAlpha = 1.0f;

/* the page's one job, and how long the page takes to show once it is done (ms) */
const uint32_t kShowOperatorIconJob = 0;
const float kShowTime = 300.0f;

/* RunJob's error for a job the page does not have, and the job's for no operator profile */
const int32_t kErrorFailed = -2146424319;	/* 0x80102A01 */

paf::IDParam s_pageId(TEL_REG_GUI_ID_START_UP);

/* the page adds its one handler once its icon is in */
TelRegStartUpGuiUs::EventHandler s_eventTable[] = {
	{ 0, 0, NULL, NULL }
};

} /* namespace */

/* 0x81013E20 */
TelRegStartUpGuiUs::TelRegStartUpGuiUs()
{
}

/* 0x81013E54 */
TelRegStartUpGuiUs::~TelRegStartUpGuiUs()
{
}

/* 0x81013EFC */
void TelRegStartUpGuiUs::Open(void *param)
{
	paf::thread::RMutex::main_thread_mutex.Lock();
	OpenPage();

	int32_t ret = GetPlugin()->TemplateOpen(m_scene->FindChild(paf::IDParam(kContentPlane), 0),
		paf::IDParam(kContentTemplate), paf::Plugin::TemplateOpenParam());

	if (ret == SCE_OK) {
		paf::ui::Text *message = TEL_REG_FIND_CHILD(paf::ui::Text, m_scene, kMessageText);

		if (message != NULL)
			message->SetString(
				paf::wstring(GetPlugin()->GetString(paf::IDParam(kMessageString))));

		paf::ui::Button *okButton = TEL_REG_FIND_CHILD(paf::ui::Button, m_scene, kOkButton);

		if (okButton != NULL) {
			paf::graph::DrawObj *obj = okButton->GetDrawObj(0);

			if (obj != NULL)
				obj->SetColor(paf::math::v4(kOkButtonRed, kOkButtonGreen, kOkButtonBlue,
					kOkButtonAlpha));
			okButton->SetString(
				paf::wstring(GetPlugin()->GetString(paf::IDParam(kOkString))));
		}
	}
	m_scene->Hide(0xFF, NULL, NULL, 0.0f);
	AddJob(kShowOperatorIconJob);
	paf::thread::RMutex::main_thread_mutex.Unlock();
}

/* 0x810144E4 */
void TelRegStartUpGuiUs::Close()
{
	paf::thread::RMutex::main_thread_mutex.Lock();
	CancelJob(kShowOperatorIconJob);
	ClosePage();
	paf::thread::RMutex::main_thread_mutex.Unlock();
}

/* 0x81014510 */
void TelRegStartUpGuiUs::Update(void *param)
{
}

/* 0x81014512 */
paf::IDParam TelRegStartUpGuiUs::GetPageId() const
{
	return s_pageId;
}

/* 0x8101453A */
void TelRegStartUpGuiUs::OnOkButtonDecide(int32_t type, paf::ui::Handler *self,
					paf::ui::Event *event, void *userdata)
{
	TelEventInfo accepted(TEL_REG_GUI_EVENT_ACCEPTED, -1, -1);

	NotifyObservers(accepted);
}

/* 0x81014582 */
const TelRegStartUpGuiUs::EventHandler *TelRegStartUpGuiUs::GetEventTable()
{
	return s_eventTable;
}

/* 0x8101458C */
TelRegStartUpGuiUs *TelRegStartUpGuiUs::GetEventTarget()
{
	return this;
}

/* 0x8101458E */
int32_t TelRegStartUpGuiUs::ShowOperatorIcon(uint32_t jobId)
{
	if (IsJobCanceled(jobId))
		return SCE_OK;

	TelObjectList<TelOperatorProfile> profiles;
	TelephonyResult ret =
		TelShellServiceClientWrapperFactory::GetInstance()->GetOperatorProfileList(1,
			&profiles);

	if (ret.GetCode() != TEL_OK)
		return ret.GetErrorCode();
	if (profiles.size() == 0)
		return kErrorFailed;
	if (IsJobCanceled(jobId))
		return SCE_OK;

	paf::string iconPath;

	profiles.at(0).GetIconPath(&iconPath);

	paf::intrusive_ptr<paf::graph::Surface> icon =
		s_transition.LoadOperatorIcon(GetPlugin(), iconPath);

	paf::thread::RMutex::main_thread_mutex.Lock();
	if (IsJobCanceled(jobId) || s_stopped) {
		paf::thread::RMutex::main_thread_mutex.Unlock();
		return SCE_OK;
	}
	if (m_scene != NULL) {
		paf::ui::Plane *iconPlane = TEL_REG_FIND_CHILD(paf::ui::Plane, m_scene, kIconPlane);

		if (iconPlane != NULL && icon.get() != NULL) {
			float width = icon->GetWidth();
			float height = icon->GetHeight();
			paf::math::v4 size = *iconPlane->GetSize(0);

			size.set_x(width);
			size.set_y(height);
			iconPlane->SetTexture(icon);
			iconPlane->SetSize(size);
		}
		AddEventHandler(m_scene, paf::IDParam(kOkButton),
			paf::ui::ButtonBase::CB_BTN_DECIDE, &TelRegStartUpGuiUs::OnOkButtonDecide, NULL);
		m_scene->Show(0xFF, new paf::Timer(kShowTime), NULL, 0.0f);
	}
	paf::thread::RMutex::main_thread_mutex.Unlock();
	return SCE_OK;
}

/* 0x81014B12 */
int32_t TelRegStartUpGuiUs::RunJob(uint32_t jobId)
{
	if (jobId != kShowOperatorIconJob)
		return kErrorFailed;
	return ShowOperatorIcon(jobId);
}

/* 0x81014B26 */
void TelRegStartUpGuiUs::OnJobFinished(int32_t result, uint32_t jobId)
{
}

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */
