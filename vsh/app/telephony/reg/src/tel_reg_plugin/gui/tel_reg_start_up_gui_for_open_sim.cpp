/*
 * tel_reg_start_up_gui_for_open_sim.cpp: TelRegApnListItemFactory and
 * TelRegStartUpGuiForOpenSim (3.650.011-CEX: 0x8100F6D4..0x81012123).
 */
#define TEL_OBSERVABLE_IMPL_NOINLINE_CTOR
#include <stddef.h>
#include <plugin.h>
#include <thread/thread.h>
#include <timer/timer.h>
#include <widget/w_button.h>
#include <widget/w_button_base.h>
#include <widget/w_list_item.h>
#include <widget/w_list_view.h>
#include <widget/w_plane.h>
#include <widget/w_text.h>
#include "tel_shell_service_client_wrapper_factory.h"
#include "tel_reg_gui_page_transition.h"
#include "tel_reg_start_up_gui_for_open_sim.h"

namespace telephony {
namespace reg {
namespace gui {

using telephony::gui::common::TelShellServiceClientWrapperFactory;

namespace {

/* the list item's template, and its widgets: the button with its text, and the check shown
   on the current APN's */
const uint32_t kItemTemplate = 0x6204FDF1;
const uint32_t kItem = 0xBA9973E9;
const uint32_t kItemButton = 0x23BCE8C9;
const uint32_t kItemText = 0xC398AC1E;
const uint32_t kItemCheck = 0xE7E507B2;
/* the last item's text: no APN */
const uint32_t kNoApnString = 0x52D634ED;
/* how the items are named: their index */
const char kItemNameFormat[] = "%d";
/* the widest an item's text is made */
const float kTextWidthMax = 550.0f;
/* how long an item's button takes to show (ms) */
const float kButtonShowTime = 200.0f;

/* the page's template, the plane that slides in and out and the APN list */
const uint32_t kPageTemplate = 0xC28A6DC4;
const uint32_t kPagePlane = 0x48B7AC1D;
const uint32_t kApnListView = 0x2F925EEE;

/* the page's next and back buttons */
const uint32_t kNextButton = 0x31DE2B4C;
const uint32_t kBackButton = 0xC10394D9;

/* the list's cells: as wide as the list, each this high */
const float kCellWidth = 760.0f;
const float kCellHeight = 70.0f;
/* the list clips its items */
const uint32_t kListClipMode = 1;

/* the page's slide: forward, or the way back */
const int32_t kWayForward = 1;
const int32_t kWayBack = 2;

/* the page's one job */
const uint32_t kUpdateApnListJob = 0;

/* the APNs of this billing plan are not listed */
const int kHiddenBillingPlan = 3;

/* the shell service's answer when the SIM has no APN list, taken as an empty one */
const int32_t kErrorNoApnList = -2146424821;	/* 0x8010280B */
/* RunJob's error for a job the page does not have */
const int32_t kErrorFailed = -2146424319;	/* 0x80102A01 */

paf::IDParam s_pageId(TEL_REG_GUI_ID_START_UP);

/* the page adds its handlers once its APNs are listed */
TelRegStartUpGuiForOpenSim::EventHandler s_eventTable[] = {
	{ 0, 0, NULL, NULL }
};

} /* namespace */

/* 0x8100F6D4 */
TelRegApnListItemFactory::TelRegApnListItemFactory(paf::Plugin *plugin,
	paf::ui::ListView *listView, TelRegApnListListener *listener,
	const TelObjectList<TelOperatorApnInfo> &apnList, const TelOperatorApnInfo &currentApn)
	: m_plugin(plugin), m_listener(listener), m_apnList(apnList), m_currentApn(currentApn),
	  m_listView(listView), m_checkedItem(NULL), m_textWidth(0.0f)
{
}

/* 0x8100F7C6 */
TelRegApnListItemFactory::~TelRegApnListItemFactory()
{
}

/* 0x8100F890 */
paf::ui::ListItem *TelRegApnListItemFactory::Create(CreateParam &param)
{
	if (m_plugin->TemplateOpen(param.m_parent, paf::IDParam(kItemTemplate),
		    paf::Plugin::TemplateOpenParam()) != SCE_OK)
		return NULL;

	paf::ui::ListItem *item = TEL_REG_FIND_CHILD(paf::ui::ListItem, param.m_parent, kItem);

	if (item == NULL)
		return NULL;

	paf::string name = telFormatString(kItemNameFormat, param.m_cell);

	item->m_name.SetID(name.c_str());

	paf::ui::Button *button = TEL_REG_FIND_CHILD(paf::ui::Button, item, kItemButton);
	paf::ui::Text *text = TEL_REG_FIND_CHILD(paf::ui::Text, item, kItemText);

	if (button != NULL && text != NULL) {
		paf::wstring label;

		if ((uint32_t)param.m_cell == m_apnList.size()) {
			label.clear();
			label = m_plugin->GetString(paf::IDParam(kNoApnString));
		} else {
			label = TelApnInfoListUtil::GetContractName(m_apnList.at(param.m_cell),
				m_plugin);
		}
		text->SetString(label);
		text->AddEventListener(paf::ui::Handler::CB_STATE_READY,
			new paf::ui::EventCBListener(OnTextReadyCallback, this), true);
		button->m_user_data[0] = reinterpret_cast<void *>(param.m_cell);
		button->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE,
			new paf::ui::EventCBListener(OnButtonDecideCallback, this), true);
		button->Hide(0xFF, NULL, NULL, 0.0f);
		m_textWidthSet.insert(paf::map<paf::ui::Text *, bool>::value_type(text, false));
	}

	paf::ui::Widget *check = item->FindChild(paf::IDParam(kItemCheck), 0);

	if (check != NULL) {
		bool current = false;

		if ((uint32_t)param.m_cell != m_apnList.size() &&
			m_apnList.at(param.m_cell) == m_currentApn)
			current = true;
		if (current) {
			check->Show(0xFF, NULL, NULL, 0.0f);
			m_checkedItem = item;
			m_pickedApn.push_back(m_currentApn);
		} else {
			check->Hide(0xFF, NULL, NULL, 0.0f);
		}
	}
	return item;
}

/* 0x810100E2 */
void TelRegApnListItemFactory::OnButtonDecide(int32_t type, paf::ui::Handler *self)
{
	paf::ui::Widget *button = static_cast<paf::ui::Widget *>(self);

	if (button == NULL || !button->IsInherit(paf::ui::Button::TypeName()))
		return;

	if (m_checkedItem != NULL) {
		paf::ui::Plane *checked =
			TEL_REG_FIND_CHILD(paf::ui::Plane, m_checkedItem, kItemCheck);

		if (checked != NULL)
			checked->Hide(0xFF, NULL, NULL, 0.0f);
	}

	paf::ui::Plane *check = TEL_REG_FIND_CHILD(paf::ui::Plane, button, kItemCheck);

	if (check != NULL)
		check->Show(0xFF, NULL, NULL, 0.0f);
	m_checkedItem = button->m_parent != NULL &&
				button->m_parent->IsInherit(paf::ui::ListItem::TypeName())
		? static_cast<paf::ui::ListItem *>(button->m_parent)
		: NULL;

	uint32_t index = reinterpret_cast<uint32_t>(button->m_user_data[0]);
	TelObjectList<TelOperatorApnInfo> picked;

	if (index != m_apnList.size())
		picked.push_back(m_apnList.at(index));
	m_pickedApn = picked;
	m_listener->OnApnListPushed(m_pickedApn);
}

/* 0x81010566 */
void TelRegApnListItemFactory::OnTextReady(int32_t type, paf::ui::Handler *self)
{
	paf::ui::Widget *text = static_cast<paf::ui::Widget *>(self);

	if (text == NULL || !text->IsInherit(paf::ui::Text::TypeName()))
		return;

	paf::math::v4 size = *text->GetSize(0);
	float width = m_textWidth;
	paf::ui::Widget *button = text->m_parent->m_parent;

	if (size.extract_x() > width)
		width = size.extract_x();
	if (width > kTextWidthMax)
		width = kTextWidthMax;
	m_textWidth = width;

	if (button == NULL || !button->IsInherit(paf::ui::Button::TypeName()))
		return;
	button = text->m_parent->m_parent;
	if (button == NULL)
		return;

	uint32_t index = reinterpret_cast<uint32_t>(button->m_user_data[0]);

	if (m_textWidthSet[static_cast<paf::ui::Text *>(text)]) {
		button->Show(0xFF, new (telGetAllocator()) paf::Timer(kButtonShowTime), NULL, 0.0f);
	} else if (index == m_apnList.size()) {
		for (paf::map<paf::ui::Text *, bool>::iterator it = m_textWidthSet.begin();
			it != m_textWidthSet.end(); ++it) {
			if (it->second)
				continue;

			paf::math::v4 textSize = *it->first->GetSize(0);

			textSize.set_x(m_textWidth);
			it->first->SetSize(textSize);
			it->first->SetAdjust(0, 1, 0);
			it->second = true;
		}
	}
}

/* 0x810107A0 */
TelRegStartUpGuiForOpenSim::TelRegStartUpGuiForOpenSim()
	: telephony::gui::common::TelObservableImpl<TelRegGuiPage>("SceTelRegStartUpGui"),
	  m_mutex("SceTelRegStartUpGuiInitialSetupOpenSimMutex", 0),
	  m_cond(m_mutex, "SceTelRegStartUpGuiInitialSetupOpenSimCond"), m_way(kWayForward)
{
}

/* 0x81010832 */
TelRegStartUpGuiForOpenSim::~TelRegStartUpGuiForOpenSim()
{
}

/* 0x81010956 */
void TelRegStartUpGuiForOpenSim::Open(void *param)
{
	paf::thread::RMutex::main_thread_mutex.Lock();

	int32_t way = s_transition.m_direction;
	paf::ui::Widget *scene = OpenPage();

	if (scene == NULL) {
		paf::thread::RMutex::main_thread_mutex.Unlock();
		return;
	}
	if (GetPlugin()->TemplateOpen(scene, paf::IDParam(kPageTemplate),
		    paf::Plugin::TemplateOpenParam()) != SCE_OK) {
		paf::thread::RMutex::main_thread_mutex.Unlock();
		return;
	}
	m_pickedApn.clear();

	paf::ui::Widget *plane = scene->FindChild(paf::IDParam(kPagePlane), 0);

	if (plane != NULL)
		s_transition.PageIn(plane, way, OnPageInFinished, this);
	paf::thread::RMutex::main_thread_mutex.Unlock();

	AddJob(kUpdateApnListJob);
	m_mutex.Lock();
	m_cond.Wait(0);
	m_mutex.Unlock();
}

/* 0x81010B30 */
void TelRegStartUpGuiForOpenSim::Close()
{
	CancelJob(kUpdateApnListJob);
	paf::thread::RMutex::main_thread_mutex.Lock();
	s_transition.BackgroundOut(m_way);
	TelRegGuiPageTransition::SlideOut(m_way, m_scene->FindChild(paf::IDParam(kPagePlane), 0),
		OnSlideOutFinished, this);
	paf::thread::RMutex::main_thread_mutex.Unlock();

	m_mutex.Lock();
	m_cond.Wait(0);
	m_mutex.Unlock();

	paf::thread::RMutex::main_thread_mutex.Lock();
	ClosePage();
	paf::thread::RMutex::main_thread_mutex.Unlock();
}

/* 0x81010C44 */
void TelRegStartUpGuiForOpenSim::Update(void *param)
{
}

/* 0x81010C46 */
const TelRegStartUpGuiForOpenSim::EventHandler *TelRegStartUpGuiForOpenSim::GetEventTable()
{
	return s_eventTable;
}

/* 0x81010C50 */
TelRegStartUpGuiForOpenSim *TelRegStartUpGuiForOpenSim::GetEventTarget()
{
	return this;
}

/* 0x81010C52 */
void TelRegStartUpGuiForOpenSim::OnInit(int32_t type, paf::ui::Handler *self,
					paf::ui::Event *event, void *userdata)
{
	paf::ui::Button *next = TEL_REG_FIND_CHILD(paf::ui::Button, m_scene, kNextButton);

	if (next != NULL)
		next->Disable(false);
}

/* 0x81010DD6 */
void TelRegStartUpGuiForOpenSim::OnNext(int32_t type, paf::ui::Handler *self,
					paf::ui::Event *event, void *userdata)
{
	paf::ui::Button *next = TEL_REG_FIND_CHILD(paf::ui::Button, m_scene, kNextButton);

	if (next != NULL) {
		bool enabled = next->IsButtonEnabled();

		next->Disable(false);
		if (!enabled)
			return;
	}
	m_way = kWayForward;

	paf::ui::Button *back = TEL_REG_FIND_CHILD(paf::ui::Button, m_scene, kBackButton);

	if (back != NULL)
		back->Disable(false);

	if (m_pickedApn.size() == 0) {
		TelEventInfo canceled(TEL_REG_GUI_EVENT_CANCELED, -1, -1);

		NotifyObservers(canceled);
	} else {
		TelOperatorApnInfoEvent picked(TEL_REG_GUI_EVENT_APN_SELECTED, -1, -1);

		picked.SetData(m_pickedApn.at(0));
		NotifyObservers(picked);
	}
}

/* 0x8101119E */
void TelRegStartUpGuiForOpenSim::OnBack(int32_t type, paf::ui::Handler *self,
					paf::ui::Event *event, void *userdata)
{
	m_way = kWayBack;

	paf::ui::Button *back = TEL_REG_FIND_CHILD(paf::ui::Button, m_scene, kBackButton);

	if (back != NULL)
		back->Disable(false);

	paf::ui::Button *next = TEL_REG_FIND_CHILD(paf::ui::Button, m_scene, kNextButton);

	if (next != NULL)
		next->Disable(false);

	TelEventInfo backEvent(TEL_REG_GUI_EVENT_BACK, -1, -1);

	NotifyObservers(backEvent);
}

/* 0x810114B0 */
paf::IDParam TelRegStartUpGuiForOpenSim::GetPageId() const
{
	return s_pageId;
}

/* 0x810114D8 */
void TelRegStartUpGuiForOpenSim::OnApnListPushed(const TelObjectList<TelOperatorApnInfo> &apnList)
{
	m_pickedApn = apnList;

	paf::ui::Button *next = TEL_REG_FIND_CHILD(paf::ui::Button, m_scene, kNextButton);

	if (next != NULL)
		next->Enable(false);
}

/* 0x810116BA */
int32_t TelRegStartUpGuiForOpenSim::UpdateOpenSimApnList(uint32_t jobId)
{
	TelephonyResult ret;

	if (IsJobCanceled(jobId))
		return SCE_OK;

	TelObjectList<TelOperatorApnInfo> apnList;

	ret = TelShellServiceClientWrapperFactory::GetInstance()->GetApnInfoList(&apnList);
	if (ret.GetCode() == kErrorNoApnList)
		ret.SetCode(TEL_OK);
	if (ret.GetCode() != TEL_OK)
		return ret.GetCode();

	for (paf::vector<TelOperatorApnInfo>::iterator it = apnList.begin(); it != apnList.end();) {
		if (it->GetBillingPlan() == kHiddenBillingPlan)
			it = apnList.erase(it);
		else
			++it;
	}

	bool initialized = false;

	ret = TelShellServiceClientWrapperFactory::GetInstance()->IsApnInfoInitialized(
		&initialized);
	if (ret.GetCode() != TEL_OK)
		return ret.GetCode();

	TelOperatorApnInfo currentApn;

	ret = TelShellServiceClientWrapperFactory::GetInstance()->GetCurrentApnInfo(&currentApn);
	if (ret.GetCode() != TEL_OK)
		return ret.GetCode();
	if (IsJobCanceled(jobId))
		return SCE_OK;

	paf::thread::RMutex::main_thread_mutex.Lock();

	paf::ui::Button *next = TEL_REG_FIND_CHILD(paf::ui::Button, m_scene, kNextButton);

	if (next == NULL) {
		paf::thread::RMutex::main_thread_mutex.Unlock();
		return SCE_OK;
	}
	AddEventHandler(m_scene, paf::IDParam(kNextButton), paf::ui::ButtonBase::CB_BTN_DECIDE,
		&TelRegStartUpGuiForOpenSim::OnNext, NULL);

	/* the current APN picked where it is listed */
	paf::vector<TelOperatorApnInfo>::iterator it = apnList.begin();

	while (it != apnList.end() && !(*it == currentApn))
		++it;
	if (it != apnList.end()) {
		m_pickedApn.push_back(*it);
		next->Enable(false);
	} else {
		next->Disable(false);
	}

	paf::ui::Button *back = TEL_REG_FIND_CHILD(paf::ui::Button, m_scene, kBackButton);

	if (back != NULL)
		AddEventHandler(m_scene, paf::IDParam(kBackButton),
			paf::ui::ButtonBase::CB_BTN_DECIDE, &TelRegStartUpGuiForOpenSim::OnBack,
			NULL);

	paf::ui::ListView *list = TEL_REG_FIND_CHILD(paf::ui::ListView, m_scene, kApnListView);

	if (list != NULL) {
		list->SetItemFactory(new (telGetAllocator()) TelRegApnListItemFactory(GetPlugin(),
			list, this, apnList, currentApn));
		list->InsertSegment(0, 1);
		list->SetCellSizeDefault(0, paf::math::v4(kCellWidth, kCellHeight, 0.0f, 0.0f));
		list->InsertCell(0, 0, apnList.size() + 1);
		list->m_clip_mode = kListClipMode;

		paf::math::v4 cellSize(kCellWidth, kCellHeight, 0.0f, 0.0f);
		float margin = cellSize.extract_x() * (float)(apnList.size() + 1);

		list->SetGenerateMargin(paf::math::v2(margin, margin));
	}
	paf::thread::RMutex::main_thread_mutex.Unlock();
	return SCE_OK;
}

/* 0x81012060 */
int32_t TelRegStartUpGuiForOpenSim::RunJob(uint32_t jobId)
{
	if (jobId != kUpdateApnListJob)
		return kErrorFailed;
	return UpdateOpenSimApnList(jobId);
}

/* 0x81012074 */
void TelRegStartUpGuiForOpenSim::OnJobFinished(int32_t result, uint32_t jobId)
{
}

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */
