/*
 * host_select_pages.cpp: Concrete UI step pages for SceContentManager
 * host_select_plugin (matching resource/host_select_plugin.xml).
 * Sony path:
 *   vsh/app/host_collabo/content_manager/src/host_select_plugin/
 * 3.650.011-TOOL: 0x8101fc60..0x81026f86
 */
#include "host_select_jobs.h"
#include "popup_list_view.h"

#include <framework.h>
#include <common/transition.h>
#include <inputdevice/inputdevice.h>
#include <graphics/text/text_style.h>
#include <widget/wutil.h>
#include <widget/w_button.h>
#include <widget/w_check_box.h>
#include <widget/w_image_button.h>
#include <widget/w_list_view.h>
#include <widget/w_plane.h>
#include <widget/w_scene.h>
#include <widget/w_text.h>
#include <widget/w_text_box.h>
#include <widget/core/handler.h>
#include <widget/core/widget.h>
#include <std/string.h>

extern "C" int imposeIsDolce(void);

/* Helper page/widget IDs from host_select_plugin.xml */
#define HS_PAGE_HOST_MENU		0xE05DEDC4u
#define HS_PAGE_CONNECT_MODE_MENU	0xE5A727F6u
#define HS_PAGE_REGISTERED_LIST		0xA312F17Cu
#define HS_PAGE_UNREGISTERED_LIST	0x9DF3FD2Eu
#define HS_PAGE_PIN_CODE		0x6785B338u /* "page_pin_code" */
#define HS_PAGE_COMPLETE		0x6CD7E7B8u /* "page_complete" */
#define HS_PAGE_CONFIRM			0xA5AB3EDEu
#define HS_PAGE_PC_GUIDE		0x2C2781AEu
#define HS_PAGE_WAIT_USB		0x3D912CD6u
#define HS_PAGE_CONNECT_GUIDE		0xE2BF294Du
#define HS_PAGE_BULLET_GUIDE		0xE377BD27u
#define HS_PAGE_CONNECT_BULLET_GUIDE	0x32D01F62u
#define HS_PAGE_NASNE_UPDATE_GUIDE	0xEF002671u
#define HS_PAGE_PS3_UPDATE_GUIDE	0x6C6F9B56u
#define HS_PAGE_CMA_URL			0x1416834Au

#define HS_ID_MENU_BASE			0x070CDE53u /* "menu_base" */
#define HS_ID_LIST			0x38B62BE4u /* "list" */
#define HS_ID_MSG			0x19F34EE1u /* "msg" */
#define HS_ID_URL			0x81736358u /* "url" */
#define HS_ID_PIN_CODE			0x503D9A58u /* "pin_code" */
#define HS_ID_NO_BUTTON			0xB03A179Du /* "no_button" */
#define HS_ID_YES_BUTTON		0x19EB3767u /* "yes_button" */
#define HS_ID_CONNECT_BUTTON		0x5393F285u /* "connect_button" */
#define HS_ID_IMAGE_BASE		0xCB82FBA7u /* "image_base" */
#define HS_ID_DOWNLOAD_BUTTON		0x6F425D5Du

#define HS_TPL_MENU_BUTTON		0xD11CD9AFu /* "template_menu_button" */
#define HS_TPL_MENU_BUTTON_HOST		0xC9FCEFCAu
#define HS_ID_MENU_ITEM			0xD016A648u
#define HS_ID_MENU_ICON			0xF8995BA5u /* "icon" */
#define HS_ID_MENU_NAME			0x6AE99955u /* "name" */
#define HS_ID_MENU_BUTTON		0x7B7FCC78u /* "button" */
#define HS_TPL_MENU_BADGE		0xB8F563CDu
#define HS_ID_MENU_BADGE_ICON		0xF50F6EF3u
#define HS_TPL_HOST_ITEM		0x6F902D7Du

/* Texture / string IDs */
#define HS_TEX_PS3			0x6EEEA1DCu /* "tex_ps3" */
#define HS_TEX_PC			0x556A1026u /* "tex_pc" */
#define HS_TEX_ONLINE_STORAGE		0xBE15B15Cu /* "tex_online_storage" */
#define HS_TEX_NASNE			0x683AEEC4u /* "tex_nasne" */
#define HS_TEX_USB			0x00881194u
#define HS_TEX_WIFI			0x271974F8u
#define HS_TEX_VITA			0x8EECD0B0u

#define HS_MSG_PS3			0x7366C5FAu /* "msg_ps3" */
#define HS_MSG_PC			0x1DFBAE4Eu /* "msg_pc" */
#define HS_MSG_ONLINE_STORAGE		0x7DC5822Fu /* "msg_online_storage" */
#define HS_MSG_NASNE			0x5D025D13u /* "msg_nasne" */
#define HS_MSG_USB_CABLE		0xC8634324u /* "msg_usb_cable" */
#define HS_MSG_WIFI			0x8F0CA453u /* "msg_wifi" */
#define HS_MSG_CONNECT_PC		0xF07277F2u /* "msg_connect_pc" */
#define HS_MSG_CONNECT_PS3		0x86BB4F0Fu /* "msg_connect_ps3" */
#define HS_MSG_REGISTER_DEVICE		0x3A3B0CB2u /* "msg_register_device" */
#define HS_MSG_DELETE			0xF1811D32u /* "msg_delete" */
#define HS_MSG_SELECT_ALL		0x969EBB29u /* "msg_select_all" */
#define HS_MSG_CLEAR_ALL		0x47611287u /* "msg_clear_all" */
#define HS_MSG_BACK			0xAA2C6D2Au /* "msg_back" */
#define HS_MSG_CANCEL			0xADCD9ADFu /* "msg_cancel_vb" */
#define HS_MSG_NEXT			0x1EFC6CBEu /* "msg_next" */
#define HS_MSG_OK			0x805BECA6u /* "msg_ok" */
#define HS_MSG_REGISTER			0x2225E0F2u /* "msg_register_vb" */
#define HS_MSG_WAIT			0x632B6733u /* "msg_wait" */
#define HS_MSG_REGISTERED_DONE		0x1261602Bu

/* Callback adapter for pages */
template <class T>
class HsPageCallback : public HostSelectCallback {
public:
	typedef void (T::*Method)(int result, int param);

	HsPageCallback(T *target, Method method, int param = 0)
		: m_target(target), m_method(method), m_param(param)
	{
	}

	virtual void Invoke(int result)
	{
		if (m_target != NULL && m_method != NULL)
			(m_target->*m_method)(result, m_param);
	}

	T *m_target;
	Method m_method;
	int m_param;
};

/* Callback adapter for error dialogs. */
template <class T>
class HsErrorCallback : public HostSelectErrorCallback {
public:
	typedef void (T::*Method)(int param);

	HsErrorCallback(T *target, Method method, int param = 0)
		: m_target(target), m_method(method), m_param(param)
	{
	}

	virtual void Invoke()
	{
		if (m_target != NULL && m_method != NULL)
			(m_target->*m_method)(m_param);
	}

	T *m_target;
	Method m_method;
	int m_param;
};

/* Callback adapter for page buttons/items that are selected. */
template <class T>
class HsItemSelectCallback : public HsPageCallback<T> {
public:
	typedef typename HsPageCallback<T>::Method Method;

	HsItemSelectCallback(T *target, Method method, int param = 0)
		: HsPageCallback<T>(target, method, param)
	{
	}
};

/* Callback adapter for dialogs opened from the page. */
template <class T>
class HsDialogCallback : public HsPageCallback<T> {
public:
	typedef typename HsPageCallback<T>::Method Method;

	HsDialogCallback(T *target, Method method, int param = 0)
		: HsPageCallback<T>(target, method, param)
	{
	}
};

/* Callback adapter for IME text changes. */
template <class T>
class HsTextCallback : public HostSelectTextCallback {
public:
	typedef void (T::*Method)(const wchar_t *text, int param);

	HsTextCallback(T *target, Method method, int param = 0)
		: m_target(target), m_method(method), m_param(param)
	{
	}

	virtual void Invoke(const wchar_t *text)
	{
		if (m_target != NULL && m_method != NULL)
			(m_target->*m_method)(text, m_param);
	}

	T *m_target;
	Method m_method;
	int m_param;
};

/* Callback adapter for popup options selected from the page. */
template <class T>
class HsOptionCallback : public HsPageCallback<T> {
public:
	typedef typename HsPageCallback<T>::Method Method;

	HsOptionCallback(T *target, Method method, int param = 0)
		: HsPageCallback<T>(target, method, param)
	{
	}
};

/* Callback adapter for page jobs. */
template <class T>
class HsPageJobCallback : public HostSelectCallback {
public:
	typedef void (T::*Method)(int result, int param);

	HsPageJobCallback(T *target, Method method, int param = 0)
		: m_target(target), m_method(method), m_param(param)
	{
	}

	virtual void Invoke(int result)
	{
		if (m_target->m_result != 0x7FFFFFFF)
			m_target->Exit();
		else if (m_target != NULL && m_method != NULL)
			(m_target->*m_method)(result, m_param);
	}

	T *m_target;
	Method m_method;
	int m_param;
};

/* Callback interface for list item widgets. */
class HsWidgetCallback {
public:
	virtual ~HsWidgetCallback() {}
	virtual void Invoke(paf::ui::Widget *widget, int index) = 0;
};

/* Callback adapter for configuring a list item. */
template <class T>
class HsItemSetupCallback : public HsWidgetCallback {
public:
	typedef void (T::*Method)(paf::ui::Widget *widget, int index, int param);

	HsItemSetupCallback(T *target, Method method, int param = 0)
		: m_target(target), m_method(method), m_param(param)
	{
	}

	virtual void Invoke(paf::ui::Widget *widget, int index)
	{
		if (m_target != NULL && m_method != NULL)
			(m_target->*m_method)(widget, index, m_param);
	}

	T *m_target;
	Method m_method;
	int m_param;
};

/* Shared list item factory. */
class HsItemFactoryBase : public paf::ui::listview::ItemFactory {
public:
	HsItemFactoryBase(HsWidgetCallback *setupCb, HostSelectCallback *selectCb);
	virtual ~HsItemFactoryBase();

	void OnItemButtonEvent(paf::ui::EventListener *listener, int eventType,
			       paf::ui::Handler *handler, paf::ui::Event *event, int cell);

	HsWidgetCallback *m_setupCb;
	HostSelectCallback *m_selectCb;
};

/* ---- HostSelectPageBase (0x81021d4c..0x81022052) ---- */

HostSelectPageBase::HostSelectPageBase(const paf::IDParam &pageId)
	: HostSelectStep(), m_pageId(pageId), m_scene(NULL)
{
}

HostSelectPageBase::~HostSelectPageBase()
{
}

void HostSelectPageBase::Enter(HostSelectCallback *callback)
{
	HostSelectStep::Enter(callback);
	OnOpen();
}

void HostSelectPageBase::Exit()
{
	HostSelectStep::Exit();
}

void HostSelectPageBase::Cancel()
{
	if (m_result == 0x7FFFFFFF)
		CloseWithResult(-2);
	else
		m_result = -2;
}

void HostSelectPageBase::ShowTransition()
{
	switch (g_hsTransitionAnim) {
	case 1:
		hsBgShow();
		hsHeaderShow(1);
		ScePafCommon_6CF3A3C8(0.0f, m_scene,
				      paf::common::transition::Type_SlideFromBottom1,
				      false, false);
		break;
	case 4:
		hsHeaderShow(2);
		ScePafCommon_6CF3A3C8(0.0f, m_scene,
				      paf::common::transition::Type_SlideFromRight2,
				      false, false);
		break;
	case 5:
		hsHeaderShow(3);
		ScePafCommon_6CF3A3C8(0.0f, m_scene,
				      paf::common::transition::Type_SlideFromLeft1,
				      false, false);
		break;
	default:
		break;
	}
}

void HostSelectPageBase::OnHideComplete(int eventId, paf::ui::Handler *widget,
					paf::ui::Event *event)
{
	(void)eventId;
	(void)widget;
	(void)event;
	m_scene->KillTimer(paf::ui::Handler::CB_TIMEOUT);
	hsPageClose(m_pageId);
	m_scene = NULL;
	paf::inputdevice::Unlock(0x7F);
	Exit();
}

class HostSelectPageBase::HideTimerListener : public paf::ui::EventListener {
public:
	typedef void (HostSelectPageBase::*Method)(int, paf::ui::Handler *,
						   paf::ui::Event *);

	HideTimerListener(HostSelectPageBase *target, Method method)
		: m_target(target), m_method(method)
	{
	}

	virtual int32_t Do(int32_t eventId, paf::ui::Handler *widget,
			   paf::ui::Event *event)
	{
		if (m_target != NULL && m_method != NULL)
			(m_target->*m_method)(eventId, widget, event);
		return 0;
	}

private:
	HostSelectPageBase *m_target;
	Method m_method;
};

void HostSelectPageBase::HideTransition()
{
	float delay = 0.0f;
	if (g_hsTransitionAnim > 3) {
		if (g_hsTransitionAnim <= 4) {
			hsHeaderHide(2);
			delay = ScePafCommon_B48C9BDC(
				0.0f, m_scene,
				paf::common::transition::Type_SlideFromLeft1,
				false, false);
			hsPlayCommonSE(0, 1.0f);
		} else if (g_hsTransitionAnim <= 5) {
			hsHeaderHide(3);
			delay = ScePafCommon_B48C9BDC(
				0.0f, m_scene,
				paf::common::transition::Type_SlideFromRight2,
				false, false);
			hsPlayCommonSE(2, 1.0f);
		}
	} else if (g_hsTransitionAnim > 1) {
		hsBgHide();
		hsHeaderHide(4);
		delay = ScePafCommon_B48C9BDC(
			0.0f, m_scene,
			paf::common::transition::Type_SlideFromBottom1,
			false, false);
		hsPlayCommonSE(g_hsTransitionAnim != 2 ? 1 : 0, 1.0f);
	}
	if (delay > 0.0f) {
		m_scene->SetTimerListener(
			paf::ui::Handler::CB_TIMEOUT, delay,
			new HideTimerListener(this, &HostSelectPageBase::OnHideComplete));
	} else {
		m_scene->KillTimer(paf::ui::Handler::CB_TIMEOUT);
		hsPageClose(m_pageId);
		m_scene = NULL;
		paf::inputdevice::Unlock(0x7F);
		Exit();
	}
}

void HostSelectPageBase::OnOpen()
{
	m_scene = hsPageOpen(m_pageId, 2);
	OnSetup();
	ShowTransition();
}

void HostSelectPageBase::CloseWithResult(int result)
{
	m_result = result;
	paf::inputdevice::Lock(0x7F);
	UpdateTransition();
	HideTransition();
}

void HostSelectPageBase::UpdateTransition()
{
	int anim = 0;
	if (m_result != -2) {
		anim = 3;
		if (m_result >= 0) {
			anim = 4;
			if (m_result == 2)
				anim = 5;
		}
	}
	g_hsTransitionAnim = anim;
}

void HostSelectPageBase::OnHeaderButton(int buttonId, int)
{
	switch (buttonId) {
	case 0:
		CloseWithResult(-1);
		break;
	case 1:
	case 3:
		CloseWithResult(2);
		break;
	case 4:
		CloseWithResult(0);
		break;
	default:
		break;
	}
}

template <class T>
class HsMenuItemListener : public paf::ui::EventListener {
public:
	typedef void (T::*Method)(int eventId, paf::ui::Handler *widget,
				  paf::ui::Event *event, int arg);

	HsMenuItemListener(T *target, Method method, int arg)
		: m_target(target), m_method(method), m_arg(arg)
	{
	}

	virtual int32_t Do(int32_t eventId, paf::ui::Handler *widget,
			   paf::ui::Event *event)
	{
		if (m_killed)
			return -1;
		if (m_target != NULL && m_method != NULL)
			(m_target->*m_method)(eventId, widget, event, m_arg);
		return 0;
	}

private:
	T *m_target;
	Method m_method;
	int m_arg;
};

/* Helper: add one menu icon button (0x8102b2f0) */
static void hsAddMenuButton(paf::ui::Widget *parent, const paf::IDParam &texId,
			    const paf::IDParam &labelId, paf::ui::EventListener *listener,
			    const paf::IDParam &badgeTexId)
{
	paf::IDParam tplId(
		(labelId.GetIDHash() == HS_MSG_ONLINE_STORAGE ||
		 labelId.GetIDHash() == HS_MSG_PS3 ||
		 labelId.GetIDHash() == HS_MSG_NASNE ||
		 labelId.GetIDHash() == HS_MSG_PC)
			? HS_TPL_MENU_BUTTON_HOST
			: HS_TPL_MENU_BUTTON);
	paf::Plugin::TemplateOpenParam param;
	if (hsTemplateOpen(parent, tplId, param) < 0)
		return;
	paf::ui::Widget *item = parent->FindChild(paf::IDParam(HS_ID_MENU_ITEM), 0);
	item->SetName(labelId);
	paf::ui::Widget *icon = item->FindChild(paf::IDParam(HS_ID_MENU_ICON), 0);
	paf::ui::Widget *name = item->FindChild(paf::IDParam(HS_ID_MENU_NAME), 0);
	paf::ui::Widget *btn = item->FindChild(paf::IDParam(HS_ID_MENU_BUTTON), 0);
	paf::intrusive_ptr<paf::graph::Surface> tex = hsGetTexture(texId);
	icon->SetTexture(tex);
	if (labelId.GetIDHash() == HS_MSG_ONLINE_STORAGE &&
	    paf::Framework::Instance()->GetLocale() == 19) {
		scePafWidgetSetFontSize(name, 15.0f, paf::graph::TextStyleAttribute_Point, 0, 0);
	}
	const wchar_t *str = hsGetString(labelId);
	paf::wstring text;
	if (str != NULL)
		text.assign(str, sce_paf_wcslen(str));
	name->SetString(text);
	btn->AddEventListener(0x10000008, listener, false);
	if (badgeTexId.GetIDHash() != 0) {
		paf::Plugin::TemplateOpenParam badgeParam;
		if (hsTemplateOpen(icon, paf::IDParam(HS_TPL_MENU_BADGE), badgeParam) < 0)
			return;
		paf::ui::Widget *badgeIcon = icon->FindChild(paf::IDParam(HS_ID_MENU_BADGE_ICON), 0);
		paf::intrusive_ptr<paf::graph::Surface> badgeTex = hsGetTexture(badgeTexId);
		badgeIcon->SetTexture(badgeTex);
	}
}

/* ---- 1. Main Host Select Menu (0x8102673c) ---- */

class HsHostSelectMenuPage : public HostSelectPageBase {
public:
	HsHostSelectMenuPage() : HostSelectPageBase(paf::IDParam(HS_PAGE_HOST_MENU)) {}

	void OnItemClicked(int eventId, paf::ui::Handler *widget,
			   paf::ui::Event *event, int hostType)
	{
		(void)eventId;
		(void)widget;
		(void)event;
		if (g_hsContext != NULL)
			g_hsContext->SetHostType(hostType);
		int result = 0;
		switch (g_hsContext->m_hostType) {
		case 0: result = 5; break;
		case 1: result = 3; break;
		case 2: result = 4; break;
		default: result = 0; break;
		}
		Finish(result);
	}

	virtual void OnSetup()
	{
		if (g_hsContext != NULL)
			g_hsContext->Reset();
		ApplyHeader(m_header, NULL, NULL, NULL, NULL, false, false,
			new HsPageCallback<HsHostSelectMenuPage>(this, &HsHostSelectMenuPage::OnHeaderButton));

		paf::ui::Widget *menu = m_scene->FindChild(paf::IDParam(HS_ID_MENU_BASE), 0);
		if (!hsIsKoreaRegion())
			hsAddMenuButton(menu, paf::IDParam(HS_TEX_PS3), paf::IDParam(HS_MSG_PS3),
					new HsMenuItemListener<HsHostSelectMenuPage>(
						this, &HsHostSelectMenuPage::OnItemClicked, 3),
					paf::IDParam(0u));
		hsAddMenuButton(menu, paf::IDParam(HS_TEX_PC), paf::IDParam(HS_MSG_PC),
				new HsMenuItemListener<HsHostSelectMenuPage>(
					this, &HsHostSelectMenuPage::OnItemClicked, 1),
				paf::IDParam(0u));
		if (!hsIsHostConnectMode())
			hsAddMenuButton(menu, paf::IDParam(HS_TEX_ONLINE_STORAGE),
					paf::IDParam(HS_MSG_ONLINE_STORAGE),
					new HsMenuItemListener<HsHostSelectMenuPage>(
						this, &HsHostSelectMenuPage::OnItemClicked, 4),
					paf::IDParam(0xFF6EB188u));
		if (hsIsJapanRegion())
			hsAddMenuButton(menu, paf::IDParam(HS_TEX_NASNE), paf::IDParam(HS_MSG_NASNE),
					new HsMenuItemListener<HsHostSelectMenuPage>(
						this, &HsHostSelectMenuPage::OnItemClicked, 2),
					paf::IDParam(0u));
	}

	virtual void OnOpen()
	{
		HostSelectPageBase::OnOpen();
		m_header.SetButtonKeycode(0, 0x20);
	}

	virtual void CloseWithResult(int result)
	{
		m_header.SetButtonKeycode(0, 0);
		HostSelectPageBase::CloseWithResult(result);
	}

	virtual void UpdateTransition()
	{
		if (m_result == 3 || m_result == 5)
			g_hsTransitionAnim = 2;
		else
			HostSelectPageBase::UpdateTransition();
	}

	HsHeaderListener m_header;
};

/* ---- 2. Connect Mode Menu (0x810261dc) ---- */

class HsConnectModeMenuPage : public HostSelectPageBase {
public:
	HsConnectModeMenuPage() : HostSelectPageBase(paf::IDParam(HS_PAGE_CONNECT_MODE_MENU)) {}

	void OnModeClicked(int eventId, paf::ui::Handler *widget,
			   paf::ui::Event *event, int mode)
	{
		(void)eventId;
		(void)widget;
		(void)event;
		if (g_hsContext != NULL)
			g_hsContext->m_connectionType = mode;
		Finish(mode == 1 ? 3 : 0);
	}

	virtual void OnSetup()
	{
		if (g_hsContext != NULL)
			g_hsContext->m_connectionType = -1;
		ApplyHeader(m_header, NULL, NULL, NULL, NULL, true, false,
			new HsPageCallback<HsConnectModeMenuPage>(this, &HsConnectModeMenuPage::OnHeaderButton));

		paf::ui::Widget *menu = m_scene->FindChild(paf::IDParam(HS_ID_MENU_BASE), 0);
		hsAddMenuButton(menu, paf::IDParam(HS_TEX_USB), paf::IDParam(HS_MSG_USB_CABLE),
				new HsMenuItemListener<HsConnectModeMenuPage>(
					this, &HsConnectModeMenuPage::OnModeClicked, 1),
				paf::IDParam(0u));
		hsAddMenuButton(menu, paf::IDParam(HS_TEX_WIFI), paf::IDParam(HS_MSG_WIFI),
				new HsMenuItemListener<HsConnectModeMenuPage>(
					this, &HsConnectModeMenuPage::OnModeClicked, 2),
				paf::IDParam(0u));
	}
	virtual void UpdateTransition()
	{
		if (m_result == 3)
			g_hsTransitionAnim = 2;
		else
			HostSelectPageBase::UpdateTransition();
	}

	HsHeaderListener m_header;
};

/* ---- 3. Registered Host List (0x81024fa4) ---- */

class HsRegisteredItemFactory : public HsItemFactoryBase {
public:
	HsRegisteredItemFactory(HsWidgetCallback *setupCb, HostSelectCallback *selectCb)
		: HsItemFactoryBase(setupCb, selectCb)
	{
	}

	virtual paf::ui::ListItem *Create(
		paf::ui::listview::ItemFactory::CreateParam &param);
	paf::ui::ListItem *CreateDeviceItem(
		paf::ui::listview::ItemFactory::CreateParam &param);
	paf::ui::ListItem *CreateHeaderItem(
		paf::ui::listview::ItemFactory::CreateParam &param);
};

class HsRegisteredListPage : public HostSelectPageBase {
public:
	HsRegisteredListPage()
		: HostSelectPageBase(paf::IDParam(HS_PAGE_REGISTERED_LIST)),
		  m_listWidget(NULL), m_listSource(NULL), m_scanning(false), m_pendingResult(0x7FFFFFFF)
	{
	}

	virtual void Exit();
	virtual void CloseWithResult(int result);
	virtual void OnSetup();

	void SetupListWidget(paf::ui::ListView *listWidget, HostListBase *listSource);
	void SetupItemWidget(paf::ui::Widget *widget, int index, int param);
	void OnRefreshTimer(paf::ui::EventListener *listener, int eventType,
			    paf::ui::Handler *handler, paf::ui::Event *event, int arg);
	void OnListItemClicked(int result, int param);
	void OnScanDone(int result, int param);
	void OnRefreshDone(int result, int param);
	void OnStopDiscoveryDone(int result, int param);
	void OnOptionSelected(int result, int param);
	void MaxDevicesClosed(int result, int param);
	void OnErrorClosed(int param);

	virtual void UpdateTransition()
	{
		if (m_result == 0)
			g_hsTransitionAnim = 2;
		else
			HostSelectPageBase::UpdateTransition();
	}

	virtual void OnHeaderButton(int buttonId, int)
	{
		if (buttonId == 2) {
			paf::vector<PopupListItemData> items;
			items.resize(1, PopupListItemData());
			const wchar_t *label = hsGetString(paf::IDParam(HS_MSG_DELETE));
			paf::wstring ws;
			if (label != NULL)
				ws.assign(label, sce_paf_wcslen(label));
			items[0].label = ws;
			items[0].disabled = false;
			items[0].hasSubMenu = false;
			items[0].userValue = 0;
			hsPopupOpen(items,
				    new HsOptionCallback<HsRegisteredListPage>(
					    this, &HsRegisteredListPage::OnOptionSelected));
		} else {
			HostSelectPageBase::OnHeaderButton(buttonId);
		}
	}

	HsHeaderListener m_header;
	paf::ui::ListView *m_listWidget;
	HostListBase *m_listSource;
	bool m_scanning;
	int m_pendingResult;
};

void HsRegisteredListPage::Exit()
{
	if (m_scanning) {
		m_scanning = false;
		hsBusyDialogOpen(2, hsGetString(paf::IDParam(HS_MSG_WAIT)), NULL);
		HsPageJobCallback<HsRegisteredListPage> *cb =
			new HsPageJobCallback<HsRegisteredListPage>(
				this, &HsRegisteredListPage::OnStopDiscoveryDone, 0);
		hsLaunchJob(new HsScanHostsJob(cb));
	} else {
		HostSelectPageBase::Exit();
	}
}

void HsRegisteredListPage::CloseWithResult(int result)
{
	m_scene->KillTimer(paf::ui::Handler::CB_TIMEOUT);
	if (hsHasActiveJob()) {
		m_pendingResult = result;
		hsBusyDialogOpen(2, hsGetString(paf::IDParam(HS_MSG_WAIT)), NULL);
		hsCancelActiveJob();
	} else {
		HostSelectPageBase::CloseWithResult(result);
	}
}

void HsRegisteredListPage::SetupListWidget(paf::ui::ListView *listWidget,
					    HostListBase *listSource)
{
	m_listWidget = listWidget;
	m_listSource = listSource;
	paf::math::v4 size = *m_listWidget->GetSize(0);
	paf::ui::listview::ItemFactory *factory =
		new HsRegisteredItemFactory(
			new HsItemSetupCallback<HsRegisteredListPage>(
				this, &HsRegisteredListPage::SetupItemWidget),
			new HsItemSelectCallback<HsRegisteredListPage>(
				this, &HsRegisteredListPage::OnListItemClicked));
	m_listWidget->SetItemFactory(factory);
	m_listWidget->BlockSync();
	m_listWidget->InsertSegment(0, 1);
	m_listWidget->SetCellSizeDefault(0,
		paf::math::v4(size.extract_x(), 70.0f, 0.0f, 0.0f));
	m_listWidget->InsertCell(0, 0, m_listSource->GetCount() + 1);
	m_listWidget->UnblockSync();
}

void HsRegisteredListPage::OnSetup()
{
	g_hsRegisteredList->Refresh();
	HostListBase *list = &g_hsRegisteredList->m_list;
	int count = list->GetCount();
	HsHeaderConfig cfg = {};
	cfg.title = hsGetString(paf::IDParam(hsGetHostTitleId(g_hsContext)));
	cfg.showBack = true;
	cfg.showOption = count > 0;
	cfg.callback = new HsPageCallback<HsRegisteredListPage>(
		this, &HsRegisteredListPage::OnHeaderButton);
	m_header.Apply(&cfg);

	paf::ui::ListView *listWidget = static_cast<paf::ui::ListView *>(
		m_scene->FindChild(paf::IDParam(HS_ID_LIST), 0));
	SetupListWidget(listWidget, list);
	paf::ui::Widget *button = m_header.GetButton(1);
	listWidget->SetFocusDirectionWidget(2, button);
	if (count > 0) {
		hsBusyDialogOpen(0, hsGetString(paf::IDParam(HS_MSG_WAIT)), NULL);
		m_scanning = true;
		HsPageJobCallback<HsRegisteredListPage> *cb =
			new HsPageJobCallback<HsRegisteredListPage>(
				this, &HsRegisteredListPage::OnScanDone, 0);
		hsLaunchJob(new HsStopDiscoveryJob(cb));
	}
}

void HsRegisteredListPage::SetupItemWidget(paf::ui::Widget *widget, int index,
					     int param)
{
	(void)param;
	widget->SetString(m_listSource->GetDisplayName(index));

	SceUInt32 textureId = m_listSource->GetIconHash(index);
	widget->SetTexture(hsGetTexture(paf::IDParam(textureId)));
	if (g_hsContext->m_hostType != HS_HOST_NASNE) {
		HostDeviceEntry *entry = m_listSource->GetEntry(index);
		if (entry->isOnline != 0)
			static_cast<paf::ui::ButtonBase *>(widget)->Enable(false);
		else
			static_cast<paf::ui::ButtonBase *>(widget)->Disable(false);
	}
}

void HsRegisteredListPage::OnRefreshTimer(paf::ui::EventListener *listener,
					  int eventType,
					  paf::ui::Handler *handler,
					  paf::ui::Event *event, int arg)
{
	(void)listener;
	(void)eventType;
	(void)handler;
	(void)event;
	HsPageJobCallback<HsRegisteredListPage> *cb =
		new HsPageJobCallback<HsRegisteredListPage>(
			this, &HsRegisteredListPage::OnRefreshDone, arg);
	hsLaunchJob(new HsRefreshOnlineHostsJob(cb));
}

void HsRegisteredListPage::OnListItemClicked(int result, int)
{
	if (result >= 0) {
		m_listSource->SetSelectedIndex(result);
		CloseWithResult(0);
	} else if (g_hsRegisteredList->IsFull()) {
		hsBusyDialogOpen(5, hsGetString(paf::IDParam(0x362E6447u)),
			new HsDialogCallback<HsRegisteredListPage>(
				this, &HsRegisteredListPage::MaxDevicesClosed));
	} else {
		CloseWithResult(3);
	}
}

void HsRegisteredListPage::OnScanDone(int result, int param)
{
	(void)result;
	(void)param;
	if (m_pendingResult != 0x7FFFFFFF) {
		CloseWithResult(m_pendingResult);
		return;
	}
	m_scene->SetTimerListener(0x1000000, 1000.0f,
		new HsPageEventListener<HsRegisteredListPage>(
			this, &HsRegisteredListPage::OnRefreshTimer, 1));
}

void HsRegisteredListPage::OnRefreshDone(int result, int param)
{
	if (m_pendingResult != 0x7FFFFFFF) {
		CloseWithResult(m_pendingResult);
		return;
	}
	if (result < 0) {
		hsErrorDialogOpen(result,
			new HsErrorCallback<HsRegisteredListPage>(
				this, &HsRegisteredListPage::OnErrorClosed, 0));
		return;
	}
	if (param != 0)
		hsBusyDialogClose(-2);
	m_listWidget->BlockSync();
	int cellNum = m_listWidget->GetCellNum(0);
	for (int i = 1; i < cellNum; ++i) {
		paf::ui::ListItem *item = m_listWidget->GetListItem(0, i);
		if (item != NULL) {
			paf::ui::Widget *child = item->GetChild(0);
			SetupItemWidget(child, i - 1, 0);
		}
	}
	m_listWidget->UnblockSync();
	m_scene->SetTimerListener(0x1000000, 3000.0f,
		new HsPageEventListener<HsRegisteredListPage>(
			this, &HsRegisteredListPage::OnRefreshTimer, 0));
}

void HsRegisteredListPage::OnStopDiscoveryDone(int result, int param)
{
	(void)result;
	(void)param;
	Exit();
}

void HsRegisteredListPage::OnOptionSelected(int result, int)
{
	if (result == 0)
		CloseWithResult(4);
}

void HsRegisteredListPage::MaxDevicesClosed(int result, int)
{
	if (result == 0)
		CloseWithResult(4);
}

void HsRegisteredListPage::OnErrorClosed(int param)
{
	(void)param;
	CloseWithResult(2);
}

/* ---- 4. Unregistered / Register Host List (0x81022a24) ---- */

HsItemFactoryBase::HsItemFactoryBase(HsWidgetCallback *setupCb,
				     HostSelectCallback *selectCb)
	: m_setupCb(setupCb), m_selectCb(selectCb)
{
}

HsItemFactoryBase::~HsItemFactoryBase()
{
	delete m_setupCb;
	delete m_selectCb;
}

void HsItemFactoryBase::OnItemButtonEvent(paf::ui::EventListener *listener,
					  int eventType,
					  paf::ui::Handler *handler,
					  paf::ui::Event *event, int cell)
{
	(void)listener;
	(void)eventType;
	(void)handler;
	(void)event;
	if (m_selectCb != NULL)
		m_selectCb->Invoke(cell);
}

class HsDeleteListFactory : public HsItemFactoryBase {
public:
	HsDeleteListFactory(HsWidgetCallback *setupCb, HostSelectCallback *selectCb)
		: HsItemFactoryBase(setupCb, selectCb)
	{
	}

	virtual paf::ui::ListItem *Create(
		paf::ui::listview::ItemFactory::CreateParam &param);

	void OnItemButtonEvent(paf::ui::EventListener *listener, int eventType,
			       paf::ui::Handler *handler, paf::ui::Event *event,
			       int cell);
};

paf::ui::ListItem *HsDeleteListFactory::Create(
	paf::ui::listview::ItemFactory::CreateParam &param)
{
	if (hsTemplateOpen(param.m_parent, paf::IDParam(0x155E4426u),
			   paf::Plugin::TemplateOpenParam()) < 0)
		return NULL;

	paf::ui::Widget *listItem =
		param.m_parent->FindChild(paf::IDParam(0x63678FEEu), 0);
	paf::ui::Widget *listButton =
		param.m_parent->FindChild(paf::IDParam(0x68EF628Au), 0);
	paf::ui::Widget *listCheckbox =
		param.m_parent->FindChild(paf::IDParam(0xB9803DB3u), 0);
	listItem->SetName((const char *)NULL);
	listButton->SetName((const char *)NULL);
	listCheckbox->SetName((const char *)NULL);

	int cell = param.m_cell;
	HsPageEventListener<HsDeleteListFactory> *listener =
		new HsPageEventListener<HsDeleteListFactory>(
			this, &HsDeleteListFactory::OnItemButtonEvent, cell);
	listButton->AddEventListener(0x10000008, listener, false);
	listener = new HsPageEventListener<HsDeleteListFactory>(
		this, &HsItemFactoryBase::OnItemButtonEvent, cell);
	listCheckbox->AddEventListener(0x10000008, listener, false);
	listCheckbox->EnableFocusEvent(false);
	if (m_setupCb != NULL)
		m_setupCb->Invoke(listButton, cell);
	return static_cast<paf::ui::ListItem *>(listItem);
}

void HsDeleteListFactory::OnItemButtonEvent(
	paf::ui::EventListener *listener, int eventType,
	paf::ui::Handler *handler, paf::ui::Event *event, int cell)
{
	(void)listener;
	(void)eventType;
	(void)event;
	paf::ui::Widget *checkBox =
		static_cast<paf::ui::Widget *>(handler)->GetChild(0);
	hsPlayCommonSE(static_cast<paf::ui::CheckBox *>(checkBox)->IsChecked()
			       ? 1 : 0, 1.0f);
	if (m_selectCb != NULL)
		m_selectCb->Invoke(cell);
}

paf::ui::ListItem *HsRegisteredItemFactory::Create(
	paf::ui::listview::ItemFactory::CreateParam &param)
{
	if (param.m_cell != 0)
		return CreateDeviceItem(param);
	return CreateHeaderItem(param);
}

paf::ui::ListItem *HsRegisteredItemFactory::CreateDeviceItem(
	paf::ui::listview::ItemFactory::CreateParam &param)
{
	if (hsTemplateOpen(param.m_parent, paf::IDParam(HS_TPL_HOST_ITEM),
			   paf::Plugin::TemplateOpenParam()) < 0)
		return NULL;

	paf::ui::Widget *listItem =
		param.m_parent->FindChild(paf::IDParam(0x63678FEEu), 0);
	paf::ui::Widget *listButton =
		param.m_parent->FindChild(paf::IDParam(0x68EF628Au), 0);
	listItem->SetName((const char *)NULL);
	listButton->SetName((const char *)NULL);

	int cell = param.m_cell - 1;
	HsPageEventListener<HsRegisteredItemFactory> *listener =
		new HsPageEventListener<HsRegisteredItemFactory>(
			this, &HsItemFactoryBase::OnItemButtonEvent, cell);
	listButton->AddEventListener(0x10000008, listener, false);
	if (m_setupCb != NULL)
		m_setupCb->Invoke(listButton, cell);
	return static_cast<paf::ui::ListItem *>(listItem);
}

paf::ui::ListItem *HsRegisteredItemFactory::CreateHeaderItem(
	paf::ui::listview::ItemFactory::CreateParam &param)
{
	if (hsTemplateOpen(param.m_parent, paf::IDParam(0xCB96C383u),
			   paf::Plugin::TemplateOpenParam()) < 0)
		return NULL;

	paf::ui::Widget *listItem =
		param.m_parent->FindChild(paf::IDParam(0x63678FEEu), 0);
	paf::ui::Widget *listCaption =
		param.m_parent->FindChild(paf::IDParam(0x3289B781u), 0);
	paf::ui::Widget *listButton =
		param.m_parent->FindChild(paf::IDParam(0x68EF628Au), 0);
	listItem->SetName((const char *)NULL);
	listCaption->SetName((const char *)NULL);
	listButton->SetName((const char *)NULL);

	listCaption->SetString(hsGetString(paf::IDParam(0x77A896E7u)));
	listButton->SetString(hsGetString(paf::IDParam(HS_MSG_REGISTER_DEVICE)));

	HsPageEventListener<HsRegisteredItemFactory> *listener =
		new HsPageEventListener<HsRegisteredItemFactory>(
			this, &HsItemFactoryBase::OnItemButtonEvent, -1);
	listButton->AddEventListener(0x10000008, listener, false);
	return static_cast<paf::ui::ListItem *>(listItem);
}

class HsUnregisteredItemFactory : public HsItemFactoryBase {
public:
	HsUnregisteredItemFactory(HsWidgetCallback *setupCb,
				  HostSelectCallback *selectCb)
		: HsItemFactoryBase(setupCb, selectCb)
	{
	}

	virtual paf::ui::ListItem *Create(
		paf::ui::listview::ItemFactory::CreateParam &param);
};

paf::ui::ListItem *HsUnregisteredItemFactory::Create(
	paf::ui::listview::ItemFactory::CreateParam &param)
{
	if (hsTemplateOpen(param.m_parent, paf::IDParam(0x6F902D7Du),
			   paf::Plugin::TemplateOpenParam()) < 0)
		return NULL;

	paf::ui::Widget *listItem =
		param.m_parent->FindChild(paf::IDParam(0x63678FEEu), 0);
	paf::ui::Widget *listButton =
		param.m_parent->FindChild(paf::IDParam(0x68EF628Au), 0);
	listItem->SetName((const char *)NULL);
	listButton->SetName((const char *)NULL);

	int cell = param.m_cell;
	HsPageEventListener<HsItemFactoryBase> *listener =
		new HsPageEventListener<HsItemFactoryBase>(
			this, &HsItemFactoryBase::OnItemButtonEvent, cell);
	listButton->AddEventListener(0x10000008, listener, false);
	if (m_setupCb != NULL)
		m_setupCb->Invoke(listButton, cell);
	return static_cast<paf::ui::ListItem *>(listItem);
}

class HsUnregisteredListPage : public HostSelectPageBase {
public:
	HsUnregisteredListPage()
		: HostSelectPageBase(paf::IDParam(HS_PAGE_UNREGISTERED_LIST)),
		  m_listWidget(NULL), m_listSource(NULL), m_scanning(false), m_pendingResult(0x7FFFFFFF)
	{
	}

	virtual void Exit();
	virtual void CloseWithResult(int result);
	virtual void OnSetup();

	void SetupListWidget();
	void SetupItemWidget(paf::ui::Widget *widget, int index, int param);
	void UpdateList();
	void OnScanTimer(paf::ui::EventListener *listener, int eventType,
			 paf::ui::Handler *handler, paf::ui::Event *event, int arg);
	void OnListItemClicked(int index, int param);
	void OnScanDone(int result, int param);
	void OnScanJobDone(int result, int param);
	void ShowUpdateRequired();
	void OnRegisterHostDone(int result, int param);
	void OnRegisterPs3Done(int result, int param);
	void OnStopDiscoveryDone(int result, int param);
	void UpdateJobDone(int result, int param);
	void MaxDevicesClosed(int result, int param);
	void OnErrorClosed(int param);

	HsHeaderListener m_header;
	paf::ui::ListView *m_listWidget;
	HostListBase *m_listSource;
	bool m_scanning;
	int m_pendingResult;
};

void HsUnregisteredListPage::OnSetup()
{
	m_listSource = &g_hsUnregisteredList->m_list;
	m_listSource->Clear();
	const wchar_t *title = hsGetString(paf::IDParam(HS_MSG_REGISTER_DEVICE));
	const wchar_t *footerBack = hsGetString(paf::IDParam(HS_MSG_BACK));
	ApplyHeader(m_header, title, footerBack, NULL, NULL, false, false,
		    new HsPageCallback<HsUnregisteredListPage>(
			    this, &HsUnregisteredListPage::OnHeaderButton));

	m_listWidget = static_cast<paf::ui::ListView *>(
		m_scene->FindChild(paf::IDParam(HS_ID_LIST), 0));
	SetupListWidget();
	hsBusyDialogOpen(0, hsGetString(paf::IDParam(HS_MSG_WAIT)), NULL);
	m_scanning = true;
	hsLaunchJob(new HsStopDiscoveryJob(
		new HsPageJobCallback<HsUnregisteredListPage>(
			this, &HsUnregisteredListPage::OnScanDone)));
}

void HsUnregisteredListPage::Exit()
{
	if (m_scanning) {
		m_scanning = false;
		hsBusyDialogOpen(2, hsGetString(paf::IDParam(HS_MSG_WAIT)), NULL);
		HsPageJobCallback<HsUnregisteredListPage> *cb =
			new HsPageJobCallback<HsUnregisteredListPage>(
				this, &HsUnregisteredListPage::OnStopDiscoveryDone);
		hsLaunchJob(new HsScanHostsJob(cb));
	} else {
		if (m_result == 4) {
			HostRegisteredList *list = g_hsRegisteredList;
			list->Refresh();
			HostDeviceEntry *entry =
				m_listSource->GetEntry(m_listSource->m_selectedIndex);
			list->Select(entry);
		}
		HostSelectPageBase::Exit();
	}
}

void HsUnregisteredListPage::CloseWithResult(int result)
{
	m_scene->KillTimer(paf::ui::Handler::CB_TIMEOUT);
	if (hsHasActiveJob()) {
		m_pendingResult = result;
		hsBusyDialogOpen(2, hsGetString(paf::IDParam(HS_MSG_WAIT)), NULL);
		hsCancelActiveJob();
	} else {
		HostSelectPageBase::CloseWithResult(result);
	}
}

void HsUnregisteredListPage::SetupListWidget()
{
	paf::math::v4 size = *m_listWidget->GetSize(0);
	paf::ui::listview::ItemFactory *factory =
		new HsUnregisteredItemFactory(
			new HsItemSetupCallback<HsUnregisteredListPage>(
				this, &HsUnregisteredListPage::SetupItemWidget),
			new HsItemSelectCallback<HsUnregisteredListPage>(
				this, &HsUnregisteredListPage::OnListItemClicked));
	m_listWidget->SetItemFactory(factory);
	m_listWidget->BlockSync();
	m_listWidget->InsertSegment(0, 1);
	m_listWidget->SetCellSizeDefault(0,
		paf::math::v4(size.extract_x(), 70.0f, 0.0f, 0.0f));
	m_listWidget->InsertCell(0, 0, m_listSource->GetCount() + 1);
	m_listWidget->UnblockSync();
}

void HsUnregisteredListPage::SetupItemWidget(paf::ui::Widget *widget, int index,
					     int param)
{
	(void)param;
	if (index == m_listSource->GetCount()) {
		widget->SetString(hsGetString(paf::IDParam(0x8F040C1Cu)));
	} else {
		widget->SetString(m_listSource->GetDisplayName(index));
		widget->SetTexture(hsGetTexture(
			paf::IDParam(m_listSource->GetIconHash(index))));
	}
}

void HsUnregisteredListPage::UpdateList()
{
	m_listWidget->BlockSync();
	int count = m_listSource->GetCount() + 1;
	int cellNum = m_listWidget->GetCellNum(0);
	if (cellNum < count) {
		m_listWidget->InsertCell(0, cellNum, count - cellNum);
	} else if (cellNum > count) {
		m_listWidget->DeleteCell(0, count, cellNum - count);
	}
	for (int i = 0; i < count; ++i) {
		paf::ui::ListItem *item = m_listWidget->GetListItem(0, i);
		if (item != NULL) {
			paf::ui::Widget *child = item->GetChild(0);
			SetupItemWidget(child, i, 0);
		}
	}
	m_listWidget->UnblockSync();
}

void HsUnregisteredListPage::OnScanTimer(paf::ui::EventListener *listener,
					 int eventType,
					 paf::ui::Handler *handler,
					 paf::ui::Event *event, int arg)
{
	(void)listener;
	(void)eventType;
	(void)handler;
	(void)event;
	HsPageJobCallback<HsUnregisteredListPage> *cb =
		new HsPageJobCallback<HsUnregisteredListPage>(
			this, &HsUnregisteredListPage::OnScanJobDone, arg);
	hsLaunchJob(new HsScanUnregisteredHostsJob(cb));
}

void HsUnregisteredListPage::OnScanDone(int result, int param)
{
	(void)result;
	(void)param;
	if (m_pendingResult != 0x7FFFFFFF) {
		CloseWithResult(m_pendingResult);
		return;
	}
	m_scene->SetTimerListener(0x1000000, 1000.0f,
		new HsPageEventListener<HsUnregisteredListPage>(
			this, &HsUnregisteredListPage::OnScanTimer, 1));
}

void HsUnregisteredListPage::OnScanJobDone(int result, int param)
{
	if (m_pendingResult != 0x7FFFFFFF) {
		CloseWithResult(m_pendingResult);
		return;
	}
	if (result < 0) {
		hsErrorDialogOpen(result,
			new HsErrorCallback<HsUnregisteredListPage>(
				this, &HsUnregisteredListPage::OnErrorClosed, 0));
	} else {
		if (param != 0)
			hsBusyDialogClose(-2);
		UpdateList();
		m_scene->SetTimerListener(0x1000000, 3000.0f,
			new HsPageEventListener<HsUnregisteredListPage>(
				this, &HsUnregisteredListPage::OnScanTimer, 0));
	}
}

void HsUnregisteredListPage::OnErrorClosed(int param)
{
	(void)param;
	CloseWithResult(6);
}

void HsUnregisteredListPage::OnListItemClicked(int index, int)
{
	if (hsHasActiveJob())
		return;
	if (index == m_listSource->GetCount()) {
		CloseWithResult(3);
		return;
	}
	m_listSource->SetSelectedIndex(index);
	m_scene->KillTimer(0x1000000);
	hsBusyDialogOpen(2, hsGetString(paf::IDParam(HS_MSG_WAIT)), NULL);
	if (g_hsContext->m_hostType == 2) {
		HostDeviceEntry *entry =
			m_listSource->GetEntry(m_listSource->m_selectedIndex);
		HsPageJobCallback<HsUnregisteredListPage> *cb =
			new HsPageJobCallback<HsUnregisteredListPage>(
				this, &HsUnregisteredListPage::OnRegisterPs3Done);
		hsLaunchJob(new HsRegisterPs3Job(entry, cb));
	} else {
		HostDeviceEntry *entry =
			m_listSource->GetEntry(m_listSource->m_selectedIndex);
		HsPageJobCallback<HsUnregisteredListPage> *cb =
			new HsPageJobCallback<HsUnregisteredListPage>(
				this, &HsUnregisteredListPage::OnRegisterHostDone);
		hsLaunchJob(new HsRegisterHostJob(entry, cb));
	}
}

void HsUnregisteredListPage::ShowUpdateRequired()
{
	hsLoadPluginAsync(
		new HsPageJobCallback<HsUnregisteredListPage>(
			this, &HsUnregisteredListPage::UpdateJobDone),
		new HsSysupchkSetupCallback(),
		NULL);
}

void HsUnregisteredListPage::UpdateJobDone(int result, int param)
{
	(void)param;
	if (m_pendingResult != 0x7FFFFFFF) {
		CloseWithResult(m_pendingResult);
		return;
	}
	m_scene->SetTimerListener(0x1000000, 3000.0f,
		new HsPageEventListener<HsUnregisteredListPage>(
			this, &HsUnregisteredListPage::OnScanTimer, 0));
	if (result < 0) {
		hsErrorDialogOpen(result, NULL);
	} else if ((result & 0xF) == 2) {
		hsErrorDialogOpen(HS_ERROR_UPDATE_REQUIRED_VITA, NULL);
	}
}

void HsUnregisteredListPage::OnRegisterHostDone(int result, int param)
{
	(void)param;
	if (m_pendingResult != 0x7FFFFFFF) {
		CloseWithResult(m_pendingResult);
		return;
	}
	if (result >= 0) {
		hsBusyDialogClose(-2);
		CloseWithResult(0);
		return;
	}
	m_listSource->SetSelectedIndex(-1);
	if (result == HS_ERROR_UPDATE_REQUIRED_VITA) {
		hsBusyDialogClose(-2);
		ShowUpdateRequired();
	} else if (result == HS_ERROR_MAX_DEVICES) {
		hsBusyDialogOpen(5, hsGetString(paf::IDParam(0x362E6447u)),
			new HsDialogCallback<HsUnregisteredListPage>(
				this, &HsUnregisteredListPage::MaxDevicesClosed));
	} else {
		m_scene->SetTimerListener(0x1000000, 3000.0f,
			new HsPageEventListener<HsUnregisteredListPage>(
				this, &HsUnregisteredListPage::OnScanTimer, 0));
		hsErrorDialogOpen(result, NULL);
	}
}

void HsUnregisteredListPage::OnRegisterPs3Done(int result, int param)
{
	(void)param;
	if (m_pendingResult != 0x7FFFFFFF) {
		CloseWithResult(m_pendingResult);
		return;
	}
	if (result >= 0) {
		hsBusyDialogClose(-2);
		CloseWithResult(4);
		return;
	}
	m_listSource->SetSelectedIndex(-1);
	if (result == HS_ERROR_UPDATE_REQUIRED_VITA) {
		hsBusyDialogClose(-2);
		ShowUpdateRequired();
	} else if (result == HS_ERROR_MAX_DEVICES) {
		hsBusyDialogOpen(5, hsGetString(paf::IDParam(0x362E6447u)),
			new HsDialogCallback<HsUnregisteredListPage>(
				this, &HsUnregisteredListPage::MaxDevicesClosed));
	} else {
		m_scene->SetTimerListener(0x1000000, 3000.0f,
			new HsPageEventListener<HsUnregisteredListPage>(
				this, &HsUnregisteredListPage::OnScanTimer, 0));
		hsErrorDialogOpen(result, NULL);
	}
}

void HsUnregisteredListPage::OnStopDiscoveryDone(int result, int param)
{
	(void)result;
	(void)param;
	Exit();
}

void HsUnregisteredListPage::MaxDevicesClosed(int result, int)
{
	if (result == 0)
		CloseWithResult(5);
}

/* CMA URL guide page */
CmaUrlPage::CmaUrlPage()
	: HostSelectPageBase(paf::IDParam(HS_PAGE_CMA_URL)), m_header()
{
}

void CmaUrlPage::OnSetup()
{
	const wchar_t *title = hsGetString(paf::IDParam(HS_MSG_CONNECT_PC));
	const wchar_t *footerBack = hsGetString(paf::IDParam(HS_MSG_BACK));
	const wchar_t *footerBtn1 = hsGetString(paf::IDParam(HS_MSG_NEXT));
	ApplyHeader(m_header, title, footerBack, footerBtn1, NULL,
		false, false,
		new HsPageCallback<CmaUrlPage>(
			this, &CmaUrlPage::OnHeaderButton));

	m_scene->FindChild(paf::IDParam(HS_ID_URL), 0)->SetString(
		paf::wstring(L"http://cma.dl.playstation.net/cma/"));
}

/* ---- 5. Delete Registered Hosts List (0x81023fe0) ---- */

HsDeleteListPage::HsDeleteListPage()
	: HostSelectPageBase(paf::IDParam(HS_PAGE_UNREGISTERED_LIST)),
	  m_header(), m_listWidget(NULL), m_listSource(NULL),
	  m_allSelected(false), m_noneSelected(true)
{
}

void HsDeleteListPage::UpdateSelectAllButton(bool immediate)
{
	paf::IDParam id(m_allSelected ? HS_MSG_CLEAR_ALL : HS_MSG_SELECT_ALL);
	const wchar_t *str = hsGetString(id);
	m_header.SetButtonText(5, str);
	m_header.SetButtonEnabled(4, !m_noneSelected, immediate);
}

void HsDeleteListPage::SetupListWidget(paf::ui::ListView *listWidget,
				       HostListBase *listSource)
{
	m_listWidget = listWidget;
	m_listSource = listSource;
	paf::math::v4 size = *m_listWidget->GetSize(0);
	paf::ui::listview::ItemFactory *factory =
		new HsDeleteListFactory(
			new HsItemSetupCallback<HsDeleteListPage>(
				this, &HsDeleteListPage::SetupItemWidget),
			new HsItemSelectCallback<HsDeleteListPage>(
				this, &HsDeleteListPage::OnItemClicked));
	m_listWidget->SetItemFactory(factory);
	m_listWidget->BlockSync();
	m_listWidget->InsertSegment(0, 1);
	m_listWidget->SetCellSizeDefault(0,
		paf::math::v4(size.extract_x(), 70.0f, 0.0f, 0.0f));
	m_listWidget->InsertCell(0, 0, m_listSource->GetCount());
	m_listWidget->UnblockSync();
}

void HsDeleteListPage::OnSetup()
{
	const wchar_t *title = hsGetString(paf::IDParam(HS_MSG_DELETE));
	const wchar_t *footerBack = hsGetString(paf::IDParam(HS_MSG_CANCEL));
	const wchar_t *footerBtn1 = hsGetString(paf::IDParam(HS_MSG_DELETE));
	const wchar_t *footerBtn2 = hsGetString(paf::IDParam(HS_MSG_SELECT_ALL));
	ApplyHeader(m_header, title, footerBack, footerBtn1, footerBtn2,
		false, false,
		new HsPageCallback<HsDeleteListPage>(
			this, &HsDeleteListPage::OnHeaderButton));
	SetupListWidget(
		static_cast<paf::ui::ListView *>(
			m_scene->FindChild(paf::IDParam(HS_ID_LIST), 0)),
		&g_hsDeleteList->m_list);
	m_allSelected = true;
	m_noneSelected = true;
	for (int i = 0; i < m_listSource->GetCount(); ++i) {
		HostDeviceEntry *entry = m_listSource->GetEntry(i);
		if (entry->isMarkedForDelete)
			m_noneSelected = false;
		else
			m_allSelected = false;
	}
	UpdateSelectAllButton(false);
}

void HsDeleteListPage::OnHeaderButton(int buttonId, int param)
{
	switch (buttonId) {
	case 4:
		hsBusyDialogOpen(4, hsGetString(paf::IDParam(0xACF92773u)),
			new HsDialogCallback<HsDeleteListPage>(
				this, &HsDeleteListPage::OnDeleteConfirm));
		break;
	case 5:
		for (int i = 0; i < m_listSource->GetCount(); ++i) {
			HostDeviceEntry *entry = m_listSource->GetEntry(i);
			entry->isMarkedForDelete = !m_allSelected;
			paf::ui::ListItem *item =
				m_listWidget->GetListItem(0, i);
			if (item != NULL) {
				paf::ui::Widget *child = item->GetChild(0);
				paf::ui::Widget *checkBox = child->GetChild(0);
				if (checkBox != NULL) {
					HostDeviceEntry *current =
						m_listSource->GetEntry(i);
					static_cast<paf::ui::CheckBox *>(
						checkBox)->SetCheck(
						current->isMarkedForDelete,
						-0.1f, false);
				}
			}
		}
		hsPlayCommonSE(m_allSelected != 0, 1.0f);
		m_allSelected = !m_allSelected;
		m_noneSelected = !m_allSelected;
		UpdateSelectAllButton(true);
		break;
	default:
		HostSelectPageBase::OnHeaderButton(buttonId, param);
		break;
	}
}

void HsDeleteListPage::SetupItemWidget(paf::ui::Widget *widget, int index,
				       int param)
{
	(void)param;
	paf::ui::Widget *checkBox = widget->GetChild(0);
	widget->SetString(m_listSource->GetDisplayName(index));
	widget->SetTexture(hsGetTexture(
		paf::IDParam(m_listSource->GetIconHash(index))));
	HostDeviceEntry *entry = m_listSource->GetEntry(index);
	static_cast<paf::ui::CheckBox *>(checkBox)->SetCheck(
		entry->isMarkedForDelete, -0.1f, false);
}

void HsDeleteListPage::OnItemClicked(int index, int param)
{
	(void)param;
	HostDeviceEntry *entry = m_listSource->GetEntry(index);
	entry->isMarkedForDelete = !entry->isMarkedForDelete;
	paf::ui::ListItem *item = m_listWidget->GetListItem(0, index);
	if (item != NULL) {
		paf::ui::Widget *child = item->GetChild(0);
		paf::ui::Widget *checkBox = child->GetChild(0);
		if (checkBox != NULL) {
			HostDeviceEntry *current =
				m_listSource->GetEntry(index);
			static_cast<paf::ui::CheckBox *>(checkBox)->SetCheck(
				current->isMarkedForDelete, -0.1f, false);
		}
	}
	m_allSelected = true;
	m_noneSelected = true;
	for (int i = 0; i < m_listSource->GetCount(); ++i) {
		HostDeviceEntry *entry = m_listSource->GetEntry(i);
		if (entry->isMarkedForDelete)
			m_noneSelected = false;
		else
			m_allSelected = false;
	}
	UpdateSelectAllButton(true);
}

void HsDeleteListPage::OnDeleteConfirm(int result, int param)
{
	(void)param;
	if (result == 0) {
		hsBusyDialogOpen(2, hsGetString(paf::IDParam(HS_MSG_WAIT)), NULL);
		HsPageJobCallback<HsDeleteListPage> *cb =
			new HsPageJobCallback<HsDeleteListPage>(
				this, &HsDeleteListPage::OnDeleted);
		hsLaunchJob(new HsUnregisterMarkedJob(cb));
	}
}

void HsDeleteListPage::OnDeleted(int result, int param)
{
	(void)param;
	if (result < 0) {
		paf::math::v4 size = *m_listWidget->GetSize(0);
		m_listWidget->BlockSync();
		m_listWidget->Clear();
		m_listWidget->InsertSegment(0, 1);
		m_listWidget->SetCellSizeDefault(0,
			paf::math::v4(size.extract_x(), 70.0f, 0.0f, 0.0f));
		m_listWidget->InsertCell(0, 0, m_listSource->GetCount());
		m_listWidget->UnblockSync();
		hsErrorDialogOpen(result, NULL);
	} else {
		hsBusyDialogClose(-2);
		CloseWithResult(0);
	}
}

/* ---- 6. PIN Input Page (0x81020fe8) ---- */

/* ---- 6b. Pin Input Page (0x81021324..0x81021b90) ---- */

HsPinInputPage::HsPinInputPage(int mode)
	: HostSelectPageBase(paf::IDParam(HS_PAGE_PIN_CODE)),
	  m_mode(mode),
	  m_header(),
	  m_ime(),
	  m_device(NULL),
	  m_retryCount(0),
	  m_registering(true)
{
}

void HsPinInputPage::Exit()
{
	if (m_registering) {
		m_registering = false;
		const wchar_t *msg = hsGetString(paf::IDParam(HS_MSG_WAIT));
		hsBusyDialogOpen(2, msg, NULL);
		hsLaunchJob(new HsStopRegisterJob(
			new HsPageJobCallback<HsPinInputPage>(
				this, &HsPinInputPage::OnRegisterStopped)));
	} else {
		if (m_mode == 0 && m_result == 0) {
			g_hsRegisteredList->Refresh();
			g_hsRegisteredList->Select(&m_device->m_entry);
		}
		HostSelectPageBase::Exit();
	}
}

void HsPinInputPage::OnSetup()
{
	m_device = g_hsSelectedDevice;
	HsHeaderConfig cfg = {};
	cfg.title = m_device->m_entry.displayName.c_str();
	cfg.footerBack = hsGetString(paf::IDParam(HS_MSG_CANCEL));
	cfg.footerBtn1 = hsGetString(paf::IDParam(HS_MSG_REGISTER));
	cfg.callback = new HsPageCallback<HsPinInputPage>(
		this, &HsPinInputPage::OnHeaderButton);
	m_header.Apply(&cfg);

	if (m_mode == 1) {
		paf::ui::Widget *msg = m_scene->FindChild(paf::IDParam(HS_ID_MSG), 0);
		msg->DestroyWidget();
	}

	paf::ui::Widget *imgBase = m_scene->FindChild(paf::IDParam(HS_ID_IMAGE_BASE), 0);
	hsSetConnectImages(imgBase, paf::IDParam(HS_TEX_VITA),
			   paf::IDParam(hsGetHostTextureId(g_hsContext)));

	paf::ui::TextBox *textBox = static_cast<paf::ui::TextBox *>(
		m_scene->FindChild(paf::IDParam(HS_ID_PIN_CODE), 0));
	HsTextCallback<HsPinInputPage> *cb = new HsTextCallback<HsPinInputPage>(
		this, &HsPinInputPage::OnTextChanged, 0);
	m_ime.Init(textBox, &m_device->m_pin, cb);
	m_header.SetButtonEnabled(4, m_device->IsPinComplete(), false);
	textBox->SetFocus(NULL);
}

void HsPinInputPage::UpdateTransition()
{
	if (m_mode == 1 && m_result == 0)
		g_hsTransitionAnim = 2;
	else
		HostSelectPageBase::UpdateTransition();
}

void HsPinInputPage::OnHeaderButton(int buttonId, int)
{
	if (buttonId == 4) {
		const wchar_t *msg = hsGetString(paf::IDParam(0x7D5EFE87u));
		hsBusyDialogOpen(2, msg, NULL);
		hsLaunchJob(new HsSubmitPinJob(
			new HsPageJobCallback<HsPinInputPage>(
				this, &HsPinInputPage::OnPinSubmitted)));
	} else {
		HostSelectPageBase::OnHeaderButton(buttonId);
	}
}

void HsPinInputPage::OnRegistered(int, int)
{
	m_registering = false;
	hsBusyDialogClose(-2);
	CloseWithResult(0);
}

void HsPinInputPage::OnPinSubmitted(int result, int)
{
	if (result < 0) {
		HostSelectErrorCallback *cb = NULL;
		if (result == HS_ERROR_REGISTER_WRONG_PIN && m_retryCount < 2) {
			result = HS_ERROR_WRONG_PIN;
			++m_retryCount;
		} else {
			int next = (result == HS_ERROR_AUTO_CONNECT_FAILED) ? 3 : 2;
			cb = new HsErrorCallback<HsPinInputPage>(
				this, &HsPinInputPage::OnErrorClosed, next);
		}
		hsErrorDialogOpen(result, cb);
	} else {
		hsLaunchJob(new HsRegisterHostJob(&m_device->m_entry,
			new HsPageJobCallback<HsPinInputPage>(
				this, &HsPinInputPage::OnRegistered)));
	}
}

void HsPinInputPage::OnErrorClosed(int result)
{
	CloseWithResult(result);
}

void HsPinInputPage::OnRegisterStopped(int, int)
{
	Exit();
}

void HsPinInputPage::OnTextChanged(const wchar_t *text, int)
{
	m_device->m_pin.SetText(text);
	m_ime.SyncFromField();
	m_header.SetButtonEnabled(4, m_device->IsPinComplete(), false);
}

/* ---- 7. Register Complete Page (0x81023d34) ---- */

class HsRegisterCompletePage : public HostSelectPageBase {
public:
	HsRegisterCompletePage() : HostSelectPageBase(paf::IDParam(HS_PAGE_COMPLETE)) {}

	virtual void OnSetup()
	{
		const wchar_t *title = NULL;
		if (g_hsRegisteredList != NULL) {
			HostDeviceEntry *entry = g_hsRegisteredList->m_list.GetEntry(
				g_hsRegisteredList->m_list.m_selectedIndex);
			if (entry != NULL)
				title = entry->displayName.c_str();
		}
		ApplyHeader(m_header, title, hsGetString(paf::IDParam(HS_MSG_NEXT)), NULL, NULL, true, false,
			new HsPageCallback<HsRegisterCompletePage>(this, &HsRegisterCompletePage::OnHeaderButton));

		paf::ui::Widget *msg = m_scene->FindChild(paf::IDParam(HS_ID_MSG), 0);
		if (msg != NULL) {
			const wchar_t *str = hsGetString(paf::IDParam(HS_MSG_REGISTERED_DONE));
			paf::wstring text;
			if (str != NULL)
				text.assign(str, sce_paf_wcslen(str));
			msg->SetString(text);
		}
	}

	virtual void UpdateTransition()
	{
		if (m_result == 0)
			g_hsTransitionAnim = 2;
		else
			HostSelectPageBase::UpdateTransition();
	}

	HsHeaderListener m_header;
};

/* ---- 8. Confirm Page (0x81020418) ---- */

class HsConfirmPage : public HostSelectPageBase {
public:
	HsConfirmPage() : HostSelectPageBase(paf::IDParam(HS_PAGE_CONFIRM)) {}

	void OnConfirmBtn(int, paf::ui::Handler *, paf::ui::Event *, int result)
	{
		CloseWithResult(result);
	}

	virtual void OnSetup()
	{
		ApplyHeader(m_header, hsGetString(paf::IDParam(HS_MSG_CONNECT_PC)),
			hsGetString(paf::IDParam(HS_MSG_BACK)), NULL, NULL, true, false,
			new HsPageCallback<HsConfirmPage>(this, &HsConfirmPage::OnHeaderButton));

		paf::ui::Widget *noBtn = m_scene->FindChild(paf::IDParam(HS_ID_NO_BUTTON), 0);
		if (noBtn != NULL)
			noBtn->AddEventListener(0x10000008,
				new HsMenuItemListener<HsConfirmPage>(this, &HsConfirmPage::OnConfirmBtn, 3), false);
		paf::ui::Widget *yesBtn = m_scene->FindChild(paf::IDParam(HS_ID_YES_BUTTON), 0);
		if (yesBtn != NULL)
			yesBtn->AddEventListener(0x10000008,
				new HsMenuItemListener<HsConfirmPage>(this, &HsConfirmPage::OnConfirmBtn, 0), false);
		paf::ui::Widget *imgBase = m_scene->FindChild(paf::IDParam(HS_ID_IMAGE_BASE), 0);
		if (imgBase != NULL)
			hsSetConnectImages(imgBase, paf::IDParam(HS_TEX_VITA), paf::IDParam(HS_TEX_PC));
	}

	HsHeaderListener m_header;
};

/* ---- 9..15. Concrete Guide Pages (matching Sony's 7 classes) ---- */

/* 0x8101ff38 */
class HsNasneUpdateGuidePage : public HostSelectPageBase {
public:
	HsNasneUpdateGuidePage() : HostSelectPageBase(paf::IDParam(HS_PAGE_NASNE_UPDATE_GUIDE)) {}

	virtual void OnSetup()
	{
		ApplyHeader(m_header, hsGetString(paf::IDParam(0x97CE5247u)), /* "msg_connect_nasne" */
			hsGetString(paf::IDParam(HS_MSG_BACK)),
			hsGetString(paf::IDParam(HS_MSG_OK)),
			NULL, true, false,
			new HsPageCallback<HsNasneUpdateGuidePage>(
				this, &HsNasneUpdateGuidePage::OnHeaderButton));
	}

	HsHeaderListener m_header;
};

/* 0x81020160 */
class HsPs3UpdateGuidePage : public HostSelectPageBase {
public:
	HsPs3UpdateGuidePage() : HostSelectPageBase(paf::IDParam(HS_PAGE_PS3_UPDATE_GUIDE)) {}

	virtual void OnSetup()
	{
		ApplyHeader(m_header, hsGetString(paf::IDParam(HS_MSG_CONNECT_PS3)),
			hsGetString(paf::IDParam(HS_MSG_BACK)),
			hsGetString(paf::IDParam(HS_MSG_OK)),
			NULL, true, false,
			new HsPageCallback<HsPs3UpdateGuidePage>(
				this, &HsPs3UpdateGuidePage::OnHeaderButton));
	}

	HsHeaderListener m_header;
};

/* 0x8102086c */
HsConnectGuidePage::HsConnectGuidePage()
	: HostSelectPageBase(paf::IDParam(HS_PAGE_CONNECT_GUIDE)),
	  m_header(), m_needStopDiscovery(true)
{
}

void HsConnectGuidePage::Exit()
{
	if (m_needStopDiscovery) {
		m_needStopDiscovery = false;
		hsBusyDialogOpen(0, hsGetString(paf::IDParam(HS_MSG_WAIT)), NULL);
		HsPageJobCallback<HsConnectGuidePage> *cb =
			new HsPageJobCallback<HsConnectGuidePage>(
				this, &HsConnectGuidePage::OnStopDiscoveryDone);
		hsLaunchJob(new HsCancelNetSessionJob(cb));
	} else {
		HostSelectPageBase::Exit();
	}
}

void HsConnectGuidePage::OnStopDiscoveryDone(int result, int param)
{
	(void)result;
	(void)param;
	Exit();
}

void HsConnectGuidePage::OnSetup()
{
	HsHeaderConfig cfg = {};
	cfg.title = hsGetString(paf::IDParam(HS_MSG_CONNECT_PC));
	cfg.footerBack = hsGetString(paf::IDParam(HS_MSG_BACK));
	cfg.callback = new HsPageCallback<HsConnectGuidePage>(
		this, &HsConnectGuidePage::OnHeaderButton);
	m_header.Apply(&cfg);

	m_scene->FindChild(paf::IDParam(HS_ID_CONNECT_BUTTON), 0)->AddEventListener(
		0x10000008,
		new HsPageEventListener<HsConnectGuidePage>(
			this, &HsConnectGuidePage::OnConnectClick, 0),
		false);
}

void HsConnectGuidePage::OnConnectClick(paf::ui::EventListener *listener,
					int eventType,
					paf::ui::Handler *handler,
					paf::ui::Event *event, int arg)
{
	(void)listener;
	(void)eventType;
	(void)handler;
	(void)event;
	(void)arg;
	CloseWithResult(0);
}

void HsConnectGuidePage::UpdateTransition()
{
	if (m_result == 0)
		g_hsTransitionAnim = 2;
	else
		HostSelectPageBase::UpdateTransition();
}

/* 0x81020c68 */
class HsWaitUsbPage : public HostSelectPageBase {
public:
	HsWaitUsbPage()
		: HostSelectPageBase(paf::IDParam(HS_PAGE_WAIT_USB)), m_needStopDiscovery(true)
	{
	}

	virtual void Exit()
	{
		if (m_needStopDiscovery) {
			m_needStopDiscovery = false;
			hsBusyDialogOpen(0, hsGetString(paf::IDParam(HS_MSG_WAIT)), NULL);
			HsPageJobCallback<HsWaitUsbPage> *cb =
				new HsPageJobCallback<HsWaitUsbPage>(
					this, &HsWaitUsbPage::OnStopDiscoveryDone);
			hsLaunchJob(new HsCancelNetSessionJob(cb));
		} else {
			HostSelectPageBase::Exit();
		}
	}

	void OnStopDiscoveryDone(int result, int)
	{
		(void)result;
		Exit();
	}

	virtual void OnSetup()
	{
		ApplyHeader(m_header, hsGetString(paf::IDParam(HS_MSG_CONNECT_PC)),
			hsGetString(paf::IDParam(HS_MSG_BACK)),
			hsGetString(paf::IDParam(HS_MSG_NEXT)),
			NULL, true, false,
			new HsPageCallback<HsWaitUsbPage>(
				this, &HsWaitUsbPage::OnHeaderButton));
	}

	HsHeaderListener m_header;
	bool m_needStopDiscovery;
};

/* 0x81021854 */
class HsPcGuidePage : public HostSelectPageBase {
public:
	HsPcGuidePage()
		: HostSelectPageBase(paf::IDParam(HS_PAGE_PC_GUIDE)), m_canceling(false)
	{
	}

	virtual void Cancel()
	{
		if (hsHasActiveJob()) {
			m_canceling = true;
			hsBusyDialogClose(-2);
			const wchar_t *msg = hsGetString(paf::IDParam(HS_MSG_WAIT));
			hsBusyDialogOpen(2, msg, NULL);
			hsCancelActiveJob();
		} else {
			HostSelectPageBase::Cancel();
		}
	}

	void OnDownloadClick(int, paf::ui::Handler *, paf::ui::Event *, int)
	{
#if FW_TYPE_CEX
		const SceUInt32 connectingWait = 0xB9650C36u;
		hsBusyDialogOpen(1, hsGetString(paf::IDParam(connectingWait)),
			new HsDialogCallback<HsPcGuidePage>(
				this, &HsPcGuidePage::OnDownloadDialog));
		HsPageJobCallback<HsPcGuidePage> *cb =
			new HsPageJobCallback<HsPcGuidePage>(
				this, &HsPcGuidePage::OnDownloadDone);
		hsLaunchJob(new HsPcDownloadJob(cb));
#else
		hsErrorDialogOpen(HS_ERROR_DEVKIT, NULL);
#endif
	}

#if FW_TYPE_CEX
	void OnDownloadDialog(int result, int)
	{
		if (result == -1) {
			hsBusyDialogOpen(0, hsGetString(paf::IDParam(HS_MSG_WAIT)), NULL);
			hsCancelActiveJob();
		}
	}

	void OnDownloadDone(int result, int)
	{
		if (result == -1) {
			HsPageJobCallback<HsPcGuidePage> *cb =
				new HsPageJobCallback<HsPcGuidePage>(
					this, &HsPcGuidePage::OnCancelDone);
			hsLaunchJob(new HsCancelNetSessionJob(cb));
		} else if (result < 0) {
			hsErrorDialogOpen(result, NULL);
		} else {
			hsBusyDialogClose(-2);
			CloseWithResult(0);
		}
	}

	void OnCancelDone(int, int)
	{
		hsBusyDialogClose(-2);
		if (m_canceling)
			CloseWithResult(-2);
	}
#endif

	virtual void OnSetup()
	{
		ApplyHeader(m_header, hsGetString(paf::IDParam(HS_MSG_CONNECT_PC)),
			hsGetString(paf::IDParam(HS_MSG_BACK)),
			NULL, NULL, true, false,
			new HsPageCallback<HsPcGuidePage>(
				this, &HsPcGuidePage::OnHeaderButton));

		paf::ui::Widget *dlBtn = m_scene->FindChild(paf::IDParam(HS_ID_DOWNLOAD_BUTTON), 0);
		if (dlBtn != NULL) {
			dlBtn->AddEventListener(0x10000008,
				new HsMenuItemListener<HsPcGuidePage>(this, &HsPcGuidePage::OnDownloadClick, 0), false);
		}
		paf::ui::Widget *url = m_scene->FindChild(paf::IDParam(HS_ID_URL), 0);
		if (url != NULL) {
			paf::wstring cmaUrl(L"http://cma.dl.playstation.net/cma/");
			url->SetString(cmaUrl);
			paf::ui::AdjustParam *adjust = new paf::ui::AdjustParam();
			if (adjust != NULL) {
				*adjust = url->GetAdjustParam();
				adjust->m_ref_count = 0;
				adjust->m_top_margin = -32.0f;
				ScePafWidget_55D83675(url, adjust);
			}
		}
	}

	HsHeaderListener m_header;
	bool m_canceling;
};

/* 0x810220d4 */
class HsConnectBulletGuidePage : public HostSelectPageBase {
public:
	HsConnectBulletGuidePage() : HostSelectPageBase(paf::IDParam(HS_PAGE_CONNECT_BULLET_GUIDE)) {}

	virtual void OnSetup()
	{
		HsHeaderConfig cfg = {};
		cfg.title = hsGetString(paf::IDParam(HS_MSG_CONNECT_PC));
		cfg.footerBack = hsGetString(paf::IDParam(HS_MSG_BACK));
		cfg.callback = new HsPageCallback<HsConnectBulletGuidePage>(
			this, &HsConnectBulletGuidePage::OnHeaderButton);
		m_header.Apply(&cfg);

		m_scene->FindChild(paf::IDParam(HS_ID_CONNECT_BUTTON), 0)->AddEventListener(
			0x10000008,
			new HsPageEventListener<HsConnectBulletGuidePage>(
				this, &HsConnectBulletGuidePage::OnConnectClick, 0),
			false);
	}

	void OnConnectClick(paf::ui::EventListener *listener, int eventType,
			    paf::ui::Handler *handler, paf::ui::Event *event,
			    int arg)
	{
		(void)listener;
		(void)eventType;
		(void)handler;
		(void)event;
		(void)arg;
		CloseWithResult(0);
	}

	virtual void UpdateTransition()
	{
		if (m_result == 0)
			g_hsTransitionAnim = 2;
		else
			HostSelectPageBase::UpdateTransition();
	}

	HsHeaderListener m_header;
};

/* 0x81022378 */
class HsBulletGuidePage : public HostSelectPageBase {
public:
	HsBulletGuidePage() : HostSelectPageBase(paf::IDParam(HS_PAGE_BULLET_GUIDE)) {}

	virtual void OnSetup()
	{
		ApplyHeader(m_header, hsGetString(paf::IDParam(HS_MSG_CONNECT_PC)),
			hsGetString(paf::IDParam(HS_MSG_BACK)),
			hsGetString(paf::IDParam(HS_MSG_OK)),
			NULL, true, false,
			new HsPageCallback<HsBulletGuidePage>(
				this, &HsBulletGuidePage::OnHeaderButton));
	}

	HsHeaderListener m_header;
};

/* ---- Page factory functions called by host_select_controller.cpp ---- */

HostSelectStep *hsCreateHostSelectMenuPage()
{
	return new HsHostSelectMenuPage();
}

HostSelectStep *hsCreateConnectModeMenuPage()
{
	return new HsConnectModeMenuPage();
}

HostSelectStep *hsCreateRegisteredListPage()
{
	return new HsRegisteredListPage();
}

HostSelectStep *hsCreateUnregisteredListPage()
{
	return new HsUnregisteredListPage();
}

HostSelectStep *hsCreateRegisterCompletePage()
{
	return new HsRegisterCompletePage();
}

HostSelectStep *hsCreateConfirmPage()
{
	return new HsConfirmPage();
}

HostSelectStep *hsCreatePcGuidePage()
{
	return new HsPcGuidePage();
}

HostSelectStep *hsCreateWaitUsbPage()
{
	return new HsWaitUsbPage();
}

HostSelectStep *hsCreateBulletGuidePage()
{
	return new HsBulletGuidePage();
}

HostSelectStep *hsCreateConnectBulletGuidePage()
{
	return new HsConnectBulletGuidePage();
}

HostSelectStep *hsCreateNasneUpdateGuidePage()
{
	return new HsNasneUpdateGuidePage();
}

HostSelectStep *hsCreatePs3UpdateGuidePage()
{
	return new HsPs3UpdateGuidePage();
}
