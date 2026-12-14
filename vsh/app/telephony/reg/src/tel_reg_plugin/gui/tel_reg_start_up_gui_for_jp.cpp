/*
 * tel_reg_start_up_gui_for_jp.cpp: TelRegStartUpGuiForJp (3.650.011-CEX: 0x810080B0..0x8100A017).
 */
#define TEL_OBSERVABLE_IMPL_NOINLINE_CTOR
#include <stddef.h>
#include <plugin.h>
#include <graphics/drawobj/draw_obj.h>
#include <graphics/surface/surface.h>
#include <thread/thread.h>
#include <timer/timer.h>
#include <widget/w_button_base.h>
#include <widget/w_image_button.h>
#include <widget/w_text.h>
#include <widget/w_text_box.h>
#include "tel_shell_service_client_wrapper_factory.h"
#include "tel_reg_gui_page_transition.h"
#include "tel_reg_start_up_gui_for_jp.h"

namespace telephony {
namespace reg {
namespace gui {

using telephony::gui::common::TelShellServiceClientWrapperFactory;

namespace {

/* the page's widgets: a template opened into the content plane with the title, the APN
   text box under its label, and the OK button */
const uint32_t kContentPlane = 0x1C5ECC3F;
const uint32_t kContentTemplate = 0x948E5412;
const uint32_t kTitleText = 0x8BA107CC;
const uint32_t kTitleString = 0x211FF518;
const uint32_t kApnLabelText = 0x2CB95698;
const uint32_t kApnLabelString = 0x8EB94336;
const uint32_t kApnTextBox = 0xE83E446E;
const uint32_t kNoApnString = 0xB8A55B5E;
const uint32_t kOkButton = 0xB2D8B760;
const uint32_t kOkString = 0x8847DEB2;

/* the OK button's draw object the operator's icon goes on */
const int32_t kOkButtonIconObj = 3;

/* the page's jobs: the operator's icon shown, the APNs listed, and listed again with the
   APN list opened */
const uint32_t kShowOperatorIconJob = 0;
const uint32_t kUpdateApnListJob = 1;
const uint32_t kReopenApnListJob = 2;
const uint32_t kJobCount = 3;

/* how long the page takes to show once its icon is in (ms) */
const float kShowTime = 300.0f;

/* the general logic's status when it cannot be read */
const int kGeneralLogicStatusConditionError = 4;

/* RunJob's error for a job the page does not have, and the icon job's for no operator
   profile */
const int32_t kErrorFailed = -2146424319;	/* 0x80102A01 */

paf::IDParam s_pageId(TEL_REG_GUI_ID_START_UP);

/* the page adds its handlers as its jobs finish */
TelRegStartUpGuiForJp::EventHandler s_eventTable[] = {
	{ 0, 0, NULL, NULL }
};

} /* namespace */

/* 0x810080B0 */
TelRegStartUpGuiForJp::TelRegStartUpGuiForJp() : m_apnListHandle(-1)
{
}

/* 0x81008114 */
TelRegStartUpGuiForJp::~TelRegStartUpGuiForJp()
{
}

/* 0x81008236 */
void TelRegStartUpGuiForJp::Open(void *param)
{
	paf::thread::RMutex::main_thread_mutex.Lock();
	m_apnListHandle = -1;

	paf::ui::Widget *scene = OpenPage();

	if (scene != NULL) {
		int32_t ret = GetPlugin()->TemplateOpen(
			scene->FindChild(paf::IDParam(kContentPlane), 0),
			paf::IDParam(kContentTemplate), paf::Plugin::TemplateOpenParam());

		if (ret == SCE_OK) {
			paf::ui::Text *title = TEL_REG_FIND_CHILD(paf::ui::Text, scene, kTitleText);

			if (title != NULL)
				title->SetString(
					paf::wstring(GetPlugin()->GetString(paf::IDParam(kTitleString))));

			paf::ui::Text *label = TEL_REG_FIND_CHILD(paf::ui::Text, scene, kApnLabelText);

			if (label != NULL)
				label->SetString(paf::wstring(
					GetPlugin()->GetString(paf::IDParam(kApnLabelString))));

			paf::ui::ImageButton *okButton =
				TEL_REG_FIND_CHILD(paf::ui::ImageButton, scene, kOkButton);

			if (okButton != NULL) {
				okButton->SetString(
					paf::wstring(GetPlugin()->GetString(paf::IDParam(kOkString))));
				okButton->Disable(false);
			}

			paf::ui::TextBox *apnTextBox =
				TEL_REG_FIND_CHILD(paf::ui::TextBox, scene, kApnTextBox);

			if (apnTextBox != NULL)
				apnTextBox->SetSelectionMode(false);
		}
		scene->Hide(0xFF, NULL, NULL, 0.0f);
	}
	AddJob(kShowOperatorIconJob);
	AddJob(kUpdateApnListJob);
	paf::thread::RMutex::main_thread_mutex.Unlock();
}

/* 0x81008B46 */
void TelRegStartUpGuiForJp::Close()
{
	paf::thread::RMutex::main_thread_mutex.Lock();
	for (uint32_t jobId = 0; jobId < kJobCount; ++jobId)
		CancelJob(jobId);
	TelRegApnListDialog::Close(m_apnListHandle);
	ClosePage();
	paf::thread::RMutex::main_thread_mutex.Unlock();
}

/* 0x81008B86 */
void TelRegStartUpGuiForJp::Update(void *param)
{
	for (uint32_t jobId = 0; jobId < kJobCount; ++jobId)
		CancelJob(jobId);
	AddJob(kReopenApnListJob);
}

/* 0x81008BA6 */
paf::IDParam TelRegStartUpGuiForJp::GetPageId() const
{
	return s_pageId;
}

/* 0x81008BCE */
void TelRegStartUpGuiForJp::OnApnTextBoxTapped(int32_t type, paf::ui::Handler *self,
					       paf::ui::Event *event, void *userdata)
{
	if (m_apnList.size() != 0) {
		TelObjectList<TelOperatorApnInfo> currentApn;

		currentApn.push_back(m_currentApn);
		if (m_apnListHandle < 0)
			m_apnListHandle = TelRegApnListDialog::Open(GetPlugin(),
				paf::wstring(GetPlugin()->GetString(paf::IDParam(kApnLabelString))),
				&m_apnList, &currentApn, this);
	} else {
		TelEventInfo empty(TEL_REG_GUI_EVENT_EMPTY_APN_INFO_LIST_ITEMS, -1, -1);

		NotifyObservers(empty);
	}
}

/* 0x81008D58 */
void TelRegStartUpGuiForJp::OnOkButtonDecide(int32_t type, paf::ui::Handler *self,
					     paf::ui::Event *event, void *userdata)
{
	TelEventInfo accepted(TEL_REG_GUI_EVENT_ACCEPTED, -1, -1);

	NotifyObservers(accepted);
}

/* 0x81008DA0 */
const TelRegStartUpGuiForJp::EventHandler *TelRegStartUpGuiForJp::GetEventTable()
{
	return s_eventTable;
}

/* 0x81008DAA */
TelRegStartUpGuiForJp *TelRegStartUpGuiForJp::GetEventTarget()
{
	return this;
}

/* 0x81008DAC */
void TelRegStartUpGuiForJp::OnApnListPushed(const TelObjectList<TelOperatorApnInfo> &apnList)
{
	m_apnListHandle = -1;
	if (apnList.size() == 0)
		return;

	paf::ui::TextBox *apnTextBox = TEL_REG_FIND_CHILD(paf::ui::TextBox, m_scene, kApnTextBox);

	if (apnTextBox != NULL) {
		apnTextBox->SetString(
			TelApnInfoListUtil::GetContractName(apnList.at(0), GetPlugin()));
		m_currentApn = apnList.at(0);
	}

	TelOperatorApnInfoEvent changed(TEL_REG_GUI_EVENT_APN_LIST_DID_CHANGE, -1, -1);

	changed.SetData(apnList.at(0));
	NotifyObservers(changed);
}

/* 0x81009094 */
int32_t TelRegStartUpGuiForJp::UpdateJpApnList(uint32_t jobId)
{
	TelephonyResult ret;

	if (IsJobCanceled(jobId))
		return SCE_OK;

	TelObjectList<TelOperatorApnInfo> apnList;
	TelObjectList<TelOperatorApnInfo> currentApn;
	bool initialized = false;

	ret = TelShellServiceClientWrapperFactory::GetInstance()->IsApnInfoInitialized(
		&initialized);
	if (ret.GetCode() != TEL_OK) {
		initialized = false;
	} else if (initialized) {
		TelOperatorApnInfo current;

		ret = TelShellServiceClientWrapperFactory::GetInstance()->GetCurrentApnInfo(&current);
		if (ret.GetCode() == TEL_OK)
			currentApn.push_back(current);
	}
	TelShellServiceClientWrapperFactory::GetInstance()->GetApnInfoList(&apnList);

	int billingPlan = 0;

	ret = TelShellServiceClientWrapperFactory::GetInstance()->GetBillingPlan(&billingPlan);
	if (ret.GetCode() != TEL_OK) {
		billingPlan = 0;
	} else if (billingPlan != 0) {
		TelObjectList<TelOperatorApnInfo> allApns(apnList);

		apnList.clear();
		TelApnInfoListUtil::FilterByBillingPlan(billingPlan, &allApns, &apnList);
	}

	int flightMode = 0;

	ret = TelShellServiceClientWrapperFactory::GetInstance()->GetFlightMode(&flightMode);
	if (ret.GetCode() != TEL_OK)
		flightMode = 0;

	bool wwanEnabled = false;

	ret = TelShellServiceClientWrapperFactory::GetInstance()->IsEnableWwan(&wwanEnabled);
	if (ret.GetCode() != TEL_OK)
		wwanEnabled = false;

	int status = 0;

	ret = TelShellServiceClientWrapperFactory::GetInstance()->GetGeneralLogicStatus(&status);
	if (ret.GetCode() != TEL_OK)
		status = kGeneralLogicStatusConditionError;

	/* no APN to offer while the SIM cannot connect */
	if (flightMode != 0 || !wwanEnabled || status == kGeneralLogicStatusConditionError ||
	    billingPlan == 0)
		apnList.clear();
	if (status == kGeneralLogicStatusConditionError)
		currentApn.clear();
	if (IsJobCanceled(jobId))
		return SCE_OK;

	paf::thread::RMutex::main_thread_mutex.Lock();
	if (IsJobCanceled(jobId) || s_stopped) {
		paf::thread::RMutex::main_thread_mutex.Unlock();
		return SCE_OK;
	}

	paf::ui::TextBox *apnTextBox = TEL_REG_FIND_CHILD(paf::ui::TextBox, m_scene, kApnTextBox);

	if (apnTextBox != NULL) {
		paf::wstring text;

		if (currentApn.size() != 0) {
			m_currentApn = currentApn[0];
			text = TelApnInfoListUtil::GetContractName(m_currentApn, GetPlugin());
		} else {
			text = GetPlugin()->GetString(paf::IDParam(kNoApnString));
		}
		apnTextBox->SetString(text);
		DeleteEventHandler(apnTextBox, paf::IDParam(kApnTextBox));
		AddEventHandler(apnTextBox->m_parent, paf::IDParam(kApnTextBox),
			paf::ui::TextBox::CB_TEXT_BOX_TAPPED, &TelRegStartUpGuiForJp::OnApnTextBoxTapped,
			NULL);
	}
	m_apnList = apnList;
	paf::thread::RMutex::main_thread_mutex.Unlock();
	return SCE_OK;
}

/* 0x8100994E */
int32_t TelRegStartUpGuiForJp::ShowOperatorIcon(uint32_t jobId)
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
		paf::ui::ImageButton *okButton =
			TEL_REG_FIND_CHILD(paf::ui::ImageButton, m_scene, kOkButton);

		if (okButton != NULL) {
			if (icon.get() != NULL) {
				paf::graph::DrawObj *iconObj = okButton->GetDrawObj(kOkButtonIconObj);

				iconObj->SetTexture(icon);

				paf::math::v3 size = iconObj->m_size;

				size.set_x(icon->GetWidth());
				size.set_y(icon->GetHeight());
				iconObj->SetSize(size);
			}
			okButton->Enable(false);
			AddEventHandler(m_scene, paf::IDParam(kOkButton),
				paf::ui::ButtonBase::CB_BTN_DECIDE,
				&TelRegStartUpGuiForJp::OnOkButtonDecide, NULL);
		}
		m_scene->Show(0xFF, new paf::Timer(kShowTime), NULL, 0.0f);
	}
	paf::thread::RMutex::main_thread_mutex.Unlock();
	return SCE_OK;
}

/* 0x81009ECC */
int32_t TelRegStartUpGuiForJp::RunJob(uint32_t jobId)
{
	switch (jobId) {
	case kShowOperatorIconJob:
		return ShowOperatorIcon(jobId);
	case kUpdateApnListJob:
		return UpdateJpApnList(jobId);
	case kReopenApnListJob: {
		int32_t ret = UpdateJpApnList(jobId);

		if (ret != SCE_OK)
			return ret;
		if (IsJobCanceled(jobId))
			return SCE_OK;
		if (m_apnList.size() != 0) {
			paf::thread::RMutex::main_thread_mutex.Lock();
			OnApnTextBoxTapped(0, NULL, NULL, NULL);
			paf::thread::RMutex::main_thread_mutex.Unlock();
		}
		return SCE_OK;
	}
	default:
		return kErrorFailed;
	}
}

/* 0x81009F5A */
void TelRegStartUpGuiForJp::OnJobFinished(int32_t result, uint32_t jobId)
{
}

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */
