/*
 * tel_reg_start_up_gui_for_default.cpp: TelRegStartUpGuiForDefault
 * (3.650.011-CEX: 0x81012124..0x81013E1F).
 */
#define TEL_OBSERVABLE_IMPL_NOINLINE_CTOR
#include <stddef.h>
#include <plugin.h>
#include <graphics/text/text_layout.h>
#include <thread/thread.h>
#include <timer/timer.h>
#include <widget/core/handler.h>
#include <widget/w_text.h>
#include <widget/w_text_box.h>
#include "tel_shell_service_client_wrapper_factory.h"
#include "tel_reg_gui_page_transition.h"
#include "tel_reg_start_up_gui_for_default.h"

namespace telephony {
namespace reg {
namespace gui {

using telephony::gui::common::TelShellServiceClientWrapperFactory;

namespace {

/* the page's widgets: a template opened into the content plane with the title, and the APN
   text box under its label; the text box opens a template of its own with the APN's text */
const uint32_t kContentPlane = 0x1C5ECC3F;
const uint32_t kContentTemplate = 0xB7DB7B59;
const uint32_t kTitleText = 0x8BA107CC;
const uint32_t kTitleString = 0x33D0B25C;
const uint32_t kApnLabelText = 0x2CB95698;
const uint32_t kApnLabelString = 0x37EC9CBF;
const uint32_t kApnTextBox = 0xE83E446E;
const uint32_t kApnTextTemplate = 0x00EEA4D4;
const uint32_t kApnText = 0xCEAA01FE;
const uint32_t kNoApnString = 0xB8A55B5E;

/* the APN's text narrower than this is condensed to fit the text box, a wider one ellipsized */
const float kApnTextCondenseWidth = 520.0f;

/* the page's jobs: the page shown, the APNs listed, and listed again with the APN list
   opened */
const uint32_t kShowPageJob = 0;
const uint32_t kUpdateApnListJob = 1;
const uint32_t kReopenApnListJob = 2;

/* how long the page takes to show (ms) */
const float kShowTime = 300.0f;

/* the general logic's status when it cannot be read */
const int kGeneralLogicStatusConditionError = 4;

/* the APNs of this billing plan are not listed */
const int kHiddenBillingPlan = 3;

/* RunJob's error for a job the page does not have */
const int32_t kErrorFailed = -2146424319;	/* 0x80102A01 */

paf::IDParam s_pageId(TEL_REG_GUI_ID_START_UP);

/* the page adds its handlers as its jobs finish */
TelRegStartUpGuiForDefault::EventHandler s_eventTable[] = {
	{ 0, 0, NULL, NULL }
};

} /* namespace */

/* 0x81012124 */
TelRegStartUpGuiForDefault::TelRegStartUpGuiForDefault() : m_apnListHandle(-1)
{
}

/* 0x81012188 */
TelRegStartUpGuiForDefault::~TelRegStartUpGuiForDefault()
{
}

/* 0x810122AA */
void TelRegStartUpGuiForDefault::Open(void *param)
{
	paf::thread::RMutex::main_thread_mutex.Lock();
	OpenPage();

	int32_t ret = GetPlugin()->TemplateOpen(m_scene->FindChild(paf::IDParam(kContentPlane), 0),
		paf::IDParam(kContentTemplate), paf::Plugin::TemplateOpenParam());

	if (ret == SCE_OK) {
		paf::ui::Text *title = TEL_REG_FIND_CHILD(paf::ui::Text, m_scene, kTitleText);

		if (title != NULL)
			title->SetString(
				paf::wstring(GetPlugin()->GetString(paf::IDParam(kTitleString))));

		paf::ui::Text *label = TEL_REG_FIND_CHILD(paf::ui::Text, m_scene, kApnLabelText);

		if (label != NULL)
			label->SetString(
				paf::wstring(GetPlugin()->GetString(paf::IDParam(kApnLabelString))));

		paf::ui::TextBox *apnTextBox =
			TEL_REG_FIND_CHILD(paf::ui::TextBox, m_scene, kApnTextBox);

		if (apnTextBox != NULL &&
		    GetPlugin()->TemplateOpen(apnTextBox, paf::IDParam(kApnTextTemplate),
			    paf::Plugin::TemplateOpenParam()) == SCE_OK) {
			paf::ui::Text *apnText = TEL_REG_FIND_CHILD(paf::ui::Text, apnTextBox, kApnText);

			if (apnText != NULL)
				apnText->AddEventListener(paf::ui::Handler::CB_STATE_READY,
					new paf::ui::EventCBListener(OnApnTextReadyCallback, this), true);
		}
	}
	m_scene->Hide(0xFF, NULL, NULL, 0.0f);
	AddJob(kShowPageJob);
	AddJob(kUpdateApnListJob);
	paf::thread::RMutex::main_thread_mutex.Unlock();
}

/* 0x81012BCA */
void TelRegStartUpGuiForDefault::Close()
{
	paf::thread::RMutex::main_thread_mutex.Lock();
	TelRegApnListDialog::Close(m_apnListHandle);
	ClosePage();
	paf::thread::RMutex::main_thread_mutex.Unlock();
}

/* 0x81012BF6 */
void TelRegStartUpGuiForDefault::Update(void *param)
{
	AddJob(kReopenApnListJob);
}

/* 0x81012C02 */
paf::IDParam TelRegStartUpGuiForDefault::GetPageId() const
{
	return s_pageId;
}

/* 0x81012C2A */
const TelRegStartUpGuiForDefault::EventHandler *TelRegStartUpGuiForDefault::GetEventTable()
{
	return s_eventTable;
}

/* 0x81012C34 */
TelRegStartUpGuiForDefault *TelRegStartUpGuiForDefault::GetEventTarget()
{
	return this;
}

/* 0x81012C36 */
void TelRegStartUpGuiForDefault::OnApnTextBoxTapped(int32_t type, paf::ui::Handler *self,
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

/* 0x81012DC0 */
void TelRegStartUpGuiForDefault::SetApnText(const paf::wstring &text)
{
	paf::ui::Text *apnText = TEL_REG_FIND_CHILD(paf::ui::Text, m_scene, kApnText);

	if (apnText != NULL)
		apnText->SetString(text);
}

/* 0x81012F50 */
void TelRegStartUpGuiForDefault::OnApnListPushed(
	const TelObjectList<TelOperatorApnInfo> &apnList)
{
	m_apnListHandle = -1;
	if (apnList.size() == 0)
		return;

	paf::ui::TextBox *apnTextBox = TEL_REG_FIND_CHILD(paf::ui::TextBox, m_scene, kApnTextBox);

	if (apnTextBox != NULL) {
		SetApnText(TelApnInfoListUtil::GetContractName(apnList.at(0), GetPlugin()));
		m_currentApn = apnList.at(0);
	}

	TelOperatorApnInfoEvent changed(TEL_REG_GUI_EVENT_APN_LIST_DID_CHANGE, -1, -1);

	changed.SetData(apnList.at(0));
	NotifyObservers(changed);
}

/* 0x81013234 */
void TelRegStartUpGuiForDefault::OnApnTextReady(int32_t type, paf::ui::Handler *self,
						paf::ui::Event *event, void *userdata)
{
	paf::ui::Widget *apnText = static_cast<paf::ui::Widget *>(self);

	if (apnText == NULL || !apnText->IsInherit(paf::ui::Text::TypeName()))
		return;

	paf::math::v4 size = *apnText->GetSize(0);
	paf::wstring text;

	apnText->GetString(text);

	paf::ui::TextBox *apnTextBox =
		TEL_REG_FIND_CHILD(paf::ui::TextBox, apnText->m_scene, kApnTextBox);

	if (apnTextBox != NULL) {
		if (size.extract_x() < kApnTextCondenseWidth) {
			apnTextBox->SetLayoutAttribute(paf::graph::TextLayoutAttribute_CondenseX, 1);
			apnTextBox->SetLayoutAttribute(paf::graph::TextLayoutAttribute_Ellipsis, 0);
		} else {
			apnTextBox->SetLayoutAttribute(paf::graph::TextLayoutAttribute_CondenseX, 0);
			apnTextBox->SetLayoutAttribute(paf::graph::TextLayoutAttribute_Ellipsis, 1);
		}
		apnTextBox->SetString(text);
	}
}

/* 0x8101346E */
int32_t TelRegStartUpGuiForDefault::UpdateDefaultApnList(uint32_t jobId)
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
	for (paf::vector<TelOperatorApnInfo>::iterator it = apnList.begin(); it != apnList.end();) {
		if (it->GetBillingPlan() == kHiddenBillingPlan)
			it = apnList.erase(it);
		else
			++it;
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
	if (flightMode != 0 || !wwanEnabled || status == kGeneralLogicStatusConditionError)
		apnList.clear();
	if (status == kGeneralLogicStatusConditionError)
		currentApn.clear();
	if (IsJobCanceled(jobId))
		return SCE_OK;

	paf::thread::RMutex::main_thread_mutex.Lock();

	paf::ui::TextBox *apnTextBox = TEL_REG_FIND_CHILD(paf::ui::TextBox, m_scene, kApnTextBox);

	if (apnTextBox != NULL) {
		paf::wstring text;

		if (currentApn.size() != 0) {
			m_currentApn = currentApn[0];
			text = TelApnInfoListUtil::GetContractName(m_currentApn, GetPlugin());
		} else {
			text = GetPlugin()->GetString(paf::IDParam(kNoApnString));
		}
		SetApnText(text);
		DeleteEventHandler(apnTextBox, paf::IDParam(kApnTextBox));
		AddEventHandler(apnTextBox->m_parent, paf::IDParam(kApnTextBox),
			paf::ui::TextBox::CB_TEXT_BOX_TAPPED,
			&TelRegStartUpGuiForDefault::OnApnTextBoxTapped, NULL);
	}
	m_apnList = apnList;
	paf::thread::RMutex::main_thread_mutex.Unlock();
	return SCE_OK;
}

/* 0x81013C10 */
int32_t TelRegStartUpGuiForDefault::ShowPage()
{
	paf::thread::RMutex::main_thread_mutex.Lock();
	m_scene->Show(0xFF, new paf::Timer(kShowTime), NULL, 0.0f);
	paf::thread::RMutex::main_thread_mutex.Unlock();
	return SCE_OK;
}

/* 0x81013CDC */
int32_t TelRegStartUpGuiForDefault::RunJob(uint32_t jobId)
{
	switch (jobId) {
	case kShowPageJob:
		return ShowPage();
	case kUpdateApnListJob:
		return UpdateDefaultApnList(jobId);
	case kReopenApnListJob: {
		int32_t ret = UpdateDefaultApnList(jobId);

		if (ret != SCE_OK)
			return ret;
		if (!IsJobCanceled(jobId)) {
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

/* 0x81013D60 */
void TelRegStartUpGuiForDefault::OnJobFinished(int32_t result, uint32_t jobId)
{
}

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */
