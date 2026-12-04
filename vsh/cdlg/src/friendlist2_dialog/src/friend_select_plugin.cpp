/*
 * SceFriendList2DialogPlugin: SceFriendSelect embedded plugin implementation
 * (single-select & multi-select friend picker pages, WebAPI list fetch job,
 *  background dimmer, header/footer chrome, pooled ListView item factory & binder,
 *  sort PopupListView menu, and CommonGuiDialog error presentation).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <np/np_basic.h>
#include <std/list>
#include <std/stdio.h>
#include <std/string.h>
#include <std/string>
#include <std/vector>
#include <math/ngp/v4.h>
#include <common/char_encoding.h>
#include <framework.h>
#include <plugin.h>
#include <timer/timer.h>
#include <thread/thread.h>
#include <versatileparam/idparam.h>
#include <widget/core/event.h>
#include <widget/core/widget.h>
#include <widget/w_button.h>
#include <widget/w_button_base.h>
#include <widget/w_check_box.h>
#include <widget/w_list_item.h>
#include <widget/w_list_view.h>
#include <widget/w_scene.h>
#include <widget/w_text.h>
#ifndef NP_MESSAGE_DIALOG_NO_COMMON_GUI_DIALOG
#include <common_gui_dialog/common_gui_dialog.h>
#endif
#include <popup_list_view.h>
#include "../msg_dialog/msg_dialog_util.h"
#include "friend_select_plugin.h"
#include "friend_select_webapi.h"
#include "friend_lib.h"

extern "C" {
#ifndef NP_MESSAGE_DIALOG_NO_COMMON_GUI_DIALOG
SceInt32 sceRegMgrIsBlueScreen(void);
SceInt32 SceShellUtil_BB54D049(SceInt32 mode, SceInt32 errorCode, SceInt32 flags);
#endif
}

using namespace paf;
using namespace paf::graph;
using namespace paf::thread;
using namespace paf::ui;

#define FRIEND_SELECT_DEFAULT_BG_COLOR		0xFF372C28U
#define FRIEND_SELECT_ERROR_NOMEM		-2136014814	/* 0x80AE0022 */
#define FRIEND_SELECT_ERROR_BUSY		-2136014815	/* 0x80AE0021 */
#define FRIEND_SELECT_ERROR_NP_OFFLINE		-2141902585	/* 0x80552907 */
#define FRIEND_SELECT_ERROR_TIMEOUT		-2135994284	/* 0x80AE5054 */
#define FRIEND_SELECT_ERROR_MAX_SELECT		((SceInt32)0x81000000U)

#define FRIEND_EVENT_TEXT_MARQUEE		0x00100004
#define FRIEND_EVENT_CHECKBOX_CHANGE		0x1000000B

/* Resource ID hashes in friend_select_plugin.rco */
#define RCO_ID_BG_PAGE				0x9573432EU
#define RCO_ID_BG_PLANE				0x80F8C348U
#define RCO_ID_SINGLE_PAGE			0xA50AC905U
#define RCO_ID_MULTI_PAGE			0xA50AC905U
#define RCO_ID_CHROME_PAGE			0x8E7551ECU
#define RCO_ID_LIST_VIEW			0x38B62BE4U
#define RCO_ID_EMPTY_TEXT			0x19F34EE1U
#define RCO_ID_SORT_BY_STATUS_STR		0x40010FBFU
#define RCO_ID_SORT_BY_ID_STR			0x113FD435U

/* Header / footer chrome widget hashes (0x810042F8) */
#define RCO_ID_BTN_CANCEL			0x2D1E0809U
#define RCO_ID_BTN_SORT				0x970705A2U
#define RCO_ID_BTN_OK				0xF0E066DFU
#define RCO_ID_UPDATE_CONTAINER			0xD7EB5F64U
#define RCO_ID_BTN_UPDATE			0x8E279F8FU
#define RCO_ID_TITLE_TEXT			0x5005C793U
#define RCO_ID_COUNT_TEXT			0xE919002BU
#define RCO_ID_BUSY_INDICATOR			0x2A69FBD5U
#define RCO_ID_SUB_TITLE_TEXT			0x27668AA2U
#define RCO_ID_BTN_SELECT_CLEAR			0x91820F63U
#define RCO_ID_HEADER_LABEL			0xC379276EU

/* Friend list cell template & child widget hashes (0x8100550E / 0x81005EAC / 0x81006DA0) */
#define RCO_ID_CELL_TEMPLATE_SINGLE		0xB832954FU
#define RCO_ID_CELL_TEMPLATE_MULTI		0xB832954FU
#define RCO_ID_CELL_CHECKBOX			0xB9803DB3U
#define RCO_ID_CELL_PANEL_BG			0x7061C2A1U
#define RCO_ID_CELL_PLUS_ICON			0xB9804AB3U
#define RCO_ID_CELL_AVATAR_FRAME		0xDFC3859CU
#define RCO_ID_CELL_AVATAR_IMAGE		0xEF8E97ACU
#define RCO_ID_CELL_ONLINE_ID			0x0C2FED06U
#define RCO_ID_CELL_STATUS_ICON			0xB01C78F6U
#define RCO_ID_CELL_GAME_ICON			0x1C7FA71DU
#define RCO_ID_CELL_GAME_TITLE			0x52DA255EU
#define RCO_ID_CELL_PLATFORM_ICON		0xA80D9F6CU
#define RCO_ID_CELL_SUB_ICON			0x421D32D1U
#define RCO_ID_CELL_REQUEST_TEXT		0xD1FEA5F5U

/* Texture & string resource hashes for list cells and errors */
#define RCO_ID_TEX_DEFAULT_AVATAR		0xAA3F29E1U
#define RCO_ID_TEX_STATUS_ONLINE		0x5192B4C9U
#define RCO_ID_TEX_STATUS_STANDBY		0xE9C9CD79U
#define RCO_ID_TEX_STATUS_OFFLINE		0xE0BB9398U
#define RCO_ID_TEX_STATUS_REQUEST		0x03E4E78DU
#define RCO_ID_TEX_PLATFORM_VITA		0xEA391B16U
#define RCO_ID_TEX_PLATFORM_PS4			0x6EEEA1DCU
#define RCO_ID_TEX_PLATFORM_PS3			0x8EEC8CD0U
#define RCO_ID_STR_REQUEST_LABEL		0xAF488E17U
#define RCO_ID_STR_MAX_SELECT_FMT		0x59CAB969U
#define RCO_ID_STR_TIMEOUT_ERR			0x5EB9A66FU
#define RCO_ID_STR_NP_OFFLINE_ERR		0xDB2420F4U

/* Forward declarations */
class FriendSelectApp;
class FriendSelectStateMachine;

static FriendSelectApp *s_selectApp = NULL;
static Plugin *s_activeSelectPlugin = NULL;

/* External multi-select parameter block passed through plugin arg "multi_data" */
struct FriendSelectMultiExternalParam {
	uint32_t maxSelectable;
	uint32_t selectedCount;
	SceNpId *selectedList;
};

/* Single-select session data */
struct FriendSelectSingleData {
	FriendSelectSingleData() : outputNpId(NULL), listCache() {}

	SceNpId *outputNpId;
	FriendListCache listCache;
};

/* Multi-select session data */
struct FriendSelectMultiData {
	FriendSelectMultiData()
		: externalParam(NULL), maxSelectable(0), listCache(), selectedNpIds()
	{
	}

	bool IsSelected(const SceNpId &npId) const
	{
		for (size_t idx = 0; idx < selectedNpIds.size(); ++idx) {
			if (sce_paf_strcmp(selectedNpIds[idx].handle.data, npId.handle.data) == 0)
				return true;
		}
		return false;
	}

	int ToggleSelection(const SceNpId &npId)
	{
		for (size_t idx = 0; idx < selectedNpIds.size(); ++idx) {
			if (sce_paf_strcmp(selectedNpIds[idx].handle.data, npId.handle.data) == 0) {
				selectedNpIds.erase(selectedNpIds.begin() + idx);
				return 0;
			}
		}
		if (maxSelectable != 0 && selectedNpIds.size() >= maxSelectable)
			return FRIEND_SELECT_ERROR_MAX_SELECT;
		selectedNpIds.push_back(npId);
		return 1;
	}

	void CommitSelection()
	{
		if (externalParam == NULL)
			return;
		FriendSelectMultiExternalParam *out =
			(FriendSelectMultiExternalParam *)externalParam;
		uint32_t count = (uint32_t)selectedNpIds.size();

		if (out->maxSelectable != 0 && count > out->maxSelectable)
			count = out->maxSelectable;
		out->selectedCount = count;
		if (out->selectedList != NULL) {
			for (uint32_t idx = 0; idx < count; ++idx) {
				sce_paf_memcpy(&out->selectedList[idx], &selectedNpIds[idx],
					       sizeof(SceNpId));
			}
		}
	}

	void *externalParam;
	uint32_t maxSelectable;
	FriendListCache listCache;
	vector<SceNpId> selectedNpIds;
};

static FriendSelectSingleData *s_singleData = NULL;
static FriendSelectMultiData *s_multiData = NULL;

static void ShowWidgetImmediate(Widget *widget)
{
	if (widget == NULL)
		return;
	if (!widget->m_transition_complete) {
		widget->m_transition = 0xFFU;
		widget->m_transition_complete = true;
		widget->DoTransition_core(0.0f, true);
	}
	ScePafWidget_FF5BC957(widget, NULL, 2, 0.0f, NULL);
}

static void HideWidgetImmediate(Widget *widget)
{
	if (widget == NULL)
		return;
	widget->m_transition_complete = false;
	widget->m_transition = 0xFFU;
	widget->DoTransitionReverse_core(0.0f, true);
	ScePafWidget_4588699E(widget, NULL, 2, 0.0f, NULL);
}

static const wchar_t *LookupSelectString(uint32_t hash)
{
	if (s_activeSelectPlugin == NULL)
		return NULL;
	return s_activeSelectPlugin->GetString(IDParam(hash));
}

/* Error dialog helper (0x81003D72 / 0x81003F32 / 0x810041A8 / 0x8100428E) */
#ifndef NP_MESSAGE_DIALOG_NO_COMMON_GUI_DIALOG
class FriendSelectErrorDialog {
public:
	FriendSelectErrorDialog() : m_dialogId(-1), m_closeCallback(NULL) {}

	~FriendSelectErrorDialog()
	{
		Close();
	}

	class CloseHandler : public CommonGuiDialogHandler {
	public:
		explicit CloseHandler(FriendSelectErrorDialog *owner) : m_owner(owner) {}
		virtual ~CloseHandler() {}

		virtual void operator()(SceInt32 value, SceInt32 button)
		{
			(void)value;
			(void)button;
			if (m_owner != NULL)
				m_owner->OnDialogClosed();
		}

		FriendSelectErrorDialog *m_owner;
	};

	static void FormatErrorMessage(SceInt32 errorCode, wstring &outMsg,
				       SceInt32 &outButtonType, SceInt32 &outUseCode)
	{
		outButtonType = 0;
		outUseCode = 0;
		outMsg.clear();

		if (errorCode == FRIEND_SELECT_ERROR_MAX_SELECT) {
			wchar_t numBuf[12];
			uint32_t limit = (s_multiData != NULL) ? s_multiData->maxSelectable : 0;

			sce_paf_swprintf(numBuf, 10, L"%d", (int)limit);
			const wchar_t *fmt = LookupSelectString(RCO_ID_STR_MAX_SELECT_FMT);

			if (fmt != NULL)
				outMsg = MsgDialogFormat(fmt, numBuf);
			return;
		}
		if (errorCode == FRIEND_SELECT_ERROR_TIMEOUT) {
			const wchar_t *msg = LookupSelectString(RCO_ID_STR_TIMEOUT_ERR);

			if (msg != NULL)
				outMsg = msg;
			return;
		}
		if (errorCode == FRIEND_SELECT_ERROR_NP_OFFLINE) {
			const wchar_t *msg = LookupSelectString(RCO_ID_STR_NP_OFFLINE_ERR);

			if (msg != NULL)
				outMsg = msg;
			return;
		}
		outButtonType = 2;
		outUseCode = 1;
	}

	void Show(SceInt32 errorCode, FriendLibTaskCallback *onClose)
	{
		Close();
		m_closeCallback = onClose;

		CommonGuiMessageDialogParam dlgParam;
		SceInt32 buttonType = 0;
		SceInt32 useErrorCode = 0;

		FormatErrorMessage(errorCode, dlgParam.message, buttonType, useErrorCode);
		if (dlgParam.message.empty() && (((uint32_t)errorCode >> 16) & 0x0FFFU) == 0x0DU) {
			SceInt32 mode = (sceRegMgrIsBlueScreen() == 1) ? 4 : 5;

			SceShellUtil_BB54D049(mode, errorCode, 0);
			OnDialogClosed();
			return;
		}

		dlgParam.resourcePlugin = s_activeSelectPlugin;
		dlgParam.type = useErrorCode ? errorCode : 0;
		dlgParam.buttonCount = (buttonType == 2) ? 1 : 1;
		dlgParam.option.flags = 5;
		dlgParam.handler = new CloseHandler(this);
		m_dialogId = SceCommonGuiDialog_20B141F1(&dlgParam);
		if (m_dialogId < 0)
			OnDialogClosed();
	}

	void Close()
	{
		if (m_dialogId >= 0) {
			SceCommonGuiDialog_BC311DC0(m_dialogId);
			m_dialogId = -1;
		}
		if (m_closeCallback != NULL) {
			delete m_closeCallback;
			m_closeCallback = NULL;
		}
	}

	void OnDialogClosed()
	{
		m_dialogId = -1;
		if (m_closeCallback != NULL) {
			FriendLibTaskCallback *cb = m_closeCallback;

			m_closeCallback = NULL;
			cb->OnFinished(0);
			delete cb;
		}
	}

	SceInt32 m_dialogId;
	FriendLibTaskCallback *m_closeCallback;
};

static FriendSelectErrorDialog *s_errorDialog = NULL;
#endif

static void ShowFriendSelectError(SceInt32 errorCode, FriendLibTaskCallback *onClose)
{
#ifndef NP_MESSAGE_DIALOG_NO_COMMON_GUI_DIALOG
	if (s_errorDialog == NULL)
		s_errorDialog = new FriendSelectErrorDialog();
	if (s_errorDialog != NULL) {
		s_errorDialog->Show(errorCode, onClose);
		return;
	}
#else
	(void)errorCode;
#endif
	if (onClose != NULL) {
		onClose->OnFinished(0);
		delete onClose;
	}
}

static void CloseFriendSelectError(void)
{
#ifndef NP_MESSAGE_DIALOG_NO_COMMON_GUI_DIALOG
	if (s_errorDialog != NULL)
		s_errorDialog->Close();
#endif
}

/* Background plane manager */
class FriendSelectBackground {
public:
	explicit FriendSelectBackground(Plugin *plugin, uint32_t bgColor)
		: m_plugin(plugin), m_page(NULL)
	{
		Plugin::PageOpenParam openParam;

		openParam.option = Plugin::PageOption_Create;
		m_page = m_plugin->PageOpen(IDParam(RCO_ID_BG_PAGE), openParam);
		if (m_page != NULL) {
			Widget *bgPlane = m_page->FindChild(IDParam(RCO_ID_BG_PLANE), 0);

			if (bgPlane != NULL) {
				math::v4 color((float)(bgColor & 0xFFU) / 255.0f,
					       (float)((bgColor >> 8) & 0xFFU) / 255.0f,
					       (float)((bgColor >> 16) & 0xFFU) / 255.0f,
					       (float)((bgColor >> 24) & 0xFFU) / 255.0f);
				bgPlane->SetColor(color, NULL, Widget::ANIM_COLOR, 0, 0.0f, NULL,
						  NULL);
			}
		}
	}

	virtual ~FriendSelectBackground()
	{
		if (m_plugin != NULL && m_page != NULL) {
			Plugin::PageCloseParam closeParam;

			m_plugin->PageClose(IDParam(RCO_ID_BG_PAGE), closeParam);
			m_page = NULL;
		}
	}

	Plugin *m_plugin;
	Scene *m_page;
};

static FriendSelectBackground *s_background = NULL;

/* Chrome / header / footer action delegate */
enum FriendChromeAction {
	FRIEND_CHROME_CANCEL = 0,
	FRIEND_CHROME_SORT = 1,
	FRIEND_CHROME_OK = 2,
	FRIEND_CHROME_UPDATE = 3,
	FRIEND_CHROME_SELECT_CLEAR = 4
};

class FriendChromeListener {
public:
	virtual ~FriendChromeListener() {}
	virtual void OnChromeAction(FriendChromeAction action, Widget *source) = 0;
};

/* Shared header/footer chrome bar controller (0x810042F8 / 0x81004F4C / 0x8100521C..53AC) */
class FriendSelectPageChrome {
public:
	FriendSelectPageChrome()
		: m_plugin(NULL), m_page(NULL), m_cancelBtn(NULL), m_sortBtn(NULL),
		  m_okBtn(NULL), m_updateBtn(NULL), m_titleText(NULL), m_countText(NULL),
		  m_busyIndicator(NULL), m_subTitleText(NULL), m_clearBtn(NULL),
		  m_listener(NULL), m_multiMode(false)
	{
	}

	~FriendSelectPageChrome()
	{
		Detach();
	}

	static void OnButtonDecideStatic(int32_t eventId, Handler *handler, Event *ev,
					 void *userData)
	{
		(void)eventId;
		(void)ev;
		FriendSelectPageChrome *chrome = (FriendSelectPageChrome *)userData;

		if (chrome == NULL || chrome->m_listener == NULL || handler == NULL)
			return;
		Widget *src = (Widget *)handler;

		if (src == chrome->m_cancelBtn)
			chrome->m_listener->OnChromeAction(FRIEND_CHROME_CANCEL, src);
		else if (src == chrome->m_sortBtn)
			chrome->m_listener->OnChromeAction(FRIEND_CHROME_SORT, src);
		else if (src == chrome->m_okBtn)
			chrome->m_listener->OnChromeAction(FRIEND_CHROME_OK, src);
		else if (src == chrome->m_updateBtn)
			chrome->m_listener->OnChromeAction(FRIEND_CHROME_UPDATE, src);
		else if (src == chrome->m_clearBtn)
			chrome->m_listener->OnChromeAction(FRIEND_CHROME_SELECT_CLEAR, src);
	}

	void Attach(Plugin *plugin, Scene *page, bool multiMode, FriendChromeListener *listener)
	{
		Detach();
		m_plugin = plugin;
		m_page = page;
		m_multiMode = multiMode;
		m_listener = listener;
		if (m_page == NULL)
			return;

		m_cancelBtn = m_page->FindChild(IDParam(RCO_ID_BTN_CANCEL), 0);
		if (m_cancelBtn != NULL) {
			m_cancelBtn->AddEventListener(ButtonBase::CB_BTN_DECIDE,
						      new EventCBListener(OnButtonDecideStatic, this),
						      false);
		}
		m_sortBtn = m_page->FindChild(IDParam(RCO_ID_BTN_SORT), 0);
		if (m_sortBtn != NULL) {
			m_sortBtn->AddEventListener(ButtonBase::CB_BTN_DECIDE,
						    new EventCBListener(OnButtonDecideStatic, this),
						    false);
		}
		m_okBtn = m_page->FindChild(IDParam(RCO_ID_BTN_OK), 0);
		if (m_okBtn != NULL) {
			m_okBtn->AddEventListener(ButtonBase::CB_BTN_DECIDE,
						  new EventCBListener(OnButtonDecideStatic, this),
						  false);
			if (m_multiMode)
				ShowWidgetImmediate(m_okBtn);
			else
				HideWidgetImmediate(m_okBtn);
		}

		Widget *updateContainer = m_page->FindChild(IDParam(RCO_ID_UPDATE_CONTAINER), 0);
		if (updateContainer != NULL)
			m_updateBtn = updateContainer->FindChild(IDParam(RCO_ID_BTN_UPDATE), 0);
		else
			m_updateBtn = m_page->FindChild(IDParam(RCO_ID_BTN_UPDATE), 0);
		if (m_updateBtn != NULL) {
			m_updateBtn->AddEventListener(ButtonBase::CB_BTN_DECIDE,
						      new EventCBListener(OnButtonDecideStatic, this),
						      false);
		}

		m_titleText = m_page->FindChild(IDParam(RCO_ID_TITLE_TEXT), 0);
		m_countText = m_page->FindChild(IDParam(RCO_ID_COUNT_TEXT), 0);
		m_busyIndicator = m_page->FindChild(IDParam(RCO_ID_BUSY_INDICATOR), 0);
		m_subTitleText = m_page->FindChild(IDParam(RCO_ID_SUB_TITLE_TEXT), 0);
		m_clearBtn = m_page->FindChild(IDParam(RCO_ID_BTN_SELECT_CLEAR), 0);
		if (m_clearBtn != NULL) {
			m_clearBtn->AddEventListener(ButtonBase::CB_BTN_DECIDE,
						     new EventCBListener(OnButtonDecideStatic, this),
						     false);
			if (m_multiMode)
				ShowWidgetImmediate(m_clearBtn);
			else
				HideWidgetImmediate(m_clearBtn);
		}

		Widget *headerLabel = m_page->FindChild(IDParam(RCO_ID_HEADER_LABEL), 0);
		if (headerLabel != NULL && headerLabel->IsInherit(Text::TypeName())) {
			Text *textWidget = (Text *)headerLabel;

			textWidget->SetStyleAttribute((graph::TextStyleAttribute)14, 0, 0, false);
		}
		if (m_busyIndicator != NULL)
			HideWidgetImmediate(m_busyIndicator);
	}

	void Detach()
	{
		if (m_cancelBtn != NULL)
			m_cancelBtn->DeleteEventCallback(ButtonBase::CB_BTN_DECIDE,
							 OnButtonDecideStatic, this);
		if (m_sortBtn != NULL)
			m_sortBtn->DeleteEventCallback(ButtonBase::CB_BTN_DECIDE,
						       OnButtonDecideStatic, this);
		if (m_okBtn != NULL)
			m_okBtn->DeleteEventCallback(ButtonBase::CB_BTN_DECIDE,
						     OnButtonDecideStatic, this);
		if (m_updateBtn != NULL) {
			if (m_updateBtn->IsInherit(UpdateButtonWidget::TypeName()))
				((UpdateButtonWidget *)m_updateBtn)->StopSpin();
			m_updateBtn->DeleteEventCallback(ButtonBase::CB_BTN_DECIDE,
							 OnButtonDecideStatic, this);
		}
		if (m_clearBtn != NULL)
			m_clearBtn->DeleteEventCallback(ButtonBase::CB_BTN_DECIDE,
							OnButtonDecideStatic, this);
		m_cancelBtn = NULL;
		m_sortBtn = NULL;
		m_okBtn = NULL;
		m_updateBtn = NULL;
		m_titleText = NULL;
		m_countText = NULL;
		m_busyIndicator = NULL;
		m_subTitleText = NULL;
		m_clearBtn = NULL;
		m_page = NULL;
		m_listener = NULL;
	}

	void SetBusy(bool busy)
	{
		if (m_updateBtn != NULL && m_updateBtn->IsInherit(UpdateButtonWidget::TypeName())) {
			UpdateButtonWidget *upd = (UpdateButtonWidget *)m_updateBtn;

			if (busy)
				upd->StartSpin();
			else
				upd->StopSpin();
		}
		if (m_busyIndicator != NULL) {
			if (busy)
				ShowWidgetImmediate(m_busyIndicator);
			else
				HideWidgetImmediate(m_busyIndicator);
		}
	}

	void SetOkEnabled(bool enabled)
	{
		if (m_okBtn != NULL) {
			if (enabled)
				ShowWidgetImmediate(m_okBtn);
			else
				HideWidgetImmediate(m_okBtn);
		}
	}

	void SetClearEnabled(bool enabled)
	{
		if (m_clearBtn != NULL) {
			if (enabled)
				ShowWidgetImmediate(m_clearBtn);
			else
				HideWidgetImmediate(m_clearBtn);
		}
	}

	void UpdateSelectedCount(uint32_t selectedCount, uint32_t maxSelectable)
	{
		if (m_countText == NULL)
			return;
		wchar_t buf[32];

		if (maxSelectable != 0)
			sce_paf_swprintf(buf, 32, L"%u / %u", selectedCount, maxSelectable);
		else
			sce_paf_swprintf(buf, 32, L"%u", selectedCount);
		wstring text(buf);

		m_countText->SetString(text);
	}

	Widget *GetSortButton() const
	{
		return m_sortBtn;
	}

	Plugin *m_plugin;
	Scene *m_page;
	Widget *m_cancelBtn;
	Widget *m_sortBtn;
	Widget *m_okBtn;
	Widget *m_updateBtn;
	Widget *m_titleText;
	Widget *m_countText;
	Widget *m_busyIndicator;
	Widget *m_subTitleText;
	Widget *m_clearBtn;
	FriendChromeListener *m_listener;
	bool m_multiMode;
};

/* Async avatar/panel image apply callback for friend cells */
class FriendCellImageCallback : public FriendLibImageRequestCallback {
public:
	FriendCellImageCallback(Widget *targetWidget, bool fadeIn)
		: m_targetWidget(targetWidget), m_fadeIn(fadeIn)
	{
	}

	virtual ~FriendCellImageCallback() {}

	virtual void OnImageReady(const string &url, int result,
				  intrusive_ptr<Surface> *surface)
	{
		(void)url;
		if (m_targetWidget == NULL || result != 0 || surface == NULL ||
		    surface->get() == NULL)
			return;
		m_targetWidget->SetTexture(*surface);
		if (m_fadeIn) {
			Timer *timer = new Timer(200.0f, Timer::FUNC_LINEAR, 0, -1, NULL);

			m_targetWidget->SetMetaAlpha(1.0f, timer);
		}
	}

	Widget *m_targetWidget;
	bool m_fadeIn;
};

/* Friend list cell binder & unbinder (0x81005EAC / 0x81006DA0 / 0x81005A36) */
class FriendListItemBinder {
public:
	static void OnGameTitleMarqueeStatic(int32_t eventId, Handler *handler, Event *ev,
					     void *userData)
	{
		(void)eventId;
		(void)ev;
		(void)userData;
		Widget *textWidget = (Widget *)handler;

		if (textWidget != NULL)
			textWidget->SetMetaAlpha(1.0f);
	}

	static uint32_t SelectStatusTextureHash(const FriendUserProfile *prof)
	{
		if (prof == NULL)
			return RCO_ID_TEX_STATUS_OFFLINE;
		if (prof->relation == FRIEND_RELATION_REQUESTING ||
		    prof->relation == FRIEND_RELATION_REQUESTED)
			return RCO_ID_TEX_STATUS_REQUEST;
		if (prof->onlineStatus == FRIEND_STATUS_ONLINE)
			return RCO_ID_TEX_STATUS_ONLINE;
		if (prof->onlineStatus == FRIEND_STATUS_STANDBY)
			return RCO_ID_TEX_STATUS_STANDBY;
		return RCO_ID_TEX_STATUS_OFFLINE;
	}

	static uint32_t SelectPlatformTextureHash(int32_t platform)
	{
		if (platform == FRIEND_PLATFORM_PSVITA)
			return RCO_ID_TEX_PLATFORM_VITA;
		if (platform == FRIEND_PLATFORM_PS4)
			return RCO_ID_TEX_PLATFORM_PS4;
		if (platform == FRIEND_PLATFORM_PS3)
			return RCO_ID_TEX_PLATFORM_PS3;
		return 0;
	}

	static void Bind(Widget *item, const FriendUserProfile *prof, Plugin *plugin,
			 bool multiMode, bool isSelected)
	{
		if (item == NULL || prof == NULL)
			return;

		/* Panel background */
		Widget *panelBg = item->FindChild(IDParam(RCO_ID_CELL_PANEL_BG), 0);
		if (panelBg != NULL) {
			if (!prof->panelUrl.empty()) {
				HideWidgetImmediate(panelBg);
				FriendLibRequestImage(prof->panelUrl.c_str(),
						      new FriendCellImageCallback(panelBg, true),
						      0, 0);
			} else if (prof->panelBgColor != 0) {
				math::v4 bgCol((float)((prof->panelBgColor >> 16) & 0xFFU) / 255.0f,
					       (float)((prof->panelBgColor >> 8) & 0xFFU) / 255.0f,
					       (float)(prof->panelBgColor & 0xFFU) / 255.0f, 1.0f);
				panelBg->SetColor(bgCol);
				ShowWidgetImmediate(panelBg);
			} else {
				HideWidgetImmediate(panelBg);
			}
		}

		/* PlayStation Plus badge */
		Widget *plusIcon = item->FindChild(IDParam(RCO_ID_CELL_PLUS_ICON), 0);
		if (plusIcon != NULL) {
			if (prof->isPlus)
				ShowWidgetImmediate(plusIcon);
			else
				HideWidgetImmediate(plusIcon);
		}

		/* Avatar frame & avatar surface */
		Widget *avatarFrame = item->FindChild(IDParam(RCO_ID_CELL_AVATAR_FRAME), 0);
		if (avatarFrame != NULL) {
			if (prof->relation != FRIEND_RELATION_NONE)
				ShowWidgetImmediate(avatarFrame);
			else
				HideWidgetImmediate(avatarFrame);
		}

		Widget *avatarWidget = item->FindChild(IDParam(RCO_ID_CELL_AVATAR_IMAGE), 0);
		if (avatarWidget != NULL) {
			if (plugin != NULL) {
				intrusive_ptr<Surface> defaultAvatar =
					plugin->GetTexture(IDParam(RCO_ID_TEX_DEFAULT_AVATAR));
				avatarWidget->SetTexture(defaultAvatar);
			}
			if (!prof->avatarUrl.empty()) {
				FriendLibRequestImage(
					prof->avatarUrl.c_str(),
					new FriendCellImageCallback(avatarWidget, false), 128, 128);
			}
		}

		/* Online ID */
		Widget *onlineIdText = item->FindChild(IDParam(RCO_ID_CELL_ONLINE_ID), 0);
		if (onlineIdText != NULL) {
			wstring wideId;

			common::Utf8ToUtf16(prof->npId.handle.data, &wideId);
			onlineIdText->SetString(wideId);
		}

		/* Online status icon */
		Widget *statusIcon = item->FindChild(IDParam(RCO_ID_CELL_STATUS_ICON), 0);
		if (statusIcon != NULL) {
			uint32_t texHash = SelectStatusTextureHash(prof);

			if (plugin != NULL && texHash != 0) {
				intrusive_ptr<Surface> stSurf =
					plugin->GetTexture(IDParam(texHash));
				statusIcon->SetTexture(stSurf);
				ShowWidgetImmediate(statusIcon);
			} else {
				HideWidgetImmediate(statusIcon);
			}
		}

		/* Platform & currently playing game title */
		Widget *gameIcon = item->FindChild(IDParam(RCO_ID_CELL_GAME_ICON), 0);
		Widget *gameTitle = item->FindChild(IDParam(RCO_ID_CELL_GAME_TITLE), 0);
		Widget *platformIcon = item->FindChild(IDParam(RCO_ID_CELL_PLATFORM_ICON), 0);

		if (prof->onlineStatus == FRIEND_STATUS_ONLINE && !prof->gameTitleName.empty()) {
			if (gameIcon != NULL)
				ShowWidgetImmediate(gameIcon);
			uint32_t platHash = SelectPlatformTextureHash(prof->platform);

			if (platformIcon != NULL) {
				if (plugin != NULL && platHash != 0) {
					intrusive_ptr<Surface> platSurf =
						plugin->GetTexture(IDParam(platHash));
					platformIcon->SetTexture(platSurf);
					ShowWidgetImmediate(platformIcon);
				} else {
					HideWidgetImmediate(platformIcon);
				}
			}
			if (gameTitle != NULL) {
				string cleanTitle = prof->gameTitleName;

				FriendLibNormalizeNewlines(cleanTitle);
				wstring wideTitle;

				common::Utf8ToUtf16(cleanTitle, &wideTitle);
				gameTitle->SetString(wideTitle);
				gameTitle->AddEventListener(
					FRIEND_EVENT_TEXT_MARQUEE,
					new EventCBListener(OnGameTitleMarqueeStatic, NULL), false);
				ShowWidgetImmediate(gameTitle);
			}
		} else {
			if (gameIcon != NULL)
				HideWidgetImmediate(gameIcon);
			if (platformIcon != NULL)
				HideWidgetImmediate(platformIcon);
			if (gameTitle != NULL) {
				gameTitle->SetString(wstring(L""));
				HideWidgetImmediate(gameTitle);
			}
		}

		/* Sub status icon */
		Widget *subIcon = item->FindChild(IDParam(RCO_ID_CELL_SUB_ICON), 0);
		if (subIcon != NULL) {
			if (prof->hasRequestMessage)
				ShowWidgetImmediate(subIcon);
			else
				HideWidgetImmediate(subIcon);
		}

		/* Request status text */
		Widget *requestText = item->FindChild(IDParam(RCO_ID_CELL_REQUEST_TEXT), 0);
		if (requestText != NULL) {
			if (prof->relation == FRIEND_RELATION_REQUESTING ||
			    prof->relation == FRIEND_RELATION_REQUESTED) {
				const wchar_t *reqStr =
					LookupSelectString(RCO_ID_STR_REQUEST_LABEL);
				requestText->SetString(wstring((reqStr != NULL) ? reqStr : L""));
				ShowWidgetImmediate(requestText);
			} else {
				requestText->SetString(wstring(L""));
				HideWidgetImmediate(requestText);
			}
		}

		/* Multi-select checkbox */
		if (multiMode) {
			Widget *cbWidget = item->FindChild(IDParam(RCO_ID_CELL_CHECKBOX), 0);

			if (cbWidget != NULL) {
				CheckBox *cb = (CheckBox *)cbWidget;

				cb->SetCheck(isSelected, 0.0f, false);
			}
		}
	}

	static void Unbind(Widget *item, const FriendUserProfile *prof)
	{
		if (item == NULL)
			return;

		if (prof != NULL && !prof->panelUrl.empty()) {
			Widget *panelBg = item->FindChild(IDParam(RCO_ID_CELL_PANEL_BG), 0);

			if (panelBg != NULL) {
				FriendLibCancelImageRequests(prof->panelUrl.c_str());
				intrusive_ptr<Surface> emptySurf;
				panelBg->SetTexture(emptySurf);
			}
		}

		if (prof != NULL && !prof->avatarUrl.empty()) {
			Widget *avatarWidget = item->FindChild(IDParam(RCO_ID_CELL_AVATAR_IMAGE), 0);

			if (avatarWidget != NULL) {
				FriendLibCancelImageRequests(prof->avatarUrl.c_str());
				intrusive_ptr<Surface> emptySurf;
				avatarWidget->SetTexture(emptySurf);
			}
		}

		Widget *onlineIdText = item->FindChild(IDParam(RCO_ID_CELL_ONLINE_ID), 0);
		if (onlineIdText != NULL)
			onlineIdText->SetString(wstring(L""));

		Widget *gameTitle = item->FindChild(IDParam(RCO_ID_CELL_GAME_TITLE), 0);
		if (gameTitle != NULL) {
			gameTitle->DeleteEventCallback(FRIEND_EVENT_TEXT_MARQUEE,
						       OnGameTitleMarqueeStatic, NULL);
			gameTitle->SetString(wstring(L""));
		}

		Widget *requestText = item->FindChild(IDParam(RCO_ID_CELL_REQUEST_TEXT), 0);
		if (requestText != NULL)
			requestText->SetString(wstring(L""));
	}
};

/* Cell event delegate for FriendListItemFactory */
class FriendCellActionListener {
public:
	virtual ~FriendCellActionListener() {}
	virtual const FriendUserProfile *GetCellProfile(int32_t cellIndex) = 0;
	virtual bool IsCellSelected(int32_t cellIndex) = 0;
	virtual void OnCellActivated(int32_t cellIndex, Widget *item) = 0;
	virtual void OnCellVisible(int32_t cellIndex) = 0;
};

/* Pooled ListView::ItemFactory for single & multi friend lists (0x8100550E) */
class FriendListItemFactory : public listview::ItemFactory {
public:
	FriendListItemFactory(Plugin *plugin, FriendCellActionListener *listener, bool multiMode)
		: m_plugin(plugin), m_listener(listener), m_multiMode(multiMode), m_pool()
	{
	}

	virtual ~FriendListItemFactory()
	{
		while (m_pool.size() != 0) {
			ListItem *item = m_pool.front();

			m_pool.pop_front();
			if (item != NULL)
				item->DestroyWidget();
		}
	}

	static void OnCellDecideStatic(int32_t eventId, Handler *handler, Event *ev, void *userData)
	{
		(void)ev;
		FriendListItemFactory *factory = (FriendListItemFactory *)userData;

		if (factory == NULL || factory->m_listener == NULL || handler == NULL)
			return;
		Widget *widget = (Widget *)handler;
		ListItem *item = (eventId == FRIEND_EVENT_CHECKBOX_CHANGE && widget->m_parent != NULL)
			? (ListItem *)widget->m_parent
			: (ListItem *)widget;

		if (item != NULL)
			factory->m_listener->OnCellActivated(item->GetCellIndex(), item);
	}

	virtual ListItem *Create(CreateParam &param)
	{
		ListItem *item = NULL;

		if (m_pool.size() != 0) {
			item = m_pool.front();
			m_pool.pop_front();
			if (item != NULL) {
				item->SetParent(param.m_parent, NULL, 0);
				ShowWidgetImmediate(item);
			}
		} else if (m_plugin != NULL && param.m_parent != NULL) {
			Plugin::TemplateOpenParam openParam;
			uint32_t tmplHash =
				m_multiMode ? RCO_ID_CELL_TEMPLATE_MULTI : RCO_ID_CELL_TEMPLATE_SINGLE;

			m_plugin->TemplateOpen(param.m_parent, IDParam(tmplHash), openParam);
			Widget *created = param.m_parent->GetChild(0);

			if (created != NULL)
				item = (ListItem *)created;
		}

		if (item != NULL) {
			item->AddEventListener(ButtonBase::CB_BTN_DECIDE,
					       new EventCBListener(OnCellDecideStatic, this), false);
			if (m_multiMode) {
				Widget *cb = item->FindChild(IDParam(RCO_ID_CELL_CHECKBOX), 0);

				if (cb != NULL) {
					cb->AddEventListener(
						FRIEND_EVENT_CHECKBOX_CHANGE,
						new EventCBListener(OnCellDecideStatic, this),
						false);
				}
			}
		}
		return item;
	}

	virtual void Start(StartParam &param)
	{
		if (param.m_item == NULL || m_listener == NULL)
			return;
		m_listener->OnCellVisible(param.m_cell);
		const FriendUserProfile *prof = m_listener->GetCellProfile(param.m_cell);

		if (prof != NULL && prof->relation != FRIEND_RELATION_NONE) {
			FriendListItemBinder::Bind(param.m_item, prof, m_plugin, m_multiMode,
						   m_listener->IsCellSelected(param.m_cell));
		}
	}

	virtual void Stop(StopParam &param)
	{
		if (param.m_item == NULL || m_listener == NULL)
			return;
		const FriendUserProfile *prof = m_listener->GetCellProfile(param.m_cell);

		FriendListItemBinder::Unbind(param.m_item, prof);
	}

	virtual void Dispose(DisposeParam &param)
	{
		if (param.m_item == NULL)
			return;
		param.m_item->DeleteEventCallback(ButtonBase::CB_BTN_DECIDE, OnCellDecideStatic,
						  this);
		if (m_multiMode) {
			Widget *cb = param.m_item->FindChild(IDParam(RCO_ID_CELL_CHECKBOX), 0);

			if (cb != NULL) {
				cb->DeleteEventCallback(FRIEND_EVENT_CHECKBOX_CHANGE,
							OnCellDecideStatic, this);
			}
		}
		HideWidgetImmediate(param.m_item);
		m_pool.push_back(param.m_item);
	}

	Plugin *m_plugin;
	FriendCellActionListener *m_listener;
	bool m_multiMode;
	list<ListItem *> m_pool;
};

/* FriendList WebAPI GET job */
class FriendListFetchJob : public FriendSelectWebApiJob {
public:
	FriendListFetchJob(FriendListCache *cache, int32_t startIndex,
			   FriendLibTaskCallback *callback)
		: FriendSelectWebApiJob(callback), m_cache(cache),
		  m_alignedOffset((startIndex / 20) * 20)
	{
		if (m_cache != NULL && m_cache->BeginFetch() < 0)
			m_cache = NULL;
	}

	virtual ~FriendListFetchJob() {}

	class PageJsonReceiver : public FriendSelectJsonReceiver {
	public:
		explicit PageJsonReceiver(FriendListCache *cache) : m_cache(cache) {}
		virtual ~PageJsonReceiver() {}

		virtual int InitParser(void *parserCtx)
		{
			if (m_cache == NULL || m_cache->m_fetchingPage == NULL)
				return FRIEND_SELECT_ERROR_BUSY;
			return m_cache->m_fetchingPage->InitJsonParser(parserCtx, 20U);
		}

		FriendListCache *m_cache;
	};

	virtual int Run()
	{
		if (m_cache == NULL)
			return FRIEND_SELECT_ERROR_BUSY;

		const char *sortParam =
			(m_cache->m_sortByStatus != 0) ? "onlineStatus%2BonlineId" : "onlineId";
		char pathBuf[256];

		sce_paf_snprintf(
			pathBuf, sizeof(pathBuf),
			"/v1/users/%s/friendList?friendStatus=friend&fields=npId,avatarUrls,"
			"panelBgc,panelUrl,plus,trophySummary&offset=%d&limit=%d&sort=%s"
			"&avatarSizes=n&presenceType=primary",
			FriendLibGetSelfOnlineId(), m_alignedOffset, 20, sortParam);

		return ExecuteGetRequest("userProfile", pathBuf, new PageJsonReceiver(m_cache));
	}

	virtual void NotifyCallback(int result)
	{
		if (m_cache != NULL)
			m_cache->EndFetch(result);
		FriendLibAsyncTask::NotifyCallback(result);
	}

	FriendListCache *m_cache;
	int32_t m_alignedOffset;
};

/* Base state node in SceFriendSelect state machine */
class FriendSelectState {
public:
	FriendSelectState() : m_plugin(NULL), m_page(NULL), m_callback(NULL), m_result(0) {}
	virtual ~FriendSelectState() {}

	virtual void Enter(FriendLibTaskCallback *callback) = 0;
	virtual void Abort() = 0;
	virtual FriendSelectState *NextState(int &resultCode) = 0;

	Plugin *m_plugin;
	Scene *m_page;
	FriendLibTaskCallback *m_callback;
	int m_result;
};

/* Single-select friend list page state (0x8100121E / 0x810015BE / 0x81001798) */
class FriendSelectSingleState : public FriendSelectState,
				public FriendChromeListener,
				public FriendCellActionListener {
public:
	explicit FriendSelectSingleState(Plugin *plugin)
		: m_listView(NULL), m_emptyText(NULL), m_itemFactory(NULL), m_scrollIndex(-1),
		  m_chrome()
	{
		m_plugin = plugin;
	}

	virtual ~FriendSelectSingleState()
	{
		ClosePage();
	}

	void ClosePage()
	{
		m_chrome.Detach();
		CloseFriendSelectError();
		PopupListViewPopTo(0);
		if (m_itemFactory != NULL) {
			delete m_itemFactory;
			m_itemFactory = NULL;
		}
		if (m_plugin != NULL && m_page != NULL) {
			Plugin::PageCloseParam closeParam;

			m_plugin->PageClose(IDParam(RCO_ID_SINGLE_PAGE), closeParam);
			m_page = NULL;
			m_listView = NULL;
			m_emptyText = NULL;
		}
	}

	void FinishWithResult(int resultCode)
	{
		m_result = resultCode;
		ClosePage();
		if (m_callback != NULL) {
			FriendLibTaskCallback *cb = m_callback;

			m_callback = NULL;
			cb->OnFinished(resultCode);
			delete cb;
		}
	}

	class FetchDoneCallback : public FriendLibTaskCallback {
	public:
		explicit FetchDoneCallback(FriendSelectSingleState *owner) : m_owner(owner) {}
		virtual ~FetchDoneCallback() {}

		virtual void OnFinished(int result)
		{
			m_owner->OnListFetched(result);
		}

		FriendSelectSingleState *m_owner;
	};

	static void OnSortSelectedStatic(int32_t selectedIndex, const PopupListItemData *item,
					 void *userData)
	{
		(void)item;
		FriendSelectSingleState *self = (FriendSelectSingleState *)userData;

		if (self != NULL)
			self->OnSortSelected(selectedIndex);
	}

	void RefreshVisibleList()
	{
		if (m_listView == NULL || s_singleData == NULL)
			return;
		m_listView->BlockSync();
		int32_t total = s_singleData->listCache.m_totalResults;

		if (total < 0)
			total = 0;
		int32_t curCount = m_listView->GetCellNum(0);

		if (total != 0) {
			HideWidgetImmediate(m_emptyText);
			ShowWidgetImmediate(m_listView);
		} else {
			HideWidgetImmediate(m_listView);
			ShowWidgetImmediate(m_emptyText);
		}

		if (curCount < total)
			m_listView->InsertCell(0, curCount, (uint32_t)(total - curCount));
		else if (curCount > total)
			m_listView->DeleteCell(0, total, (uint32_t)(curCount - total));

		int32_t genNum = m_listView->GetGeneratedNum();

		for (int32_t idx = 0; idx < genNum; ++idx) {
			listview::ListPos pos = m_listView->GetGeneratedPos(idx);
			ListItem *item = m_listView->GetListItem(pos.m_segment, pos.m_cell);

			if (item != NULL) {
				int32_t cellIdx = item->GetCellIndex();
				const FriendUserProfile *prof =
					s_singleData->listCache.GetProfileAt(cellIdx);

				if (prof != NULL && prof->relation != FRIEND_RELATION_NONE) {
					FriendListItemBinder::Bind(item, prof, m_plugin, false,
								   false);
				}
			}
		}
		m_listView->UnblockSync();
	}

	void OnListFetched(int result)
	{
		if (result == -1) {
			int32_t targetIdx = m_scrollIndex;

			if (targetIdx < 0 && m_listView != NULL) {
				listview::ListPos pos = m_listView->GetGeneratedPos(0);
				ListItem *firstItem =
					m_listView->GetListItem(pos.m_segment, pos.m_cell);
				targetIdx = (firstItem != NULL) ? firstItem->GetCellIndex() : 0;
			}
			if (targetIdx < 0)
				targetIdx = 0;
			if (s_singleData != NULL &&
			    s_singleData->listCache.GetProfileAt(targetIdx)->relation ==
				    FRIEND_RELATION_NONE) {
				FriendLibStartTask(new FriendListFetchJob(
					&s_singleData->listCache, targetIdx,
					new FetchDoneCallback(this)));
				return;
			}
			result = 0;
		}
		m_chrome.SetBusy(false);
		if (result >= 0) {
			RefreshVisibleList();
			m_scrollIndex = -1;
		} else if (s_singleData != NULL) {
			if (m_listView != NULL) {
				int32_t cur = m_listView->GetCellNum(0);

				if (cur > 0)
					m_listView->DeleteCell(0, 0, (uint32_t)cur);
			}
			s_singleData->listCache.ClearAll();
			ShowFriendSelectError(result, NULL);
		}
	}

	void OnSortSelected(int32_t selectedIndex)
	{
		if (selectedIndex < 0 || s_singleData == NULL)
			return;
		bool byStatus = (selectedIndex != 0);

		s_singleData->listCache.SetSortByStatus(byStatus);
		m_scrollIndex = -1;
		m_chrome.SetBusy(true);
		if (FriendLibIsTaskRunning()) {
			FriendLibCancelActiveTask();
		} else {
			FriendLibStartTask(new FriendListFetchJob(
				&s_singleData->listCache, 0, new FetchDoneCallback(this)));
		}
	}

	void OpenSortMenu()
	{
		if (m_plugin == NULL || s_singleData == NULL)
			return;
		PopupListViewConfig cfg;

		cfg.plugin = m_plugin;
		cfg.anchorWidget = m_chrome.GetSortButton();
		cfg.initialSelectIndex = (s_singleData->listCache.m_sortByStatus != 0) ? 1 : 0;
		PopupListViewSetSelectCallback(&cfg, OnSortSelectedStatic, this);

		PopupListItemData byId;
		const wchar_t *idStr = m_plugin->GetString(IDParam(RCO_ID_SORT_BY_ID_STR));

		if (idStr != NULL)
			byId.label = idStr;
		cfg.items.push_back(byId);

		PopupListItemData byStatus;
		const wchar_t *stStr = m_plugin->GetString(IDParam(RCO_ID_SORT_BY_STATUS_STR));

		if (stStr != NULL)
			byStatus.label = stStr;
		cfg.items.push_back(byStatus);
		cfg.itemCount = (int32_t)cfg.items.size();

		PopupListViewOpen(cfg, 1, -1);
	}

	virtual void OnChromeAction(FriendChromeAction action, Widget *source)
	{
		(void)source;
		if (action == FRIEND_CHROME_CANCEL) {
			FriendLibPlaySystemSound(1);
			Abort();
		} else if (action == FRIEND_CHROME_SORT) {
			OpenSortMenu();
		} else if (action == FRIEND_CHROME_UPDATE) {
			if (s_singleData == NULL)
				return;
			FriendLibClearImageCache();
			s_singleData->listCache.ClearAll();
			m_scrollIndex = 0;
			m_chrome.SetBusy(true);
			if (FriendLibIsTaskRunning()) {
				FriendLibCancelActiveTask();
			} else {
				FriendLibStartTask(new FriendListFetchJob(
					&s_singleData->listCache, 0,
					new FetchDoneCallback(this)));
			}
		}
	}

	virtual const FriendUserProfile *GetCellProfile(int32_t cellIndex)
	{
		if (s_singleData == NULL)
			return NULL;
		return s_singleData->listCache.GetProfileAt(cellIndex);
	}

	virtual bool IsCellSelected(int32_t cellIndex)
	{
		(void)cellIndex;
		return false;
	}

	virtual void OnCellActivated(int32_t cellIndex, Widget *item)
	{
		(void)item;
		if (s_singleData == NULL || s_singleData->outputNpId == NULL)
			return;
		const FriendUserProfile *prof = s_singleData->listCache.GetProfileAt(cellIndex);

		if (prof != NULL && prof->relation != FRIEND_RELATION_NONE) {
			sce_paf_memcpy(s_singleData->outputNpId, &prof->npId, sizeof(SceNpId));
			FinishWithResult(0);
		}
	}

	virtual void OnCellVisible(int32_t cellIndex)
	{
		if (s_singleData == NULL)
			return;
		const FriendUserProfile *prof = s_singleData->listCache.GetProfileAt(cellIndex);

		if (prof != NULL && prof->relation == FRIEND_RELATION_NONE &&
		    !FriendLibIsTaskRunning()) {
			m_scrollIndex = cellIndex;
			m_chrome.SetBusy(true);
			FriendLibStartTask(new FriendListFetchJob(
				&s_singleData->listCache, cellIndex,
				new FetchDoneCallback(this)));
		}
	}

	virtual void Enter(FriendLibTaskCallback *callback)
	{
		m_callback = callback;
		Plugin::PageOpenParam openParam;

		openParam.option = Plugin::PageOption_Create;
		m_page = m_plugin->PageOpen(IDParam(RCO_ID_SINGLE_PAGE), openParam);
		if (m_page != NULL) {
			m_chrome.Attach(m_plugin, m_page, false, this);
			m_listView = (ListView *)m_page->FindChild(IDParam(RCO_ID_LIST_VIEW), 0);
			m_emptyText = m_page->FindChild(IDParam(RCO_ID_EMPTY_TEXT), 0);
			if (m_listView != NULL) {
				m_itemFactory = new FriendListItemFactory(m_plugin, this, false);
				m_listView->SetItemFactory(m_itemFactory);
				m_listView->InsertSegment(0, 1);
			}
		}
		if (s_singleData != NULL) {
			m_chrome.SetBusy(true);
			FriendLibStartTask(new FriendListFetchJob(
				&s_singleData->listCache, 0, new FetchDoneCallback(this)));
		}
	}

	virtual void Abort()
	{
		if (FriendLibIsTaskRunning())
			FriendLibCancelActiveTask();
		PopupListViewPopTo(0);
		FinishWithResult(-2);
	}

	virtual FriendSelectState *NextState(int &resultCode)
	{
		(void)resultCode;
		return NULL;
	}

	ListView *m_listView;
	Widget *m_emptyText;
	FriendListItemFactory *m_itemFactory;
	int32_t m_scrollIndex;
	FriendSelectPageChrome m_chrome;
};

/* Multi-select friend list page state (0x81001DEA / 0x810021D2 / 0x810023B2 / 0x81002858) */
class FriendSelectMultiState : public FriendSelectState,
			       public FriendChromeListener,
			       public FriendCellActionListener {
public:
	explicit FriendSelectMultiState(Plugin *plugin)
		: m_listView(NULL), m_emptyText(NULL), m_itemFactory(NULL), m_scrollIndex(-1),
		  m_chrome()
	{
		m_plugin = plugin;
	}

	virtual ~FriendSelectMultiState()
	{
		ClosePage();
	}

	void ClosePage()
	{
		m_chrome.Detach();
		CloseFriendSelectError();
		PopupListViewPopTo(0);
		if (m_itemFactory != NULL) {
			delete m_itemFactory;
			m_itemFactory = NULL;
		}
		if (m_plugin != NULL && m_page != NULL) {
			Plugin::PageCloseParam closeParam;

			m_plugin->PageClose(IDParam(RCO_ID_MULTI_PAGE), closeParam);
			m_page = NULL;
			m_listView = NULL;
			m_emptyText = NULL;
		}
	}

	void FinishWithResult(int resultCode)
	{
		m_result = resultCode;
		ClosePage();
		if (m_callback != NULL) {
			FriendLibTaskCallback *cb = m_callback;

			m_callback = NULL;
			cb->OnFinished(resultCode);
			delete cb;
		}
	}

	class FetchDoneCallback : public FriendLibTaskCallback {
	public:
		explicit FetchDoneCallback(FriendSelectMultiState *owner) : m_owner(owner) {}
		virtual ~FetchDoneCallback() {}

		virtual void OnFinished(int result)
		{
			m_owner->OnListFetched(result);
		}

		FriendSelectMultiState *m_owner;
	};

	static void OnSortSelectedStatic(int32_t selectedIndex, const PopupListItemData *item,
					 void *userData)
	{
		(void)item;
		FriendSelectMultiState *self = (FriendSelectMultiState *)userData;

		if (self != NULL)
			self->OnSortSelected(selectedIndex);
	}

	void UpdateSelectionChrome()
	{
		if (s_multiData == NULL)
			return;
		uint32_t selCount = (uint32_t)s_multiData->selectedNpIds.size();
		bool hasSel = (selCount != 0);

		m_chrome.SetOkEnabled(hasSel);
		m_chrome.SetClearEnabled(hasSel);
		m_chrome.UpdateSelectedCount(selCount, s_multiData->maxSelectable);
	}

	void RefreshVisibleList()
	{
		if (m_listView == NULL || s_multiData == NULL)
			return;
		m_listView->BlockSync();
		int32_t total = s_multiData->listCache.m_totalResults;

		if (total < 0)
			total = 0;
		int32_t curCount = m_listView->GetCellNum(0);

		if (total != 0) {
			HideWidgetImmediate(m_emptyText);
			ShowWidgetImmediate(m_listView);
		} else {
			HideWidgetImmediate(m_listView);
			ShowWidgetImmediate(m_emptyText);
		}

		if (curCount < total)
			m_listView->InsertCell(0, curCount, (uint32_t)(total - curCount));
		else if (curCount > total)
			m_listView->DeleteCell(0, total, (uint32_t)(curCount - total));

		int32_t genNum = m_listView->GetGeneratedNum();

		for (int32_t idx = 0; idx < genNum; ++idx) {
			listview::ListPos pos = m_listView->GetGeneratedPos(idx);
			ListItem *item = m_listView->GetListItem(pos.m_segment, pos.m_cell);

			if (item != NULL) {
				int32_t cellIdx = item->GetCellIndex();
				const FriendUserProfile *prof =
					s_multiData->listCache.GetProfileAt(cellIdx);

				if (prof != NULL && prof->relation != FRIEND_RELATION_NONE) {
					FriendListItemBinder::Bind(
						item, prof, m_plugin, true,
						s_multiData->IsSelected(prof->npId));
				}
			}
		}
		m_listView->UnblockSync();
	}

	void OnListFetched(int result)
	{
		if (result == -1) {
			int32_t targetIdx = m_scrollIndex;

			if (targetIdx < 0 && m_listView != NULL) {
				listview::ListPos pos = m_listView->GetGeneratedPos(0);
				ListItem *firstItem =
					m_listView->GetListItem(pos.m_segment, pos.m_cell);
				targetIdx = (firstItem != NULL) ? firstItem->GetCellIndex() : 0;
			}
			if (targetIdx < 0)
				targetIdx = 0;
			if (s_multiData != NULL &&
			    s_multiData->listCache.GetProfileAt(targetIdx)->relation ==
				    FRIEND_RELATION_NONE) {
				FriendLibStartTask(new FriendListFetchJob(
					&s_multiData->listCache, targetIdx,
					new FetchDoneCallback(this)));
				return;
			}
			result = 0;
		}
		m_chrome.SetBusy(false);
		if (result >= 0) {
			RefreshVisibleList();
			UpdateSelectionChrome();
			m_scrollIndex = -1;
		} else if (s_multiData != NULL) {
			if (m_listView != NULL) {
				int32_t cur = m_listView->GetCellNum(0);

				if (cur > 0)
					m_listView->DeleteCell(0, 0, (uint32_t)cur);
			}
			s_multiData->listCache.ClearAll();
			UpdateSelectionChrome();
			ShowFriendSelectError(result, NULL);
		}
	}

	void OnSortSelected(int32_t selectedIndex)
	{
		if (selectedIndex < 0 || s_multiData == NULL)
			return;
		bool byStatus = (selectedIndex != 0);

		s_multiData->listCache.SetSortByStatus(byStatus);
		m_scrollIndex = -1;
		m_chrome.SetBusy(true);
		if (FriendLibIsTaskRunning()) {
			FriendLibCancelActiveTask();
		} else {
			FriendLibStartTask(new FriendListFetchJob(
				&s_multiData->listCache, 0, new FetchDoneCallback(this)));
		}
	}

	void OpenSortMenu()
	{
		if (m_plugin == NULL || s_multiData == NULL)
			return;
		PopupListViewConfig cfg;

		cfg.plugin = m_plugin;
		cfg.anchorWidget = m_chrome.GetSortButton();
		cfg.initialSelectIndex = (s_multiData->listCache.m_sortByStatus != 0) ? 1 : 0;
		PopupListViewSetSelectCallback(&cfg, OnSortSelectedStatic, this);

		PopupListItemData byId;
		const wchar_t *idStr = m_plugin->GetString(IDParam(RCO_ID_SORT_BY_ID_STR));

		if (idStr != NULL)
			byId.label = idStr;
		cfg.items.push_back(byId);

		PopupListItemData byStatus;
		const wchar_t *stStr = m_plugin->GetString(IDParam(RCO_ID_SORT_BY_STATUS_STR));

		if (stStr != NULL)
			byStatus.label = stStr;
		cfg.items.push_back(byStatus);
		cfg.itemCount = (int32_t)cfg.items.size();

		PopupListViewOpen(cfg, 1, -1);
	}

	virtual void OnChromeAction(FriendChromeAction action, Widget *source)
	{
		(void)source;
		if (action == FRIEND_CHROME_CANCEL) {
			FriendLibPlaySystemSound(1);
			Abort();
		} else if (action == FRIEND_CHROME_SORT) {
			OpenSortMenu();
		} else if (action == FRIEND_CHROME_OK) {
			if (s_multiData != NULL)
				s_multiData->CommitSelection();
			FinishWithResult(0);
		} else if (action == FRIEND_CHROME_SELECT_CLEAR) {
			if (s_multiData != NULL) {
				s_multiData->selectedNpIds.clear();
				RefreshVisibleList();
				UpdateSelectionChrome();
			}
		} else if (action == FRIEND_CHROME_UPDATE) {
			if (s_multiData == NULL)
				return;
			FriendLibClearImageCache();
			s_multiData->listCache.ClearAll();
			m_scrollIndex = 0;
			m_chrome.SetBusy(true);
			if (FriendLibIsTaskRunning()) {
				FriendLibCancelActiveTask();
			} else {
				FriendLibStartTask(new FriendListFetchJob(
					&s_multiData->listCache, 0,
					new FetchDoneCallback(this)));
			}
		}
	}

	virtual const FriendUserProfile *GetCellProfile(int32_t cellIndex)
	{
		if (s_multiData == NULL)
			return NULL;
		return s_multiData->listCache.GetProfileAt(cellIndex);
	}

	virtual bool IsCellSelected(int32_t cellIndex)
	{
		if (s_multiData == NULL)
			return false;
		const FriendUserProfile *prof = s_multiData->listCache.GetProfileAt(cellIndex);

		if (prof == NULL || prof->relation == FRIEND_RELATION_NONE)
			return false;
		return s_multiData->IsSelected(prof->npId);
	}

	virtual void OnCellActivated(int32_t cellIndex, Widget *item)
	{
		if (s_multiData == NULL)
			return;
		const FriendUserProfile *prof = s_multiData->listCache.GetProfileAt(cellIndex);

		if (prof == NULL || prof->relation == FRIEND_RELATION_NONE)
			return;
		int toggleRet = s_multiData->ToggleSelection(prof->npId);

		if (toggleRet == FRIEND_SELECT_ERROR_MAX_SELECT) {
			ShowFriendSelectError(FRIEND_SELECT_ERROR_MAX_SELECT, NULL);
			if (item != NULL) {
				Widget *cb = item->FindChild(IDParam(RCO_ID_CELL_CHECKBOX), 0);

				if (cb != NULL)
					((CheckBox *)cb)->SetCheck(false, 0.0f, false);
			}
			return;
		}
		if (item != NULL) {
			Widget *cb = item->FindChild(IDParam(RCO_ID_CELL_CHECKBOX), 0);

			if (cb != NULL)
				((CheckBox *)cb)->SetCheck(toggleRet != 0, 0.0f, true);
		}
		UpdateSelectionChrome();
	}

	virtual void OnCellVisible(int32_t cellIndex)
	{
		if (s_multiData == NULL)
			return;
		const FriendUserProfile *prof = s_multiData->listCache.GetProfileAt(cellIndex);

		if (prof != NULL && prof->relation == FRIEND_RELATION_NONE &&
		    !FriendLibIsTaskRunning()) {
			m_scrollIndex = cellIndex;
			m_chrome.SetBusy(true);
			FriendLibStartTask(new FriendListFetchJob(
				&s_multiData->listCache, cellIndex,
				new FetchDoneCallback(this)));
		}
	}

	virtual void Enter(FriendLibTaskCallback *callback)
	{
		m_callback = callback;
		Plugin::PageOpenParam openParam;

		openParam.option = Plugin::PageOption_Create;
		m_page = m_plugin->PageOpen(IDParam(RCO_ID_MULTI_PAGE), openParam);
		if (m_page != NULL) {
			m_chrome.Attach(m_plugin, m_page, true, this);
			m_listView = (ListView *)m_page->FindChild(IDParam(RCO_ID_LIST_VIEW), 0);
			m_emptyText = m_page->FindChild(IDParam(RCO_ID_EMPTY_TEXT), 0);
			if (m_listView != NULL) {
				m_itemFactory = new FriendListItemFactory(m_plugin, this, true);
				m_listView->SetItemFactory(m_itemFactory);
				m_listView->InsertSegment(0, 1);
			}
		}
		UpdateSelectionChrome();
		if (s_multiData != NULL) {
			m_chrome.SetBusy(true);
			FriendLibStartTask(new FriendListFetchJob(
				&s_multiData->listCache, 0, new FetchDoneCallback(this)));
		}
	}

	virtual void Abort()
	{
		if (FriendLibIsTaskRunning())
			FriendLibCancelActiveTask();
		PopupListViewPopTo(0);
		FinishWithResult(-2);
	}

	virtual FriendSelectState *NextState(int &resultCode)
	{
		(void)resultCode;
		return NULL;
	}

	ListView *m_listView;
	Widget *m_emptyText;
	FriendListItemFactory *m_itemFactory;
	int32_t m_scrollIndex;
	FriendSelectPageChrome m_chrome;
};

/* Initial NP login check state */
class FriendSelectInitState : public FriendSelectState {
public:
	FriendSelectInitState(Plugin *plugin, int32_t mode) : m_mode(mode)
	{
		m_plugin = plugin;
	}

	virtual ~FriendSelectInitState() {}

	class NpDoneCallback : public FriendLibTaskCallback {
	public:
		explicit NpDoneCallback(FriendSelectInitState *owner) : m_owner(owner) {}
		virtual ~NpDoneCallback() {}

		virtual void OnFinished(int result)
		{
			if (result >= 0)
				FriendLibSetSelfOnlineId(m_owner->m_selfNpId.handle.data);
			if (m_owner->m_callback != NULL) {
				FriendLibTaskCallback *cb = m_owner->m_callback;

				m_owner->m_callback = NULL;
				cb->OnFinished(result);
				delete cb;
			}
		}

		FriendSelectInitState *m_owner;
	};

	virtual void Enter(FriendLibTaskCallback *callback)
	{
		m_callback = callback;
		sce_paf_memset(&m_selfNpId, 0, sizeof(m_selfNpId));
		FriendLibStartTask(new FriendLibNpJob(&m_selfNpId, new NpDoneCallback(this)));
	}

	virtual void Abort()
	{
		if (FriendLibIsTaskRunning())
			FriendLibCancelActiveTask();
	}

	virtual FriendSelectState *NextState(int &resultCode)
	{
		if (resultCode != 0)
			return NULL;
		if (m_mode == 0)
			return new FriendSelectSingleState(m_plugin);
		if (m_mode == 1)
			return new FriendSelectMultiState(m_plugin);
		return NULL;
	}

	int32_t m_mode;
	SceNpId m_selfNpId;
};

/* SceFriendSelect state machine controller */
class FriendSelectStateMachine {
public:
	FriendSelectStateMachine(Plugin *plugin, int32_t mode, uint32_t bgColor)
		: m_plugin(plugin), m_mode(mode), m_bgColor(bgColor), m_doneCallback(NULL),
		  m_currentState(NULL), m_finalResult(0)
	{
	}

	virtual ~FriendSelectStateMachine()
	{
		if (m_currentState != NULL) {
			delete m_currentState;
			m_currentState = NULL;
		}
		if (s_background != NULL) {
			delete s_background;
			s_background = NULL;
		}
		if (s_singleData != NULL) {
			delete s_singleData;
			s_singleData = NULL;
		}
		if (s_multiData != NULL) {
			delete s_multiData;
			s_multiData = NULL;
		}
	}

	class StateDoneCallback : public FriendLibTaskCallback {
	public:
		explicit StateDoneCallback(FriendSelectStateMachine *sm) : m_sm(sm) {}
		virtual ~StateDoneCallback() {}

		virtual void OnFinished(int result)
		{
			m_sm->OnStateFinished(result);
		}

		FriendSelectStateMachine *m_sm;
	};

	void Finish(int resultCode)
	{
		if (m_doneCallback != NULL) {
			FriendLibTaskCallback *cb = m_doneCallback;

			m_doneCallback = NULL;
			cb->OnFinished(resultCode);
			delete cb;
		}
	}

	void OnStateFinished(int resultCode)
	{
		FriendSelectState *next = NULL;

		if (m_currentState != NULL) {
			next = m_currentState->NextState(resultCode);
			delete m_currentState;
			m_currentState = NULL;
		}
		if (next == NULL) {
			m_finalResult = resultCode;
			Finish(m_finalResult);
			return;
		}
		m_currentState = next;
		m_currentState->Enter(new StateDoneCallback(this));
	}

	void Start(FriendLibTaskCallback *doneCallback)
	{
		m_doneCallback = doneCallback;

		bool hasSort = false;
		Plugin::Argument sortArg = m_plugin->GetArg("sort", &hasSort);
		bool sortByStatus = hasSort && ((int32_t)sortArg == 1);

		if (m_mode == 0) {
			bool hasNpId = false;
			Plugin::Argument npIdArg = m_plugin->GetArg("npid", &hasNpId);
			SceNpId *npIdPtr =
				hasNpId ? (SceNpId *)(uintptr_t)(int32_t)npIdArg : NULL;

			if (npIdPtr == NULL) {
				Finish(-4);
				return;
			}
			s_singleData = new FriendSelectSingleData();
			s_singleData->outputNpId = npIdPtr;
			s_singleData->listCache.SetSortByStatus(sortByStatus);
		} else if (m_mode == 1) {
			bool hasMulti = false;
			Plugin::Argument multiArg = m_plugin->GetArg("multi_data", &hasMulti);
			void *multiPtr = hasMulti ? (void *)(uintptr_t)(int32_t)multiArg : NULL;

			if (multiPtr == NULL) {
				Finish(-4);
				return;
			}
			s_multiData = new FriendSelectMultiData();
			s_multiData->externalParam = multiPtr;
			s_multiData->maxSelectable =
				((FriendSelectMultiExternalParam *)multiPtr)->maxSelectable;
			if (s_multiData->maxSelectable == 0) {
				Finish(-6);
				return;
			}
			s_multiData->listCache.SetSortByStatus(sortByStatus);
		} else {
			Finish(-4);
			return;
		}

		s_background = new FriendSelectBackground(m_plugin, m_bgColor);
		m_currentState = new FriendSelectInitState(m_plugin, m_mode);
		m_currentState->Enter(new StateDoneCallback(this));
	}

	void Abort()
	{
		if (m_currentState != NULL)
			m_currentState->Abort();
	}

	Plugin *m_plugin;
	int32_t m_mode;
	uint32_t m_bgColor;
	FriendLibTaskCallback *m_doneCallback;
	FriendSelectState *m_currentState;
	int m_finalResult;
};

/* Top-level SceFriendSelect application object */
class FriendSelectApp {
public:
	explicit FriendSelectApp(Plugin *plugin)
		: m_plugin(plugin), m_stateMachine(NULL), m_mutex("SceFriendSelect", 0),
		  m_mode(-1), m_bgColor(FRIEND_SELECT_DEFAULT_BG_COLOR)
	{
		bool foundMode = false;
		Plugin::Argument modeArg = m_plugin->GetArg("mode", &foundMode);

		m_mode = foundMode ? (int32_t)modeArg : -1;

		bool foundBg = false;
		Plugin::Argument bgArg = m_plugin->GetArg("bg_color", &foundBg);

		m_bgColor = foundBg ? (uint32_t)(int32_t)bgArg : FRIEND_SELECT_DEFAULT_BG_COLOR;
	}

	virtual ~FriendSelectApp()
	{
		if (m_stateMachine != NULL) {
			delete m_stateMachine;
			m_stateMachine = NULL;
		}
	}

	class DoneCallback : public FriendLibTaskCallback {
	public:
		explicit DoneCallback(FriendSelectApp *app) : m_app(app) {}
		virtual ~DoneCallback() {}

		virtual void OnFinished(int result)
		{
			m_app->OnComplete(result);
		}

		FriendSelectApp *m_app;
	};

	void OnComplete(int result)
	{
		if (m_stateMachine != NULL) {
			delete m_stateMachine;
			m_stateMachine = NULL;
		}
		int notifyCode = result;

		if (result == FRIEND_SELECT_ERROR_NP_OFFLINE)
			notifyCode = -5;
		else if (result == 0 || result == -1 || result == -2 || result == -3)
			notifyCode = result;

		m_plugin->Notify(notifyCode);
		m_mutex.Unlock();
	}

	void Start()
	{
		m_mutex.Lock();
		m_stateMachine = new FriendSelectStateMachine(m_plugin, m_mode, m_bgColor);
		if (m_stateMachine == NULL) {
			OnComplete(FRIEND_SELECT_ERROR_NOMEM);
			return;
		}
		m_stateMachine->Start(new DoneCallback(this));
	}

	void Abort()
	{
		if (m_stateMachine != NULL)
			m_stateMachine->Abort();
	}

	Plugin *m_plugin;
	FriendSelectStateMachine *m_stateMachine;
	Mutex m_mutex;
	int32_t m_mode;
	uint32_t m_bgColor;
};

static void FriendSelectAbortApi(void)
{
	if (s_selectApp != NULL)
		s_selectApp->Abort();
}

static FriendSelectInterface s_friendSelectInterface = { FriendSelectAbortApi };

void FriendSelectSetParam(Plugin::InitParam2 *param)
{
	FriendLibRegisterWidgetFactory();
	param->draw_priority = 100;
}

void FriendSelectInit(Plugin *plugin)
{
	s_activeSelectPlugin = plugin;
	plugin->SetInterface(1, &s_friendSelectInterface);
	FriendLibInit(plugin->m_private_heap, plugin->m_surface_pool);
	s_selectApp = new FriendSelectApp(plugin);
	FriendSelectWebApiInit();
}

void FriendSelectStart(Plugin *plugin)
{
	(void)plugin;
	FriendLibStart();
	if (s_selectApp != NULL)
		s_selectApp->Start();
}

void FriendSelectStop(Plugin *plugin)
{
	(void)plugin;
	if (s_selectApp != NULL)
		s_selectApp->Abort();
	FriendLibStop();
}

void FriendSelectExit(Plugin *plugin)
{
	(void)plugin;
	if (s_selectApp != NULL) {
		s_selectApp->m_mutex.Lock();
		s_selectApp->m_mutex.Unlock();
	}
#ifndef NP_MESSAGE_DIALOG_NO_COMMON_GUI_DIALOG
	if (s_errorDialog != NULL) {
		delete s_errorDialog;
		s_errorDialog = NULL;
	}
#endif
	FriendSelectWebApiTerm();
	if (s_selectApp != NULL) {
		delete s_selectApp;
		s_selectApp = NULL;
	}
	FriendLibTerm();
	FriendLibUnregisterWidgetFactory();
	s_activeSelectPlugin = NULL;
}
