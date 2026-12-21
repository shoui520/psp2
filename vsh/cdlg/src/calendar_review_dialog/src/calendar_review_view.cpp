/*
 * CalendarReviewView: DialogPage controller hosting the subview stack
 * (ScheduleListView, ScheduleDetailView, CalendarSelectView), wait/message
 * dialogs, options popup menu, and Store/URI/Mail/Maps launchers
 * (0x810020ee..0x81004b78).
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <std/string>
#include <common/char_encoding.h>
#include <framework.h>
#include <http/http.h>
#include <math/using_vectormath/v4.h>
#include <plugin.h>
#include <timer/timer.h>
#include <versatileparam/idparam.h>
#include <widget/core/widget.h>
#include <widget/w_scene.h>
#include "../../../app/shell/popup_list.h"
#include "../../msg_dialog/msg_dialog_util.h"
#include "cal_ui_const.h"
#include "cal_ical_const.h"
#include "calendar_review_dialog_plugin.h"

extern "C" int sceAppMgrLaunchAppByUri(int flags, const char *uri);

using namespace paf;

/* RCO resource hashes for page_calendar_review (0x911121E2) */
static const uint32_t kHashPageCalendarReview = 0x911121E2u;
static const uint32_t kHashPlaneBg            = 0x9FA39B7Du;
static const uint32_t kHashPlaneContent       = 0x9C9138BFu;
static const uint32_t kHashBtnOption          = 0x47ADD6AAu;
static const uint32_t kHashBtnBack            = 0xA97AFCDAu;
static const uint32_t kHashBtnClose           = 0xC74A06B0u;
static const uint32_t kHashTextTitle          = 0x0D53E029u;
static const uint32_t kHashTmplBackBtn        = 0xA3CFC713u;
static const uint32_t kHashTmplOptionBtn      = 0x1E633C95u;
static const uint32_t kHashMsgTitleList       = 0xB38F59FAu;
static const uint32_t kHashMsgTitleDetail     = 0x93F80621u;
static const uint32_t kHashMsgAddToCal        = 0x5A7E8A00u;
static const uint32_t kHashMsgWaitRegister    = 0x632B6733u;
static const uint32_t kHashMsgNoWritableCal   = 0x6AAD8393u;
static const uint32_t kHashMsgTooManyEvents   = 0x566D82DFu;
static const uint32_t kHashMsgNoCalendar      = 0x83C60FD3u;
static const uint32_t kHashMsgInvalidParam    = 0x3FA09698u;
static const uint32_t kHashMsgScheduleLimit   = 0x33E7232Du;
static const uint32_t kHashMsgUnsupported     = 0xE2A2DDCCu;
static const uint32_t kHashMsgGenericError    = 0xC51AA4A4u;

CalendarReviewView::CalendarReviewView(Plugin *plugin)
	: DialogPage(plugin, IDParam(kHashPageCalendarReview), Plugin::PageOpenParam()),
	  m_closeOnMsgClose(false),
	  m_closeResult(0),
	  m_currentView(NULL),
	  m_detailView(NULL),
	  m_listView(NULL),
	  m_selectView(NULL),
	  m_mode(0),
	  m_reserved(0),
	  m_infobarShown(1),
	  m_bgColor(1.0f, 1.0f, 1.0f, 1.0f),
	  m_pageSize(kCalScreenSizeWithInfobar)
{
	m_closeParam.transition_type = Plugin::TransitionType_SlideFromBottom;
	paf::Timer *timer = new paf::Timer(500.0f, 21, 0, -1, 0);
	m_closeParam.timer = timer;
}

CalendarReviewView::~CalendarReviewView()
{
}

int CalendarReviewView::Initialize()
{
	CalendarReviewModel *model = CalendarReviewModelManager::Instance()->GetReviewModel();
	if (model != NULL) {
		model->Initialize();
		model->AddListener(this);
	}
	AvatarModel *avatar = CalendarReviewModelManager::Instance()->GetAvatarModel();
	if (avatar != NULL)
		avatar->Initialize();
	return 0;
}

int CalendarReviewView::OnDestroy()
{
	AvatarModel *avatar = CalendarReviewModelManager::Instance()->GetAvatarModel();
	if (avatar != NULL)
		avatar->Terminate();

	CalendarReviewModel *model = CalendarReviewModelManager::Instance()->GetReviewModel();
	if (model != NULL) {
		model->RemoveListener(this);
		model->Terminate();
	}
	CalendarReviewModelManager::Destroy();
	return 0;
}

void CalendarReviewView::SetBgColor(SceInt32 infobarShown, const math::v4 &color)
{
	m_infobarShown = infobarShown;
	m_pageSize = (infobarShown != 0) ? kCalScreenSizeWithInfobar : kCalScreenSizeFull;
	m_bgColor = color;
}

int CalendarReviewView::SetSource(const string &icsPath, memory::HeapAllocator *heap)
{
	CalendarReviewModel *model = CalendarReviewModelManager::Instance()->GetReviewModel();
	if (model != NULL)
		model->SetSource(icsPath, heap);
	return 0;
}

int CalendarReviewView::OpenWithMode(SceInt32 mode)
{
	m_closeOnMsgClose = false;
	m_closeResult = 0;
	m_mode = mode;

	int ret = DialogPage::Open();
	if (ret >= 0) {
		AddInputHandler(this);
		EnableInputHandler(this);
	}
	return ret;
}

void CalendarReviewView::DestroySubview(int viewId)
{
	CalendarViewBase *view = NULL;

	if (viewId == CALREV_SUBVIEW_LIST) {
		view = m_listView;
		m_listView = NULL;
	} else if (viewId == CALREV_SUBVIEW_DETAIL) {
		view = m_detailView;
		m_detailView = NULL;
	} else if (viewId == CALREV_SUBVIEW_CAL_SEL) {
		view = m_selectView;
		m_selectView = NULL;
	} else {
		return;
	}

	if (view != NULL) {
		view->Destroy();
		view->RemoveListener(this);
		delete view;
	}
}

int CalendarReviewView::CloseView()
{
	DisableInputHandler(this);
	RemoveInputHandler(this);
	DestroySubview(CALREV_SUBVIEW_LIST);
	DestroySubview(CALREV_SUBVIEW_DETAIL);
	DestroySubview(CALREV_SUBVIEW_CAL_SEL);
	return DialogPage::Close();
}

ui::Widget *CalendarReviewView::GetContentContainer()
{
	ui::Widget *bg = FindChild(IDParam(kHashPlaneBg), 2);
	if (bg != NULL)
		return bg->FindChild(IDParam(kHashPlaneContent), 2);
	return NULL;
}

void CalendarReviewView::CreateSubview(int viewId)
{
	CalendarViewBase *view = NULL;

	if (viewId == CALREV_SUBVIEW_LIST) {
		view = m_listView;
		if (view == NULL) {
			ScheduleListView *listView = new ScheduleListView(m_plugin);
			view = listView;
			m_listView = (listView != NULL && listView->IsTypeOf(CalendarViewBase::TypeName()))
				? listView : NULL;
		}
	} else if (viewId == CALREV_SUBVIEW_DETAIL) {
		view = m_detailView;
		if (view == NULL) {
			ScheduleDetailView *detailView = new ScheduleDetailView(m_plugin);
			view = detailView;
			m_detailView = (detailView != NULL && detailView->IsTypeOf(CalendarViewBase::TypeName()))
				? detailView : NULL;
		}
	} else if (viewId == CALREV_SUBVIEW_CAL_SEL) {
		view = m_selectView;
		if (view == NULL) {
			CalendarSelectView *selectView = new CalendarSelectView(m_plugin);
			view = selectView;
			m_selectView = (selectView != NULL && selectView->IsTypeOf(CalendarViewBase::TypeName()))
				? selectView : NULL;
		}
	} else {
		return;
	}

	if (view != NULL) {
		if (view->GetRoot() == NULL) {
			view->AddListener(this);
			view->Create(GetContentContainer());
			view->Show(0.0f, 0.0f);
		}
		m_currentView = view;
	}
}

void CalendarReviewView::HideOptionButton()
{
	ui::Widget *btn = FindChild(IDParam(kHashBtnOption), 0);
	if (btn != NULL)
		btn->Hide(0.0f, 0.0f);
}

void CalendarReviewView::HideBackButton()
{
	ui::Widget *btn = FindChild(IDParam(kHashBtnBack), 0);
	if (btn != NULL)
		btn->Hide(0.0f, 0.0f);
}

void CalendarReviewView::ShowOptionButton()
{
	ui::Widget *btn = FindChild(IDParam(kHashBtnOption), 0);
	if (btn != NULL)
		btn->Show(0xFF, NULL, NULL, 0.0f);
}

void CalendarReviewView::ShowBackButton()
{
	ui::Widget *btn = FindChild(IDParam(kHashBtnBack), 0);
	if (btn != NULL)
		btn->Show(0xFF, NULL, NULL, 0.0f);
}

void CalendarReviewView::UpdateHeaderButtons()
{
	if (m_viewStack.empty())
		return;

	int top = m_viewStack.back();
	if (top == CALREV_SUBVIEW_LIST) {
		HideBackButton();
		ShowOptionButton();
	} else if (top == CALREV_SUBVIEW_DETAIL) {
		CalendarReviewModel *model = CalendarReviewModelManager::Instance()->GetReviewModel();
		if (model != NULL) {
			if (model->GetScheduleCount() <= 1)
				HideBackButton();
			else
				ShowBackButton();
		}
		ShowOptionButton();
	} else if (top == CALREV_SUBVIEW_CAL_SEL) {
		HideBackButton();
		HideOptionButton();
	}
}

void CalendarReviewView::SetTitleText(const IDParam &textId)
{
	ui::Widget *title = FindChild(IDParam(kHashTextTitle), 0);
	if (title != NULL) {
		const wchar_t *str = m_plugin->GetString(textId);
		wstring wtext(str != NULL ? str : L"");
		title->SetString(wtext);
	}
}

void CalendarReviewView::UpdateTitleText()
{
	IDParam titleId("");
	if (!m_viewStack.empty()) {
		int top = m_viewStack.back();
		if (top == CALREV_SUBVIEW_LIST)
			titleId.m_idhash = kHashMsgTitleList;
		else if (top == CALREV_SUBVIEW_DETAIL)
			titleId.m_idhash = kHashMsgTitleDetail;
		else if (top == CALREV_SUBVIEW_CAL_SEL)
			titleId.m_idhash = kHashMsgAddToCal;
	}
	SetTitleText(titleId);
}

void CalendarReviewView::RefreshCurrentView()
{
	CalendarReviewModel *model = CalendarReviewModelManager::Instance()->GetReviewModel();
	if (model == NULL)
		return;

	UpdateTitleText();
	UpdateHeaderButtons();

	ui::Widget *closeBtn = FindChild(IDParam(kHashBtnClose), 0);
	if (closeBtn != NULL) {
		closeBtn->SetFocusRootState(0);
		ui::Widget *backBtn = FindChild(IDParam(kHashBtnBack), 0);
		if (backBtn != NULL)
			closeBtn->SetFocusDirectionWidget(2, backBtn);
	}

	if (m_currentView != NULL) {
		if (!m_viewStack.empty() && m_viewStack.back() == CALREV_SUBVIEW_CAL_SEL) {
			if (model->GetCalendarCount() != 0)
				m_currentView->Update();
			else
				model->StartReadCalendarList();
		} else {
			m_currentView->Update();
		}
	}
}

int CalendarReviewView::StartLoad()
{
	CalendarReviewModel *model = CalendarReviewModelManager::Instance()->GetReviewModel();
	if (model != NULL)
		model->StartParseIcs();
	return 0;
}

void CalendarReviewView::OptionPopupSelectCB(int index, const ShellPopupListItem *item,
					     void *userdata)
{
	(void)item;
	CalendarReviewView *self = static_cast<CalendarReviewView *>(userdata);
	if (index == 0 && self != NULL)
		self->PushView(CALREV_SUBVIEW_CAL_SEL);
}

void CalendarReviewView::OpenOptionPopup(ui::Widget *anchor)
{
	ShellPopupListParam param(3, m_plugin);
	param.minSize[0] = 200.0f;
	param.minSize[1] = 50.0f;
	param.maxSize[0] = 760.0f;
	param.maxSize[1] = 0.0f;
	param.padding[0] = 20.0f;
	param.padding[1] = 20.0f;
	param.anchor = anchor;
	param.anchorOffset[0] = 30.0f;
	param.anchorOffset[1] = 0.0f;

	const wchar_t *label = m_plugin->GetString(IDParam(kHashMsgAddToCal));
	param.texts.push_back(wstring(label != NULL ? label : L""));
	param.type = 3;
	param.SetSelectCallback(OptionPopupSelectCB, this);
	shellPopupListOpen(&param, 0, 0);
}

void CalendarReviewView::OpenWaitDialog()
{
	if (m_plugin == NULL)
		return;
	GuiDialogParam param;
	param.plugin = m_plugin;
	param.textId = IDParam(kHashMsgWaitRegister);
	m_waitDialog.Open(param);
}

void CalendarReviewView::OpenErrorDialog(SceInt32 errorCode)
{
	if (m_messageDialog.IsOpen() || m_plugin == NULL)
		return;

	GuiDialogParam param;
	param.plugin = m_plugin;
	param.type = errorCode;
	param.option.flags = 21;

	switch (errorCode) {
	case -1:
		param.textId = IDParam(kHashMsgNoWritableCal);
		param.defaultButton = 0;
		break;
	case CALENDAR_REVIEW_ERR_TOO_MANY_EVENTS: {
		char numBuf[64];
		sce_paf_snprintf(numBuf, sizeof(numBuf), "%lld", (long long)50);
		string utf8Num(numBuf);
		wstring utf16Num;
		common::Utf8ToUtf16(utf8Num, &utf16Num, 0);
		const wchar_t *fmt = m_plugin->GetString(IDParam(kHashMsgTooManyEvents));
		param.text = MsgDialogFormat(fmt, utf16Num.c_str());
		param.defaultButton = 0;
		break;
	}
	case CALENDAR_REVIEW_ERR_NO_CALENDAR:
		param.textId = IDParam(kHashMsgNoCalendar);
		param.defaultButton = 0;
		break;
	case CALENDAR_REVIEW_ERR_INVALID_PARAM:
		param.textId = IDParam(kHashMsgInvalidParam);
		param.defaultButton = 0;
		break;
	case (int)0x80108660u:
		param.textId = IDParam(kHashMsgScheduleLimit);
		param.defaultButton = 0;
		break;
	case (int)0x80108608u:
		param.textId = IDParam(kHashMsgUnsupported);
		param.defaultButton = 0;
		break;
	default:
		param.textId = IDParam(kHashMsgGenericError);
		param.defaultButton = 1;
		break;
	}

	m_messageDialog.AddListener(this);
	if (param.defaultButton == 1 || param.textId.GetIDHash() == kHashMsgGenericError)
		param.buttonCount = 1;
	if (m_messageDialog.Open(param) != 0)
		m_messageDialog.RemoveListener(this);
}

void CalendarReviewView::PushView(int viewId)
{
	int cur = m_viewStack.empty() ? CALREV_SUBVIEW_NONE : m_viewStack.back();
	DestroySubview(cur);
	CreateSubview(viewId);
	m_viewStack.push_back(static_cast<CalendarReviewSubviewId>(viewId));
	RefreshCurrentView();
}

void CalendarReviewView::PopView()
{
	if (m_viewStack.empty())
		return;
	DestroySubview(m_viewStack.back());
	m_viewStack.pop_back();
	int next = m_viewStack.empty() ? CALREV_SUBVIEW_NONE : m_viewStack.back();
	CreateSubview(next);
	RefreshCurrentView();
}

void CalendarReviewView::OnInit(int32_t type, ui::Handler *self, ui::Event *e)
{
	(void)type;
	(void)self;
	(void)e;

	ui::Widget *bg = FindChild(IDParam(kHashPlaneBg), 2);
	if (bg != NULL) {
		bg->SetColor(m_bgColor);
		bg->SetSize(m_pageSize);
		if (m_infobarShown != 0) {
			math::v4 pos(0.0f, -32.0f, 0.0f, 0.0f);
			bg->SetPos(pos);
			bg->SetSize(kCalScreenSizeWithInfobar);
		} else {
			bg->SetSize(kCalScreenSizeFull);
		}
		ui::Widget *content = bg->FindChild(IDParam(kHashPlaneContent), 0);
		if (content != NULL) {
			content->SetSize(m_infobarShown != 0
					 ? kCalContentSizeWithInfobar
					 : kCalContentSizeFull);
		}
	}

	ui::Scene *root = GetRoot();
	if (root != NULL) {
		Plugin::TemplateOpenParam tmplParam;
		m_plugin->TemplateOpen(root, IDParam(kHashTmplBackBtn), tmplParam);
		ui::Widget *backBtn = FindChild(IDParam(kHashBtnBack), 0);
		if (backBtn != NULL) {
			backBtn->SetParent(backBtn->m_parent, NULL, 6);
			backBtn->Hide(0.0f, 0.0f);
			MakeButton(backBtn);
		}

		if (m_mode != 1) {
			Plugin::TemplateOpenParam optTmplParam;
			m_plugin->TemplateOpen(root, IDParam(kHashTmplOptionBtn), optTmplParam);
			ui::Widget *optBtn = FindChild(IDParam(kHashBtnOption), 0);
			if (optBtn != NULL) {
				optBtn->SetParent(optBtn->m_parent, NULL, 6);
				MakeButton(optBtn);
			}
		}
	}

	ui::Widget *closeBtn = FindChild(IDParam(kHashBtnClose), 0);
	if (closeBtn != NULL) {
		closeBtn->SetParent(closeBtn->m_parent, NULL, 6);
		ScePafWidget_EC6175D6(closeBtn, true);
		MakeButton(closeBtn);
	}
}

void CalendarReviewView::OnDecide(int32_t type, ui::Handler *self, ui::Event *e)
{
	(void)type;
	(void)e;
	ui::Widget *widget = static_cast<ui::Widget *>(self);
	uint32_t idHash = widget->m_name.GetIDHash();

	if (idHash == kHashBtnClose) {
		if (m_detailView != NULL)
			m_detailView->CancelAvatarJobs();
		Notify(CALREV_VIEW_EVENT_OK, NULL);
	} else if (idHash == kHashBtnBack) {
		PopView();
	} else if (idHash == kHashBtnOption) {
		OpenOptionPopup(widget);
	}
}

void CalendarReviewView::OnHidden()
{
	Notify(CALREV_VIEW_EVENT_CLOSED, NULL);
}

int CalendarReviewView::LaunchStoreUri(const string &id, int storeKind)
{
	char uriBuf[1024];

	memset(uriBuf, 0, sizeof(uriBuf));
	if (storeKind == 0)
		sce_paf_snprintf(uriBuf, sizeof(uriBuf), "psns:browse?product=%s", id.c_str());
	else if (storeKind == 1)
		sce_paf_snprintf(uriBuf, sizeof(uriBuf), "psns:browse?category=%s", id.c_str());
	else
		return 0;

	return sceAppMgrLaunchAppByUri(0x60000, uriBuf);
}

void CalendarReviewView::HandleDetailAction(int action, const string *arg)
{
	if (arg == NULL)
		return;

	switch (action) {
	case CALREV_DETAIL_STORE_PRODUCT:
		LaunchStoreUri(*arg, 0);
		break;
	case CALREV_DETAIL_STORE_CATEGORY:
		LaunchStoreUri(*arg, 1);
		break;
	case CALREV_DETAIL_LAUNCH_URI: {
		char uriBuf[1024];
		memset(uriBuf, 0, sizeof(uriBuf));
		sce_paf_snprintf(uriBuf, sizeof(uriBuf), "%s", arg->c_str());
		sceAppMgrLaunchAppByUri(0x60000, uriBuf);
		break;
	}
	case CALREV_DETAIL_LAUNCH_MAILTO: {
		string body("");
		char uriBuf[1024];
		memset(uriBuf, 0, sizeof(uriBuf));
		sce_paf_snprintf(uriBuf, sizeof(uriBuf), "mailto:%s&?body=%s\n",
				 arg->c_str(), body.c_str());
		sceAppMgrLaunchAppByUri(0x60000, uriBuf);
		break;
	}
	case CALREV_DETAIL_LAUNCH_MAP: {
		char uriBuf[1024];
		memset(uriBuf, 0, sizeof(uriBuf));
		string encoded = http::url::Encode(arg->c_str());
		sce_paf_snprintf(uriBuf, sizeof(uriBuf),
				 "http://maps.google.com/maps?q=%s", encoded.c_str());
		sceAppMgrLaunchAppByUri(0x60000, uriBuf);
		break;
	}
	default:
		break;
	}
}

int CalendarReviewView::HandleModelEvent(int event, const SceInt32 *resultCode)
{
	CalendarReviewModel *model = CalendarReviewModelManager::Instance()->GetReviewModel();
	if (model == NULL)
		return 0;

	if (event == CALREV_MODEL_EVENT_PARSED) {
		SceInt32 err = *resultCode;
		switch (err) {
		case 0: {
			int count = model->GetScheduleCount();
			if (count == 1) {
				model->SetSelectedScheduleIndex(0);
				PushView(CALREV_SUBVIEW_DETAIL);
				return 0;
			}
			if (count > 1 && count <= 50) {
				PushView(CALREV_SUBVIEW_LIST);
				return 0;
			}
			if (count > 50) {
				OpenErrorDialog(CALENDAR_REVIEW_ERR_TOO_MANY_EVENTS);
				m_closeOnMsgClose = true;
				m_closeResult = CALENDAR_REVIEW_ERR_TOO_MANY_EVENTS;
				return CALENDAR_REVIEW_ERR_TOO_MANY_EVENTS;
			}
			OpenErrorDialog(CALENDAR_REVIEW_ERR_INVALID_PARAM);
			m_closeOnMsgClose = true;
			m_closeResult = CALENDAR_REVIEW_ERR_INVALID_PARAM;
			return CALENDAR_REVIEW_ERR_INVALID_PARAM;
		}
		case (int)0x80108681u:
			OpenErrorDialog(CALENDAR_REVIEW_ERR_NO_CALENDAR);
			m_closeOnMsgClose = true;
			m_closeResult = CALENDAR_REVIEW_ERR_NO_CALENDAR;
			return CALENDAR_REVIEW_ERR_NO_CALENDAR;
		case (int)0x80108686u:
			OpenErrorDialog(CALENDAR_REVIEW_ERR_TOO_MANY_EVENTS);
			m_closeOnMsgClose = true;
			m_closeResult = CALENDAR_REVIEW_ERR_TOO_MANY_EVENTS;
			return CALENDAR_REVIEW_ERR_TOO_MANY_EVENTS;
		default:
			OpenErrorDialog(CALENDAR_REVIEW_ERR_INVALID_PARAM);
			m_closeOnMsgClose = true;
			m_closeResult = CALENDAR_REVIEW_ERR_INVALID_PARAM;
			return CALENDAR_REVIEW_ERR_INVALID_PARAM;
		}
	}

	if (event == CALREV_MODEL_EVENT_REGISTERED) {
		m_waitDialog.Close();
		SceInt32 err = *resultCode;
		switch (err) {
		case 0:
			PopView();
			break;
		case (int)0x801086A1u:
			OpenErrorDialog(CALENDAR_REVIEW_ERR_READ_ONLY);
			break;
		default:
			OpenErrorDialog(CALENDAR_REVIEW_ERR_REGISTER_FAILED);
			break;
		}
		m_waitDialog.Close();
		return 0;
	}

	if (event == CALREV_MODEL_EVENT_CAL_LIST) {
		if (*resultCode != 0) {
			OpenErrorDialog(CALENDAR_REVIEW_ERR_REGISTER_FAILED);
		} else if (model->GetCalendarCount() <= 0) {
			OpenErrorDialog(-1);
		} else if (m_selectView != NULL) {
			m_selectView->Update();
		}
	}
	return 0;
}

void CalendarReviewView::OnEvent(EventDispatcher *sender, int32_t event, void *arg)
{
	if (sender == CalendarReviewModelManager::Instance()->GetReviewModel()) {
		HandleModelEvent(event, static_cast<const SceInt32 *>(arg));
	} else if (sender == m_detailView) {
		HandleDetailAction(event, static_cast<const string *>(arg));
	} else if (sender == m_listView) {
		if (event == 0)
			PushView(CALREV_SUBVIEW_DETAIL);
	} else if (sender == m_selectView) {
		if (event == 0) {
			PopView();
		} else if (event == 1) {
			CalendarReviewModel *model =
				CalendarReviewModelManager::Instance()->GetReviewModel();
			if (model != NULL) {
				model->StartRegisterSchedule();
				OpenWaitDialog();
			}
		}
	} else if (sender == &m_messageDialog) {
		m_messageDialog.RemoveListener(this);
		if (event == GUI_DIALOG_EVENT_CLOSED) {
			if (m_closeOnMsgClose) {
				SceInt32 res = m_closeResult;
				Notify(CALREV_VIEW_EVENT_RESULT, &res);
			} else {
				PopView();
			}
		}
	}
}

void CalendarReviewView::OnPadInput(const inputdevice::pad::Data *data,
				    const inputdevice::pad::Data *pre)
{
	(void)data;
	(void)pre;
	if (IsOpen())
		Framework::Instance()->GetEnvironmentInstance();
}
