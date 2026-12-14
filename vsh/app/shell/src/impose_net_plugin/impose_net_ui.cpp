/*
 * SceImposeNet (vs0:vsh/shell/impose_net_plugin.suprx):
 * AP list PopupListView, key-input dialog, and CommonGuiDialog handlers.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string.h>
#include <std/string>
#include <common/encoded_string.h>
#include <common/main_thread_call_list.h>
#include <common/string_util.h>
#include <graphics/surface/surface.h>
#include <math/using_vectormath/v2.h>
#include <math/using_vectormath/v4.h>
#include <plugin.h>
#include <versatileparam/idparam.h>
#include <widget/core/handler.h>
#include <widget/core/widget.h>
#include <widget/w_busyindicator.h>
#include <widget/w_button.h>
#include <widget/w_button_base.h>
#include <widget/w_check_box.h>
#include <widget/w_list_item.h>
#include <widget/w_list_view.h>
#include <widget/w_plane.h>
#include <widget/w_scene.h>
#include <widget/w_text.h>
#include <widget/w_text_box.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <popup_list_view.h>
#include "impose_net_plugin.h"

using namespace paf;
using namespace paf::common;
using namespace paf::graph;
using namespace paf::math;
using namespace paf::ui;

template <typename T>
static inline T *FindTypedChild(Widget *parent, uint32_t hash)
{
	if (parent->FindChild(IDParam(hash), 0) != NULL &&
	    parent->FindChild(IDParam(hash), 0)->IsInherit(T::TypeName()))
		return static_cast<T *>(parent->FindChild(IDParam(hash), 0));
	return NULL;
}

namespace {

class ErrorDialogHandler : public CommonGuiDialogHandler {
public:
	ErrorDialogHandler(ImposeNetUi *ui) : m_ui(ui)
	{
	}

	virtual ~ErrorDialogHandler()
	{
	}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)value;
		(void)button;
		if (m_ui != NULL) {
			if (m_ui->m_errorDlgId >= 0) {
				ImposeNetUtilReleaseDialog(m_ui->m_errorDlgId);
				m_ui->m_errorDlgId = -1;
			}
			if (m_ui->m_actionCb != NULL)
				m_ui->m_actionCb(IMPOSE_NET_ACTION_OK, m_ui->m_actionUserdata);
		}
	}

	ImposeNetUi *m_ui;
};

class ConnectingDialogHandler : public CommonGuiDialogHandler {
public:
	ConnectingDialogHandler(ImposeNetUi *ui) : m_ui(ui)
	{
	}

	virtual ~ConnectingDialogHandler()
	{
	}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)value;
		(void)button;
		if (m_ui != NULL) {
			m_ui->m_connectingCanceled = true;
			if (m_ui->m_actionCb != NULL)
				m_ui->m_actionCb(IMPOSE_NET_ACTION_CANCEL, m_ui->m_actionUserdata);
		}
	}

	ImposeNetUi *m_ui;
};

class ConfirmWifiDialogHandler : public CommonGuiDialogHandler {
public:
	ConfirmWifiDialogHandler(ImposeNetUi *ui) : m_ui(ui)
	{
	}

	virtual ~ConfirmWifiDialogHandler()
	{
	}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)value;
		if (m_ui != NULL) {
			if (m_ui->m_confirmWifiDlgId >= 0) {
				ImposeNetUtilReleaseDialog(m_ui->m_confirmWifiDlgId);
				m_ui->m_confirmWifiDlgId = -1;
			}
			if (button == 4) {
				if (m_ui->m_actionCb != NULL)
					m_ui->m_actionCb(IMPOSE_NET_ACTION_OK,
							 m_ui->m_actionUserdata);
			} else if (m_ui->m_actionCb != NULL) {
				m_ui->m_actionCb(IMPOSE_NET_ACTION_CANCEL, m_ui->m_actionUserdata);
			}
		}
	}

	ImposeNetUi *m_ui;
};

class ConfirmAdhocDialogHandler : public CommonGuiDialogHandler {
public:
	ConfirmAdhocDialogHandler(ImposeNetUi *ui) : m_ui(ui)
	{
	}

	virtual ~ConfirmAdhocDialogHandler()
	{
	}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)value;
		if (m_ui != NULL) {
			if (m_ui->m_confirmAdhocDlgId >= 0) {
				ImposeNetUtilReleaseDialog(m_ui->m_confirmAdhocDlgId);
				m_ui->m_confirmAdhocDlgId = -1;
			}
			if (button == 4) {
				if (m_ui->m_actionCb != NULL)
					m_ui->m_actionCb(IMPOSE_NET_ACTION_OK,
							 m_ui->m_actionUserdata);
			} else if (m_ui->m_actionCb != NULL) {
				m_ui->m_actionCb(IMPOSE_NET_ACTION_CANCEL, m_ui->m_actionUserdata);
			}
		}
	}

	ImposeNetUi *m_ui;
};

class EthWaitDialogHandler : public CommonGuiDialogHandler {
public:
	EthWaitDialogHandler(ImposeNetUi *ui) : m_ui(ui)
	{
	}

	virtual ~EthWaitDialogHandler()
	{
	}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)value;
		(void)button;
		if (m_ui != NULL && m_ui->m_actionCb != NULL)
			m_ui->m_actionCb(IMPOSE_NET_ACTION_CANCEL, m_ui->m_actionUserdata);
	}

	ImposeNetUi *m_ui;
};

class ImposeNetScrollListener : public EventListener {
public:
	ImposeNetScrollListener()
	{
	}

	virtual ~ImposeNetScrollListener()
	{
	}

	virtual int32_t Do(int32_t type, Handler *self, Event *e)
	{
		(void)type;
		(void)self;
		(void)e;
		ImposeNetUtilAcquireInputOwnership();
		return 0;
	}
};

typedef void (*ImposeNetItemCreateFn)(Widget *item, int32_t seg, int32_t cell, void *userdata);
typedef void (*ImposeNetItemDisposeFn)(Widget *item, int32_t seg, int32_t cell, void *userdata);

class ImposeNetItemFactory : public listview::ItemFactory {
public:
	__attribute__((noinline))
	ImposeNetItemFactory(const IDParam &tmplId, const IDParam &itemId,
			     ImposeNetItemCreateFn createFn, ImposeNetItemDisposeFn disposeFn,
			     void *userdata)
		: m_tmplId(tmplId), m_itemId(itemId), m_createFn(createFn),
		  m_disposeFn(disposeFn), m_userdata(userdata)
	{
	}

	virtual ~ImposeNetItemFactory()
	{
	}

	virtual ListItem *Create(CreateParam &param)
	{
		ListItem *item = NULL;

		if (ImposeNetUtilOpenTemplate(param.m_parent, m_tmplId) == 0) {
			item = static_cast<ListItem *>(param.m_parent->FindChild(m_itemId, 0));
			item->m_name = IDParam(string(""));
			v4 cellSz = param.m_list_view->GetCellSize(param.m_segment, param.m_cell);

			item->SetSize(cellSz, NULL, 65540, 0, 0.0f, NULL, NULL);
			item->SetAdjust(1, item->m_adjust_y, item->m_adjust_z);
			if (m_createFn != NULL)
				m_createFn(item, param.m_segment, param.m_cell, m_userdata);
		}
		return item;
	}

	virtual void Dispose(DisposeParam &param)
	{
		if (m_disposeFn != NULL)
			m_disposeFn(param.m_item, param.m_segment, param.m_cell, m_userdata);
		listview::ItemFactory::Dispose(param);
	}

	IDParam m_tmplId;
	IDParam m_itemId;
	ImposeNetItemCreateFn m_createFn;
	ImposeNetItemDisposeFn m_disposeFn;
	void *m_userdata;
};

} /* namespace */

ImposeNetUi::ImposeNetUi(ImposeNetApData *apData)
	: m_apData(apData), m_actionCb(NULL), m_apListScene(NULL), m_keyInputScene(NULL),
	  m_unused10(0), m_busyIndicator(NULL), m_actionUserdata(NULL), m_unused1C(0),
	  m_confirmWifiDlgId(-1), m_confirmAdhocDlgId(-1), m_connectingDlgId(-1),
	  m_errorDlgId(-1), m_ethWaitDlgId(-1), m_displayedApCount(0),
	  m_connectingCanceled(false), m_keyEditState(0), m_pendingErrorMsgId(),
	  m_pendingErrorParam()
{
}

ImposeNetUi::~ImposeNetUi()
{
	if (m_actionCb != NULL)
		m_actionCb = NULL;
}

void ImposeNetUi::SetupBusyIndicator(void)
{
	if (ImposeNetUtilOpenTemplate(m_apListScene, IDParam(IMPOSE_NET_ID_BUSY_TMPL)) == 0) {
		m_busyIndicator = FindTypedChild<BusyIndicator>(
			m_apListScene, IMPOSE_NET_ID_BUSY_INDICATOR);
		if (m_busyIndicator != NULL)
			m_busyIndicator->Hide(0xFF, NULL, NULL, 0.0f);
	}
}

void ImposeNetUi::ShowApList(void)
{
	PopupListViewConfig cfg;

	cfg.plugin = ImposeNetUtilGetPlugin();
	cfg.topLimit = 240.0f;
	cfg.bottomLimit = -240.0f;
	cfg.bottomPad = 5.0f;

	const wchar_t *titleStr = ImposeNetUtilGetString(IDParam(IMPOSE_NET_MSG_TITLE_SELECT_AP));
	EncodedString titleEnc;

	ScePafMisc_DCBA2BD4(&titleEnc, titleStr, EncodedString::Encoding_Utf16);
	cfg.titleText = ScePafMisc_1BE491D4(&titleEnc);
	ScePafMisc_B45A7521(&titleEnc);

	cfg.minSize = v4(760.0f, 440.0f, 0.0f, 0.0f);
	cfg.maxSize = v4(760.0f, 440.0f, 0.0f, 0.0f);

	int32_t baseRows = 2;

	if (m_apData->m_apAutoConfig == 1)
		baseRows = 4;
	else if (m_apData->m_apAutoConfig == 2)
		baseRows = 3;

	if (ImposeNetUtilSupportsWired())
		++baseRows;

	cfg.itemCount = baseRows;
	cfg.customItemFactory = new ImposeNetItemFactory(
		IDParam(IMPOSE_NET_ID_LIST_ITEM_TMPL),
		IDParam(IMPOSE_NET_ID_LIST_ITEM_ROOT),
		OnListItemCreate, OnListItemDispose, this);
	PopupListViewSetCloseCallback(&cfg, OnPopupClose, this);
	cfg.autoClose = false;
	cfg.pagePriority = 35;

	PopupListViewOpen(cfg, 0, 0);

	ListView *listView = PopupListViewGetListView(0);

	if (listView != NULL) {
		m_apListScene = listView->m_scene;
		SetupBusyIndicator();
		if (ImposeNetUtilSupportsWired()) {
			v2 margin(1470.0f, 1470.0f);

			listView->SetGenerateMargin(margin);
		} else {
			v2 margin(1400.0f, 1400.0f);

			listView->SetGenerateMargin(margin);
		}
		listView->AddEventListener(IMPOSE_NET_EVENT_SCROLL,
					   new ImposeNetScrollListener(), false);
	}
	ScePafWidget_A1193AAB(m_apListScene, true, false);
}

void ImposeNetUi::CloseApList(void)
{
	if (m_apListScene != NULL) {
		ScePafWidget_A1193AAB(m_apListScene, false, false);
		m_apListScene = NULL;
	}
	PopupListViewPopTo(0);
}

void ImposeNetUi::ShowApListScene(void)
{
	if (m_apListScene != NULL) {
		ScePafWidget_A1193AAB(m_apListScene, true, false);
		m_apListScene->Show(0xFF, NULL, NULL, 0.0f);
	}
}

void ImposeNetUi::HideApListScene(void)
{
	if (m_apListScene != NULL) {
		ScePafWidget_A1193AAB(m_apListScene, false, false);
		m_apListScene->Hide(0xFF, NULL, NULL, 0.0f);
	}
}

void ImposeNetUi::ShowConfirmWifiDialog(void)
{
	m_confirmWifiDlgId = ImposeNetUtilShowConfirmDialog(
		IDParam(IMPOSE_NET_MSG_CONFIRM_WIFI_ON),
		new ConfirmWifiDialogHandler(this));
	ImposeNetUtilAcquireInputOwnership();
}

void ImposeNetUi::CloseConfirmWifiDialog(void)
{
	if (m_confirmWifiDlgId >= 0) {
		ImposeNetUtilReleaseDialog(m_confirmWifiDlgId);
		m_confirmWifiDlgId = -1;
	}
}

void ImposeNetUi::ShowConfirmAdhocDialog(void)
{
	m_confirmAdhocDlgId = ImposeNetUtilShowConfirmDialog(
		IDParam(IMPOSE_NET_MSG_CONFIRM_DISCONNECT_ADHOC),
		new ConfirmAdhocDialogHandler(this));
	ImposeNetUtilAcquireInputOwnership();
}

void ImposeNetUi::CloseConfirmAdhocDialog(void)
{
	if (m_confirmAdhocDlgId >= 0) {
		ImposeNetUtilReleaseDialog(m_confirmAdhocDlgId);
		m_confirmAdhocDlgId = -1;
	}
}

void ImposeNetUi::ShowKeyInputDialog(void)
{
	IDParam secId;
	ImposeNetApEntry *ap = m_apData->GetSelected();
	uint32_t maxLen = 64;

	if (ap->security == 1) {
		secId.m_idhash = IMPOSE_NET_MSG_KEY_SEC_WEP;
		maxLen = 26;
	} else {
		secId.m_idhash = IMPOSE_NET_MSG_KEY_SEC_WPA;
	}

	wstring initialKey = m_apData->m_enteredKey;

	m_keyInputScene = ImposeNetUtilOpenKeyInputPage(
		IDParam(IMPOSE_NET_MSG_KEY_PROMPT_TITLE), secId,
		ap->ssid, &initialKey, 1, maxLen, false,
		OnKeyEditBegin, OnKeyEditEnd, OnKeyEnter, OnKeyTextChanged,
		OnKeyOk, OnKeyCancel, OnShowKeyToggle, this);

	if (m_keyInputScene != NULL)
		ScePafWidget_A1193AAB(m_keyInputScene, true, false);
}

void ImposeNetUi::CloseKeyInputDialog(void)
{
	ScePafWidget_A1193AAB(m_keyInputScene, false, false);
	ImposeNetUtilCloseKeyInputPage();
}

void ImposeNetUi::ShowConnectingDialog(const wstring &message)
{
	m_connectingDlgId = ImposeNetUtilShowLayoutDialog(
		message, &SceCommonGuiDialog_F8B2D7E1,
		new ConnectingDialogHandler(this));
	ImposeNetUtilSetDialogOpenCallback(m_connectingDlgId, OnConnectDialogOpen, this);
}

void ImposeNetUi::CloseConnectingDialog(void)
{
	m_connectingCanceled = false;
	if (m_connectingDlgId >= 0) {
		ImposeNetUtilReleaseDialog(m_connectingDlgId);
		m_connectingDlgId = -1;
	}
}

void ImposeNetUi::ShowEthWaitDialog(void)
{
	m_ethWaitDlgId = ImposeNetUtilShowEthWaitDialog(
		IDParam(IMPOSE_NET_MSG_WAIT_ETH_CABLE),
		new EthWaitDialogHandler(this));
	ImposeNetUtilAcquireInputOwnership();
}

void ImposeNetUi::CloseEthWaitDialog(void)
{
	if (m_ethWaitDlgId >= 0) {
		ImposeNetUtilReleaseDialog(m_ethWaitDlgId);
		m_ethWaitDlgId = -1;
	}
}

void ImposeNetUi::ShowErrorDialog(const IDParam &msgId, int32_t errorCode)
{
	m_pendingErrorMsgId = msgId;
	m_pendingErrorCode = errorCode;
	MainThreadCallList::Register(OnShowErrorDeferred, this);
}

void ImposeNetUi::ShowErrorParamDialog(const CommonGuiMessageDialogParam &param)
{
	m_pendingErrorParam = param;
	MainThreadCallList::Register(OnShowErrorParamDeferred, this);
	ImposeNetUtilAcquireInputOwnership();
}

void ImposeNetUi::CloseErrorDialog(void)
{
	if (m_errorDlgId >= 0) {
		ImposeNetUtilReleaseDialog(m_errorDlgId);
		m_errorDlgId = -1;
	}
}

void ImposeNetUi::SetActionCallback(ImposeNetUiActionCb cb, void *userdata)
{
	m_actionCb = cb;
	m_actionUserdata = userdata;
}

void ImposeNetUi::SetApButtonsEnabled(bool enabled)
{
	ListView *listView = PopupListViewGetListView(0);

	if (listView == NULL)
		return;

	int32_t apCount = (int32_t)m_apData->m_display.size();

	if (apCount <= 0)
		return;

	uint32_t startIdx = ImposeNetUtilSupportsWired() ? 1U : 0U;
	uint32_t endIdx = startIdx + (uint32_t)apCount;

	for (uint32_t i = startIdx; i < endIdx; ++i) {
		ListItem *item = listView->GetListItem(0, (int32_t)i);

		if (item == NULL)
			continue;

		Button *btn = FindTypedChild<Button>(item, IMPOSE_NET_ID_ITEM_BUTTON);

		if (btn != NULL) {
			if (enabled) {
				btn->AddEventListener(ButtonBase::CB_BTN_DECIDE,
						      new EventCBListener(OnApItemDecide, this),
						      false);
				btn->Enable(false);
			} else {
				btn->Disable(false);
				btn->DeleteEventCallback(ButtonBase::CB_BTN_DECIDE,
							 OnApItemDecide, NULL);
			}
		}
	}
}

static inline uint32_t SelectSignalTextureHash(uint32_t rssi)
{
	if (rssi == 0 || rssi <= 20)
		return IMPOSE_NET_TEX_SIGNAL_1;
	if (rssi <= 40)
		return IMPOSE_NET_TEX_SIGNAL_2;
	if (rssi <= 60)
		return IMPOSE_NET_TEX_SIGNAL_3;
	if (rssi <= 80)
		return IMPOSE_NET_TEX_SIGNAL_4;
	return IMPOSE_NET_TEX_SIGNAL_5;
}

void ImposeNetUi::UpdateApItemWidget(Widget *item, uint32_t apIndex)
{
	ImposeNetApEntry *ap = m_apData->GetDisplayAt(apIndex);

	if (ap == NULL)
		return;

	item->m_name = IDParam(string(ap->ssid));

	Text *titleText = FindTypedChild<Text>(item, IMPOSE_NET_ID_ITEM_TITLE_TEXT);

	if (titleText == NULL)
		return;

	titleText->SetString(wstring(L""));
	if (ap->isRegistered == 1) {
		EncodedString enc;

		ScePafMisc_C11CB5E4(&enc, ap->confName, EncodedString::Encoding_Utf8);
		titleText->SetString(wstring(ScePafMisc_53948F03(&enc)));
		ScePafMisc_B45A7521(&enc);
	} else if (ap->confType == 1 && m_apData->IsRegionJapan()) {
		titleText->SetString(wstring(
			ImposeNetUtilGetString(IDParam(IMPOSE_NET_MSG_PLAYSTATION_SPOT))));
	} else {
		EncodedString enc;

		ScePafMisc_C11CB5E4(&enc, ap->ssid, EncodedString::Encoding_Utf8);
		titleText->SetString(wstring(ScePafMisc_53948F03(&enc)));
		ScePafMisc_B45A7521(&enc);
	}

	item->GetSize(0);

	Plane *sigPlane = FindTypedChild<Plane>(item, IMPOSE_NET_ID_ITEM_SIGNAL_ICON);

	if (sigPlane == NULL)
		return;

	uint32_t sigHash = SelectSignalTextureHash(ap->rssiPercentage);

	sigPlane->SetTexture(ImposeNetUtilGetPlugin()->GetTexture(IDParam(sigHash)), 0, 0);

	Plane *lockPlane = FindTypedChild<Plane>(item, IMPOSE_NET_ID_ITEM_LOCK_ICON);

	if (lockPlane == NULL)
		return;

	if (ap->security != 0)
		lockPlane->Show(0xFF, NULL, NULL, 0.0f);
	else
		lockPlane->Hide(0xFF, NULL, NULL, 0.0f);

	Plane *savedPlane = FindTypedChild<Plane>(item, IMPOSE_NET_ID_ITEM_SAVED_ICON);

	if (savedPlane != NULL) {
		if (ap->isRegistered == 1)
			savedPlane->Show(0xFF, NULL, NULL, 0.0f);
		else
			savedPlane->Hide(0xFF, NULL, NULL, 0.0f);
	}
}

void ImposeNetUi::StartBusyIndicator(void)
{
	if (m_busyIndicator != NULL) {
		m_busyIndicator->Show(0xFF, NULL, NULL, 0.0f);
		static_cast<BusyIndicator *>(m_busyIndicator)->Start();
	}
}

void ImposeNetUi::RefreshApList(void)
{
	bool hasWired = ImposeNetUtilSupportsWired();
	int32_t wiredOff = hasWired ? 1 : 0;

	SetApButtonsEnabled(false);
	m_apData->RebuildDisplayList();

	int32_t newCount = (int32_t)m_apData->m_display.size();

	if (newCount <= 0) {
		SetApButtonsEnabled(true);
		return;
	}

	ListView *listView = PopupListViewGetListView(0);

	if (m_displayedApCount <= 0) {
		m_displayedApCount = newCount;
		PopupListViewInsertItem(wiredOff, newCount);
		if (listView != NULL) {
			v2 topPos(0.0f, 0.0f);

			listView->SetViewFocus(topPos, NULL, true, true);
		}
		return;
	}

	if (m_apListScene != NULL) {
		m_apListScene->SetTimerListener(
			IMPOSE_NET_TIMER_CONNECT_TIMEOUT, 1000.0f,
			new EventCBListener(OnBusyTimerTick, this));
	}
	StartBusyIndicator();

	if (listView != NULL) {
		int32_t overlap = (newCount > m_displayedApCount) ? m_displayedApCount : newCount;

		for (int32_t i = 0; i < overlap; ++i) {
			ListItem *item = listView->GetListItem(0, i + wiredOff);

			UpdateApItemWidget(item, (uint32_t)i);
		}

		int32_t oldCount = m_displayedApCount;

		m_displayedApCount = newCount;
		if (newCount > oldCount)
			PopupListViewInsertItem(oldCount + wiredOff, newCount - oldCount);
		else if (newCount < oldCount)
			PopupListViewDeleteItem(newCount + wiredOff, oldCount - newCount);
	}
}

void ImposeNetUi::SetupManualRow(Widget *titleText)
{
	if (titleText != NULL) {
		const wchar_t *str =
			ImposeNetUtilGetPlugin()->GetString(IDParam(IMPOSE_NET_MSG_SETUP_MANUAL));

		static_cast<Text *>(titleText)->SetString(wstring(str));
	}
}

void ImposeNetUi::SetupRakurakuRow(Widget *titleText, Widget *iconPlane)
{
	if (titleText != NULL) {
		const wchar_t *str = ImposeNetUtilGetPlugin()->GetString(
			IDParam(IMPOSE_NET_MSG_SETUP_RAKURAKU));

		static_cast<Text *>(titleText)->SetString(wstring(str));
	}
	if (iconPlane != NULL) {
		iconPlane->SetTexture(
			ImposeNetUtilGetPlugin()->GetTexture(IDParam(IMPOSE_NET_TEX_RAKURAKU)));
	}
}

void ImposeNetUi::SetupAossRow(Widget *titleText, Widget *iconPlane)
{
	if (titleText != NULL) {
		const wchar_t *str =
			ImposeNetUtilGetPlugin()->GetString(IDParam(IMPOSE_NET_MSG_SETUP_AOSS));

		static_cast<Text *>(titleText)->SetString(wstring(str));
	}
	if (iconPlane != NULL) {
		iconPlane->SetTexture(
			ImposeNetUtilGetPlugin()->GetTexture(IDParam(IMPOSE_NET_TEX_AOSS)));
	}
}

void ImposeNetUi::SetupWpsRow(Widget *titleText, Widget *iconPlane)
{
	if (titleText != NULL) {
		const wchar_t *str =
			ImposeNetUtilGetPlugin()->GetString(IDParam(IMPOSE_NET_MSG_SETUP_WPS));

		static_cast<Text *>(titleText)->SetString(wstring(str));
	}
	if (iconPlane != NULL) {
		v4 sz(100.0f, 50.0f, 0.0f, 0.0f);

		iconPlane->SetSize(sz, NULL, 65540, 0, 0.0f, NULL, NULL);
		iconPlane->SetTexture(
			ImposeNetUtilGetPlugin()->GetTexture(IDParam(IMPOSE_NET_TEX_WPS)));
	}
}

void ImposeNetUi::BindSetupItem(Widget *item, int32_t setupIdx)
{
	Plane *lockPlane = FindTypedChild<Plane>(item, IMPOSE_NET_ID_ITEM_LOCK_ICON);

	if (lockPlane == NULL)
		return;
	lockPlane->Hide(0xFF, NULL, NULL, 0.0f);

	Plane *sigPlane = FindTypedChild<Plane>(item, IMPOSE_NET_ID_ITEM_SIGNAL_ICON);

	if (sigPlane == NULL)
		return;
	sigPlane->Hide(0xFF, NULL, NULL, 0.0f);

	Plane *savedPlane = FindTypedChild<Plane>(item, IMPOSE_NET_ID_ITEM_SAVED_ICON);

	if (savedPlane == NULL)
		return;
	savedPlane->Hide(0xFF, NULL, NULL, 0.0f);

	Text *titleText = FindTypedChild<Text>(item, IMPOSE_NET_ID_ITEM_TITLE_TEXT);

	if (titleText == NULL)
		return;

	Plane *setupIcon = FindTypedChild<Plane>(item, IMPOSE_NET_ID_ITEM_SETUP_ICON);

	if (setupIcon == NULL)
		return;

	int32_t autoCfg = m_apData->m_apAutoConfig;

	switch (setupIdx) {
	case 0:
		SetupWpsRow(titleText, setupIcon);
		break;
	case 1:
		if (autoCfg == 0) {
			SetupManualRow(titleText);
			setupIcon->Hide(0xFF, NULL, NULL, 0.0f);
		} else {
			SetupAossRow(titleText, setupIcon);
		}
		break;
	case 2:
		if (autoCfg == 2) {
			SetupManualRow(titleText);
			setupIcon->Hide(0xFF, NULL, NULL, 0.0f);
		} else {
			SetupRakurakuRow(titleText, setupIcon);
		}
		break;
	case 3:
		SetupManualRow(titleText);
		setupIcon->Hide(0xFF, NULL, NULL, 0.0f);
		break;
	default:
		break;
	}

	Button *btn = FindTypedChild<Button>(item, IMPOSE_NET_ID_ITEM_BUTTON);

	if (btn != NULL) {
		btn->AddEventListener(ButtonBase::CB_BTN_DECIDE,
				      new EventCBListener(OnSetupItemDecide, this), false);
	}
}

void ImposeNetUi::BindApItem(Widget *item, int32_t cellIdx)
{
	int32_t apIdx = cellIdx - (ImposeNetUtilSupportsWired() ? 1 : 0);
	ImposeNetApEntry *ap = m_apData->GetDisplayAt((uint32_t)apIdx);

	if (ap == NULL)
		return;

	item->m_name = IDParam(string(ap->ssid));

	Plane *setupIcon = FindTypedChild<Plane>(item, IMPOSE_NET_ID_ITEM_SETUP_ICON);

	if (setupIcon == NULL)
		return;
	setupIcon->Hide(0xFF, NULL, NULL, 0.0f);

	Plane *subIcon = FindTypedChild<Plane>(item, IMPOSE_NET_ID_ITEM_SUB_ICON);

	if (subIcon == NULL)
		return;
	subIcon->Hide(0xFF, NULL, NULL, 0.0f);

	Text *titleText = FindTypedChild<Text>(item, IMPOSE_NET_ID_ITEM_TITLE_TEXT);

	if (titleText == NULL)
		return;

	if (ap->isRegistered == 1) {
		EncodedString enc;

		ScePafMisc_C11CB5E4(&enc, ap->confName, EncodedString::Encoding_Utf8);
		titleText->SetString(wstring(ScePafMisc_53948F03(&enc)));
		ScePafMisc_B45A7521(&enc);
	} else if (ap->confType == 1 && m_apData->IsRegionJapan()) {
		titleText->SetString(wstring(
			ImposeNetUtilGetString(IDParam(IMPOSE_NET_MSG_PLAYSTATION_SPOT))));
	} else {
		EncodedString enc;

		ScePafMisc_C11CB5E4(&enc, ap->ssid, EncodedString::Encoding_Utf8);
		titleText->SetString(wstring(ScePafMisc_53948F03(&enc)));
		ScePafMisc_B45A7521(&enc);
	}

	item->GetSize(0);

	Plane *sigPlane = FindTypedChild<Plane>(item, IMPOSE_NET_ID_ITEM_SIGNAL_ICON);

	if (sigPlane == NULL)
		return;

	uint32_t sigHash = SelectSignalTextureHash(ap->rssiPercentage);

	sigPlane->SetTexture(ImposeNetUtilGetPlugin()->GetTexture(IDParam(sigHash)), 0, 0);

	Plane *lockPlane = FindTypedChild<Plane>(item, IMPOSE_NET_ID_ITEM_LOCK_ICON);

	if (lockPlane == NULL)
		return;
	if (ap->security == 0)
		lockPlane->Hide(0xFF, NULL, NULL, 0.0f);

	Plane *savedPlane = FindTypedChild<Plane>(item, IMPOSE_NET_ID_ITEM_SAVED_ICON);

	if (savedPlane == NULL)
		return;
	if (ap->isRegistered != 1)
		savedPlane->Hide(0xFF, NULL, NULL, 0.0f);

	Button *btn = FindTypedChild<Button>(item, IMPOSE_NET_ID_ITEM_BUTTON);

	if (btn != NULL && m_apListScene != NULL) {
		if (m_apListScene->m_map_t_listener.find(IMPOSE_NET_TIMER_CONNECT_TIMEOUT) ==
		    m_apListScene->m_map_t_listener.end()) {
			btn->AddEventListener(ButtonBase::CB_BTN_DECIDE,
					      new EventCBListener(OnApItemDecide, this), false);
		} else {
			btn->Disable(false);
		}
	}
}

void ImposeNetUi::BindWiredItem(Widget *item)
{
	item->m_name = IDParam(string("wired"));

	Plane *setupIcon = FindTypedChild<Plane>(item, IMPOSE_NET_ID_ITEM_SETUP_ICON);

	if (setupIcon == NULL)
		return;
	setupIcon->Hide(0xFF, NULL, NULL, 0.0f);

	Plane *subIcon = FindTypedChild<Plane>(item, IMPOSE_NET_ID_ITEM_SUB_ICON);

	if (subIcon == NULL)
		return;
	subIcon->Hide(0xFF, NULL, NULL, 0.0f);

	Text *titleText = FindTypedChild<Text>(item, IMPOSE_NET_ID_ITEM_TITLE_TEXT);

	if (titleText == NULL)
		return;
	titleText->SetString(wstring(ImposeNetUtilGetString(IDParam(IMPOSE_NET_MSG_WIRED))));

	Plane *sigPlane = FindTypedChild<Plane>(item, IMPOSE_NET_ID_ITEM_SIGNAL_ICON);

	if (sigPlane == NULL)
		return;
	sigPlane->SetTexture(ImposeNetUtilGetPlugin()->GetTexture(IDParam(IMPOSE_NET_TEX_WIRED)), 0, 0);

	Plane *lockPlane = FindTypedChild<Plane>(item, IMPOSE_NET_ID_ITEM_LOCK_ICON);

	if (lockPlane == NULL)
		return;
	lockPlane->Hide(0xFF, NULL, NULL, 0.0f);

	Plane *savedPlane = FindTypedChild<Plane>(item, IMPOSE_NET_ID_ITEM_SAVED_ICON);

	if (savedPlane == NULL)
		return;

	Button *btn = FindTypedChild<Button>(item, IMPOSE_NET_ID_ITEM_BUTTON);

	if (btn != NULL) {
		btn->AddEventListener(ButtonBase::CB_BTN_DECIDE,
				      new EventCBListener(OnWiredItemDecide, this), false);
	}
}

void ImposeNetUi::OnListItemCreate(Widget *item, int32_t seg, int32_t cell, void *userdata)
{
	(void)seg;
	ImposeNetUi *ui = static_cast<ImposeNetUi *>(userdata);

	if (item == NULL || !item->IsInherit(ListItem::TypeName()))
		return;

	bool hasWired = ImposeNetUtilSupportsWired();
	int32_t offset = 0;

	if (cell == 0 && hasWired) {
		ui->BindWiredItem(item);
		return;
	}
	if (cell != 0)
		offset = hasWired ? 1 : 0;

	if (ui->m_displayedApCount != 0 && cell < offset + ui->m_displayedApCount)
		ui->BindApItem(item, cell);
	else
		ui->BindSetupItem(item, cell - (offset + ui->m_displayedApCount));
}

void ImposeNetUi::OnListItemDispose(Widget *item, int32_t seg, int32_t cell, void *userdata)
{
	(void)item;
	(void)seg;
	(void)cell;
	(void)userdata;
}

void ImposeNetUi::OnPopupClose(int32_t selectedIdx, void *userdata)
{
	(void)selectedIdx;
	ImposeNetUi *ui = static_cast<ImposeNetUi *>(userdata);

	if (ui != NULL && ui->m_actionCb != NULL)
		ui->m_actionCb(IMPOSE_NET_ACTION_LIST_CLOSE, ui->m_actionUserdata);
}

int32_t ImposeNetUi::OnConnectDialogOpen(int32_t dialogId, void *userdata)
{
	(void)dialogId;
	ImposeNetUi *ui = static_cast<ImposeNetUi *>(userdata);

	if (ui != NULL && ui->m_actionCb != NULL)
		ui->m_actionCb(IMPOSE_NET_ACTION_CONNECT_SHOWN, ui->m_actionUserdata);
	return 0;
}

void ImposeNetUi::OnSetupItemDecide(int32_t type, Handler *self, Event *ev, void *userdata)
{
	(void)type;
	(void)ev;
	ImposeNetUi *ui = static_cast<ImposeNetUi *>(userdata);

	if (ui != NULL) {
		ListItem *item = static_cast<ListItem *>(static_cast<Widget *>(self)->m_parent);
		int32_t wiredOff = ImposeNetUtilSupportsWired() ? 1 : 0;

		ui->m_apData->m_selectedSetupIdx = item->GetCellIndex() - wiredOff;
		if (ui->m_actionCb != NULL)
			ui->m_actionCb(IMPOSE_NET_ACTION_SELECT_SETUP, ui->m_actionUserdata);
	}
}

void ImposeNetUi::OnApItemDecide(int32_t type, Handler *self, Event *ev, void *userdata)
{
	(void)type;
	(void)ev;
	ImposeNetUi *ui = static_cast<ImposeNetUi *>(userdata);

	if (ui != NULL) {
		ListItem *item = static_cast<ListItem *>(static_cast<Widget *>(self)->m_parent);

		if (item != NULL) {
			int32_t wiredOff = ImposeNetUtilSupportsWired() ? 1 : 0;

			ui->m_apData->SelectDisplayAt((uint32_t)(item->GetCellIndex() - wiredOff));
			if (ui->m_actionCb != NULL)
				ui->m_actionCb(IMPOSE_NET_ACTION_SELECT_AP, ui->m_actionUserdata);
		}
	}
}

void ImposeNetUi::OnWiredItemDecide(int32_t type, Handler *self, Event *ev, void *userdata)
{
	(void)type;
	(void)ev;
	ImposeNetUi *ui = static_cast<ImposeNetUi *>(userdata);

	if (ui != NULL && static_cast<Widget *>(self)->m_parent != NULL && ui->m_actionCb != NULL)
		ui->m_actionCb(IMPOSE_NET_ACTION_SELECT_WIRED, ui->m_actionUserdata);
}

void ImposeNetUi::SetKeyPageWidgetsFocusable(bool focusable)
{
	Widget *w;

	w = m_keyInputScene->FindChild(IDParam(IMPOSE_NET_ID_KEY_TEXT_BOX), 0);
	if (w != NULL)
		w->EnableFocusEvent(focusable);

	w = m_keyInputScene->FindChild(IDParam(IMPOSE_NET_ID_KEY_SHOW_CHECKBOX), 0);
	if (w != NULL)
		w->EnableFocusEvent(focusable);

	w = m_keyInputScene->FindChild(IDParam(IMPOSE_NET_ID_KEY_CANCEL_BTN), 0);
	if (w != NULL)
		w->EnableFocusEvent(focusable);

	w = m_keyInputScene->FindChild(IDParam(IMPOSE_NET_ID_KEY_OK_BTN), 0);
	if (w != NULL)
		w->EnableFocusEvent(focusable);
}

void ImposeNetUi::OnKeyEditBegin(int32_t type, Handler *self, Event *ev, void *userdata)
{
	(void)type;
	(void)ev;
	ImposeNetUi *ui = static_cast<ImposeNetUi *>(userdata);

	if (ui != NULL) {
		ui->SetKeyPageWidgetsFocusable(false);
		ui->m_keyEditState = 1;
		ImposeNetUtilShiftDialogForIme(static_cast<Widget *>(self), true);
	}
}

void ImposeNetUi::HandleKeyEditEnd(int32_t type, Handler *widget)
{
	(void)type;
	wstring key;

	SetKeyPageWidgetsFocusable(true);
	if (m_keyEditState != 3) {
		ImposeNetUtilShiftDialogForIme(static_cast<Widget *>(widget), false);
		if (m_keyEditState == 2) {
			m_keyEditState = 0;
			return;
		}
		key.assign(NULL, 0);
		static_cast<TextBox *>(widget)->GetString(key);
		m_apData->m_enteredKey = key;
	}
	if (m_keyEditState != 0)
		m_keyEditState = 0;
}

void ImposeNetUi::OnKeyEditEnd(int32_t type, Handler *self, Event *ev, void *userdata)
{
	(void)ev;
	ImposeNetUi *ui = static_cast<ImposeNetUi *>(userdata);

	if (ui != NULL)
		ui->HandleKeyEditEnd(type, self);
}

void ImposeNetUi::HandleKeySubmit(int32_t type, Handler *widget, Event *ev, bool fromEnter)
{
	(void)type;
	(void)ev;
	wstring key;

	m_keyEditState = fromEnter ? 3 : 0;

	ImposeNetApEntry *ap = m_apData->GetSelected();

	if (ap == NULL)
		return;

	wstring ssidWide;
	string ssidUtf8(ap->ssid);

	ssidWide.assign(NULL, 0);
	Utf8ToUtf16(ssidUtf8, &ssidWide, 0);
	wstring checkCopy = ssidWide;

	if (!ImposeNetUtilValidateString(checkCopy, 5)) {
		m_keyEditState = 2;
		if (fromEnter)
			static_cast<TextBox *>(widget)->EndEdit();
		key.assign(NULL, 0);
		m_apData->m_enteredKey = key;
		ShowErrorDialog(IDParam(IMPOSE_NET_MSG_INVALID_SSID), 0);
		return;
	}

	key.assign(NULL, 0);
	int32_t valid;

	if (fromEnter) {
		static_cast<TextBox *>(widget)->GetString(key);
		static_cast<TextBox *>(widget)->EndEdit();
		wstring keyCopy = key;

		valid = ImposeNetUtilCheckKeyValid(keyCopy, (int32_t)ap->security);
	} else {
		valid = ImposeNetUtilReadAndCheckKey(&key, (int32_t)ap->security);
	}

	if (valid == 1) {
		m_apData->m_enteredKey = key;
		ScePafWidget_A1193AAB(m_keyInputScene, false, false);
		ImposeNetUtilCloseKeyInputPage();
		if (m_actionCb != NULL)
			m_actionCb(IMPOSE_NET_ACTION_OK, m_actionUserdata);
	} else {
		m_keyEditState = 2;
		key.assign(NULL, 0);
		m_apData->m_enteredKey = key;

		IDParam errId;

		errId.m_idhash = (ap->security == 2) ? IMPOSE_NET_MSG_INVALID_WPA_KEY
						     : IMPOSE_NET_MSG_INVALID_WEP_KEY;
		ShowErrorDialog(errId, 0);
	}
}

void ImposeNetUi::OnKeyEnter(int32_t type, Handler *self, Event *ev, void *userdata)
{
	ImposeNetUi *ui = static_cast<ImposeNetUi *>(userdata);

	if (ui != NULL)
		ui->HandleKeySubmit(type, self, ev, true);
}

void ImposeNetUi::OnKeyTextChanged(int32_t type, Handler *self, Event *ev, void *userdata)
{
	(void)type;
	(void)ev;
	ImposeNetUi *ui = static_cast<ImposeNetUi *>(userdata);

	if (ui != NULL) {
		wstring str;

		static_cast<TextBox *>(self)->GetString(str);
		ImposeNetUtilSetKeyOkEnabled(str.size() != 0);
	}
}

void ImposeNetUi::OnKeyOk(int32_t type, Handler *self, Event *ev, void *userdata)
{
	ImposeNetUi *ui = static_cast<ImposeNetUi *>(userdata);

	if (ui != NULL)
		ui->HandleKeySubmit(type, self, ev, false);
}

void ImposeNetUi::OnKeyCancel(int32_t type, Handler *self, Event *ev, void *userdata)
{
	(void)type;
	(void)self;
	(void)ev;
	ImposeNetUi *ui = static_cast<ImposeNetUi *>(userdata);

	if (ui != NULL) {
		ScePafWidget_A1193AAB(ui->m_keyInputScene, false, false);
		ImposeNetUtilCloseKeyInputPage();
		if (ui->m_actionCb != NULL)
			ui->m_actionCb(IMPOSE_NET_ACTION_CANCEL, ui->m_actionUserdata);
	}
}

void ImposeNetUi::HandleShowKeyToggle(int32_t type, Handler *widget)
{
	(void)type;
	CheckBox *check = static_cast<CheckBox *>(widget);
	TextBox *keyBox = FindTypedChild<TextBox>(check->m_scene, IMPOSE_NET_ID_KEY_TEXT_BOX);

	if (keyBox != NULL)
		keyBox->SetPasswordMode(check->IsChecked());
}

void ImposeNetUi::OnShowKeyToggle(int32_t type, Handler *self, Event *ev, void *userdata)
{
	(void)ev;
	ImposeNetUi *ui = static_cast<ImposeNetUi *>(userdata);

	if (ui != NULL)
		ui->HandleShowKeyToggle(type, self);
}

void ImposeNetUi::OnShowErrorDeferred(void *userdata)
{
	ImposeNetUi *ui = static_cast<ImposeNetUi *>(userdata);

	MainThreadCallList::Unregister(OnShowErrorDeferred, ui);
	ui->m_errorDlgId = ImposeNetUtilShowErrorDialog(
		ui->m_pendingErrorMsgId, ui->m_pendingErrorCode,
		new ErrorDialogHandler(ui), NULL);
}

void ImposeNetUi::OnShowErrorParamDeferred(void *userdata)
{
	ImposeNetUi *ui = static_cast<ImposeNetUi *>(userdata);

	MainThreadCallList::Unregister(OnShowErrorParamDeferred, ui);
	ui->m_errorDlgId = ImposeNetUtilShowErrorParamDialog(
		&ui->m_pendingErrorParam, new ErrorDialogHandler(ui), NULL);
}

void ImposeNetUi::KillBusyTimer(void)
{
	if (m_apListScene != NULL &&
	    m_apListScene->m_map_t_listener.find(IMPOSE_NET_TIMER_CONNECT_TIMEOUT) ==
		    m_apListScene->m_map_t_listener.end())
		m_apListScene->KillTimer(IMPOSE_NET_TIMER_CONNECT_TIMEOUT);
}

void ImposeNetUi::OnBusyTimerTick(int32_t type, Handler *self, Event *ev, void *userdata)
{
	(void)type;
	(void)self;
	(void)ev;
	ImposeNetUi *ui = static_cast<ImposeNetUi *>(userdata);

	if (ui != NULL) {
		if (ui->m_busyIndicator != NULL) {
			static_cast<BusyIndicator *>(ui->m_busyIndicator)->Stop();
			ui->m_busyIndicator->Hide(0xFF, NULL, NULL, 0.0f);
		}
		ui->KillBusyTimer();
		if (ui->m_apListScene != NULL)
			ui->SetApButtonsEnabled(true);
	}
}
