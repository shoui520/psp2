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
#define HS_ID_PIN_CODE			0x58B659A1u /* "pin_code" */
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
#define HS_MSG_BACK			0xAA2C6D2Au /* "msg_back" */
#define HS_MSG_CANCEL			0xADCD9ADFu /* "msg_cancel_vb" */
#define HS_MSG_NEXT			0x1EFC6CBEu /* "msg_next" */
#define HS_MSG_OK			0x805BECA6u /* "msg_ok" */
#define HS_MSG_REGISTER			0x2225E0F2u /* "msg_register_vb" */
#define HS_MSG_WAIT			0x632B6733u /* "msg_wait" */
#define HS_MSG_REGISTERED_DONE		0x1261602Bu

static int hsGetHostTitleId(int hostType)
{
	switch (hostType) {
	case HS_HOST_PC:    return HS_MSG_PC;
	case HS_HOST_NASNE: return HS_MSG_NASNE;
	case HS_HOST_PS3:   return HS_MSG_PS3;
	case 4:             return HS_MSG_ONLINE_STORAGE;
	default:            return HS_MSG_PS3;
	}
}

static SceUInt32 hsGetHostTextureId(int hostType)
{
	switch (hostType) {
	case HS_HOST_PC:    return HS_TEX_PC;
	case HS_HOST_NASNE: return HS_TEX_NASNE;
	case HS_HOST_PS3:   return HS_TEX_PS3;
	case 4:             return HS_TEX_ONLINE_STORAGE;
	default:            return HS_TEX_PS3;
	}
}

/* Callback adapter for pages */
template <class T>
class HsPageCallback : public HostSelectCallback {
public:
	typedef void (T::*Method)(int result);

	HsPageCallback(T *target, Method method, int param = 0)
		: m_target(target), m_method(method), m_param(param)
	{
	}

	virtual void Invoke(int result)
	{
		if (m_target != NULL && m_method != NULL)
			(m_target->*m_method)(result);
	}

	T *m_target;
	Method m_method;
	int m_param;
};

/* ---- HostSelectPageBase (0x81021d4c..0x81022052) ---- */

class HostSelectPageBase : public HostSelectStep {
public:
	explicit HostSelectPageBase(SceUInt32 pageId)
		: m_pageId(pageId), m_scene(NULL)
	{
	}

	virtual ~HostSelectPageBase()
	{
	}

	virtual void Enter(HostSelectCallback *callback)
	{
		HostSelectStep::Enter(callback);
		OnOpen();
	}

	virtual void Exit()
	{
		HostSelectStep::Exit();
	}

	virtual void Cancel()
	{
		if (m_result == 0x7FFFFFFF)
			CloseWithResult(-2);
		else
			m_result = -2;
	}

	void ShowTransition()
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

	void OnHideComplete(int eventId, paf::ui::Handler *widget,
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

	class HideTimerListener : public paf::ui::EventListener {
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

	void HideTransition()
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

	virtual void OnOpen()
	{
		m_scene = hsPageOpen(m_pageId, 2);
		OnSetup();
		ShowTransition();
	}

	virtual void CloseWithResult(int result)
	{
		m_result = result;
		paf::inputdevice::Lock(0x7F);
		UpdateTransition();
		HideTransition();
	}

	virtual void OnSetup() = 0;

	void ApplyHeader(HsHeaderListener &header,
			 const wchar_t *title, const wchar_t *footerBack,
			 const wchar_t *footerBtn1, const wchar_t *footerBtn2,
			 bool showBack, bool showOption, HostSelectCallback *cb)
	{
		HsHeaderConfig cfg;
		cfg.title = title;
		cfg.footerBack = footerBack;
		cfg.footerBtn1 = footerBtn1;
		cfg.footerBtn2 = footerBtn2;
		cfg.showBack = showBack;
		cfg.showOption = showOption;
		cfg.callback = cb;
		header.Apply(&cfg);
	}

	virtual void UpdateTransition()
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

	virtual void OnHeaderButton(int buttonId)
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

	paf::IDParam m_pageId;
	paf::ui::Scene *m_scene;
};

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
	HsHostSelectMenuPage() : HostSelectPageBase(HS_PAGE_HOST_MENU) {}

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
	HsConnectModeMenuPage() : HostSelectPageBase(HS_PAGE_CONNECT_MODE_MENU) {}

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

class HsRegisteredListPage : public HostSelectPageBase {
public:
	HsRegisteredListPage()
		: HostSelectPageBase(HS_PAGE_REGISTERED_LIST),
		  m_listWidget(NULL), m_listSource(NULL), m_scanning(false), m_pendingResult(0x7FFFFFFF)
	{
	}

	virtual void Exit()
	{
		if (m_scanning) {
			m_scanning = false;
			const wchar_t *msg = hsGetString(paf::IDParam(HS_MSG_WAIT));
			hsBusyDialogOpen(2, msg, NULL);
			hsLaunchJob(new HsStopDiscoveryJob(
				new HsPageCallback<HsRegisteredListPage>(this, &HsRegisteredListPage::OnStopDiscoveryDone)));
		} else {
			HostSelectPageBase::Exit();
		}
	}

	virtual void CloseWithResult(int result)
	{
		m_scene->KillTimer(paf::ui::Handler::CB_TIMEOUT);
		if (hsHasActiveJob()) {
			m_pendingResult = result;
			const wchar_t *msg = hsGetString(paf::IDParam(HS_MSG_WAIT));
			hsBusyDialogOpen(2, msg, NULL);
			hsCancelActiveJob();
		} else {
			HostSelectPageBase::CloseWithResult(result);
		}
	}

	void OnStopDiscoveryDone(int result)
	{
		(void)result;
		Exit();
	}

	virtual void OnSetup()
	{
		if (g_hsRegisteredList != NULL)
			g_hsRegisteredList->Refresh();
		int count = (g_hsRegisteredList != NULL) ? g_hsRegisteredList->m_list.GetCount() : 0;
		int titleId = hsGetHostTitleId(g_hsContext != NULL ? g_hsContext->m_hostType : HS_HOST_PC);
		ApplyHeader(m_header, hsGetString(paf::IDParam(titleId)), NULL, NULL, NULL, true, count > 0,
			new HsPageCallback<HsRegisteredListPage>(this, &HsRegisteredListPage::OnHeaderButton));

		m_listWidget = m_scene->FindChild(paf::IDParam(HS_ID_LIST), 0);
		if (count > 0) {
			const wchar_t *msg = hsGetString(paf::IDParam(HS_MSG_WAIT));
			hsBusyDialogOpen(0, msg, NULL);
			m_scanning = true;
			hsLaunchJob(new HsScanHostsJob(
				new HsPageCallback<HsRegisteredListPage>(this, &HsRegisteredListPage::OnScanDone)));
		}
	}

	void OnScanDone(int result)
	{
		(void)result;
		m_scanning = false;
		hsBusyDialogClose(-2);
	}

	virtual void UpdateTransition()
	{
		if (m_result == 0)
			g_hsTransitionAnim = 2;
		else
			HostSelectPageBase::UpdateTransition();
	}

	void OnOptionSelected(int index)
	{
		if (index == 0)
			CloseWithResult(4);
	}

	/* 0x810257cc */
	virtual void OnHeaderButton(int buttonId)
	{
		if (buttonId == 2) {
			paf::vector<PopupListItemData> items;
			items.resize(1, PopupListItemData());
			const wchar_t *label = hsGetString(paf::IDParam(0xF1811D32u)); /* "msg_delete" */
			paf::wstring ws;
			if (label != NULL)
				ws.assign(label, sce_paf_wcslen(label));
			items[0].label = ws;
			items[0].disabled = false;
			items[0].hasSubMenu = false;
			items[0].userValue = 0;
			hsPopupOpen(items,
				    new HsPageCallback<HsRegisteredListPage>(
					    this, &HsRegisteredListPage::OnOptionSelected));
		} else {
			HostSelectPageBase::OnHeaderButton(buttonId);
		}
	}

	HsHeaderListener m_header;
	paf::ui::Widget *m_listWidget;
	void *m_listSource;
	bool m_scanning;
	int m_pendingResult;
};

/* ---- 4. Unregistered / Register Host List (0x81022a24) ---- */

class HsUnregisteredListPage : public HostSelectPageBase {
public:
	HsUnregisteredListPage()
		: HostSelectPageBase(HS_PAGE_UNREGISTERED_LIST),
		  m_listWidget(NULL), m_listSource(NULL), m_scanning(false), m_pendingResult(0x7FFFFFFF)
	{
	}

	virtual void Exit()
	{
		if (m_scanning) {
			m_scanning = false;
			const wchar_t *msg = hsGetString(paf::IDParam(HS_MSG_WAIT));
			hsBusyDialogOpen(2, msg, NULL);
			hsLaunchJob(new HsStopDiscoveryJob(
				new HsPageCallback<HsUnregisteredListPage>(this, &HsUnregisteredListPage::OnStopDiscoveryDone)));
		} else {
			if (m_result == 4 && g_hsRegisteredList != NULL) {
				g_hsRegisteredList->Refresh();
				HostDeviceEntry *entry = g_hsUnregisteredList != NULL
					? g_hsUnregisteredList->m_list.GetEntry(
						g_hsUnregisteredList->m_list.m_selectedIndex)
					: NULL;
				if (entry != NULL)
					g_hsRegisteredList->Select(entry);
			}
			HostSelectPageBase::Exit();
		}
	}

	virtual void CloseWithResult(int result)
	{
		m_scene->KillTimer(paf::ui::Handler::CB_TIMEOUT);
		if (hsHasActiveJob()) {
			m_pendingResult = result;
			const wchar_t *msg = hsGetString(paf::IDParam(HS_MSG_WAIT));
			hsBusyDialogOpen(2, msg, NULL);
			hsCancelActiveJob();
		} else {
			HostSelectPageBase::CloseWithResult(result);
		}
	}

	void OnStopDiscoveryDone(int result)
	{
		(void)result;
		Exit();
	}

	virtual void OnSetup()
	{
		ApplyHeader(m_header, hsGetString(paf::IDParam(HS_MSG_REGISTER_DEVICE)),
			hsGetString(paf::IDParam(HS_MSG_BACK)), NULL, NULL, true, false,
			new HsPageCallback<HsUnregisteredListPage>(this, &HsUnregisteredListPage::OnHeaderButton));

		m_listWidget = m_scene->FindChild(paf::IDParam(HS_ID_LIST), 0);
		const wchar_t *msg = hsGetString(paf::IDParam(HS_MSG_WAIT));
		hsBusyDialogOpen(0, msg, NULL);
		m_scanning = true;
		hsLaunchJob(new HsScanUnregisteredHostsJob(
			new HsPageCallback<HsUnregisteredListPage>(this, &HsUnregisteredListPage::OnScanDone)));
	}

	void OnScanDone(int result)
	{
		(void)result;
		m_scanning = false;
		hsBusyDialogClose(-2);
	}

	HsHeaderListener m_header;
	paf::ui::Widget *m_listWidget;
	void *m_listSource;
	bool m_scanning;
	int m_pendingResult;
};

/* ---- 5. Delete Registered Hosts List (0x81023fe0) ---- */

class HsDeleteListPage : public HostSelectPageBase {
public:
	HsDeleteListPage()
		: HostSelectPageBase(HS_PAGE_UNREGISTERED_LIST), m_allSelected(false), m_noneSelected(true)
	{
	}

	virtual void OnSetup()
	{
		ApplyHeader(m_header, hsGetString(paf::IDParam(HS_MSG_DELETE)),
			hsGetString(paf::IDParam(HS_MSG_CANCEL)),
			hsGetString(paf::IDParam(HS_MSG_DELETE)),
			hsGetString(paf::IDParam(HS_MSG_SELECT_ALL)),
			true, false,
			new HsPageCallback<HsDeleteListPage>(this, &HsDeleteListPage::OnHeaderButton));

		if (g_hsDeleteList != NULL) {
			m_allSelected = true;
			m_noneSelected = true;
			for (int i = 0; i < g_hsDeleteList->m_list.GetCount(); ++i) {
				HostDeviceEntry *e = g_hsDeleteList->m_list.GetEntry(i);
				if (e->isMarkedForDelete)
					m_noneSelected = false;
				else
					m_allSelected = false;
			}
		}
	}

	virtual void OnHeaderButton(int buttonId)
	{
		if (buttonId == 4) {
			const wchar_t *msg = hsGetString(paf::IDParam(0xACF92773u));
			paf::wstring text;
			if (msg != NULL)
				text.assign(msg, sce_paf_wcslen(msg));
			hsBusyDialogOpen(4, text.c_str(),
				new HsPageCallback<HsDeleteListPage>(this, &HsDeleteListPage::OnDeleteConfirm));
		} else {
			HostSelectPageBase::OnHeaderButton(buttonId);
		}
	}

	virtual void OnDeleteConfirm(int result)
	{
		if (result == 0) {
			const wchar_t *msg = hsGetString(paf::IDParam(HS_MSG_WAIT));
			hsBusyDialogOpen(2, msg, NULL);
			hsLaunchJob(new HsUnregisterMarkedJob(
				new HsPageCallback<HsDeleteListPage>(this, &HsDeleteListPage::OnDeleted)));
		}
	}

	/* 0x810249fe */
	void OnDeleted(int result)
	{
		if (result < 0) {
			paf::ui::Widget *listWidget = m_scene->FindChild(paf::IDParam(HS_ID_LIST), 0);
			paf::math::v4 size = *listWidget->GetSize(0);
			paf::ui::ListView *listView = static_cast<paf::ui::ListView *>(listWidget);
			listView->BlockSync();
			listView->Clear();
			listView->InsertSegment(0, 1);
			listView->SetCellSizeDefault(0, paf::math::v4(size.extract_x(), 70.0f, 0.0f, 0.0f));
			listView->InsertCell(0, 0,
				g_hsRegisteredList != NULL ? g_hsRegisteredList->m_list.GetCount() : 0);
			listView->UnblockSync();
			hsErrorDialogOpen(result, NULL);
		} else {
			hsBusyDialogClose(-2);
			CloseWithResult(0);
		}
	}

	HsHeaderListener m_header;
	bool m_allSelected;
	bool m_noneSelected;
};

/* ---- 6. PIN Input Page (0x81020fe8) ---- */

class HsPinInputPage : public HostSelectPageBase {
public:
	explicit HsPinInputPage(int mode)
		: HostSelectPageBase(HS_PAGE_PIN_CODE), m_mode(mode),
		  m_device(NULL), m_retryCount(0), m_registering(true)
	{
	}

	virtual void Exit()
	{
		if (m_registering) {
			m_registering = false;
			const wchar_t *msg = hsGetString(paf::IDParam(HS_MSG_WAIT));
			hsBusyDialogOpen(2, msg, NULL);
			hsLaunchJob(new HsStopRegisterJob(
				new HsPageCallback<HsPinInputPage>(this, &HsPinInputPage::OnRegisterStopped)));
		} else {
			if (m_mode == 0 && m_result == 0 && g_hsRegisteredList != NULL && m_device != NULL) {
				g_hsRegisteredList->Refresh();
				g_hsRegisteredList->Select(&m_device->m_entry);
			}
			HostSelectPageBase::Exit();
		}
	}

	virtual void OnSetup()
	{
		m_device = g_hsSelectedDevice;
		const wchar_t *title = (m_device != NULL) ? m_device->m_entry.displayName.c_str() : NULL;
		ApplyHeader(m_header, title,
			hsGetString(paf::IDParam(HS_MSG_CANCEL)),
			hsGetString(paf::IDParam(HS_MSG_REGISTER)),
			NULL, true, false,
			new HsPageCallback<HsPinInputPage>(this, &HsPinInputPage::OnHeaderButton));

		if (m_mode == 1) {
			paf::ui::Widget *msg = m_scene->FindChild(paf::IDParam(HS_ID_MSG), 0);
			if (msg != NULL)
				msg->Hide(paf::common::transition::Type_Reset, NULL, NULL, 0.0f);
		}

		paf::ui::Widget *imgBase = m_scene->FindChild(paf::IDParam(HS_ID_IMAGE_BASE), 0);
		if (imgBase != NULL && g_hsContext != NULL) {
			hsSetConnectImages(imgBase, paf::IDParam(HS_TEX_VITA),
					   paf::IDParam(hsGetHostTextureId(g_hsContext->m_hostType)));
		}
	}

	virtual void UpdateTransition()
	{
		if (m_mode == 1 && m_result == 0)
			g_hsTransitionAnim = 2;
		else
			HostSelectPageBase::UpdateTransition();
	}

	virtual void OnHeaderButton(int buttonId)
	{
		if (buttonId == 4) {
			const wchar_t *msg = hsGetString(paf::IDParam(0x7D5EFE87u));
			hsBusyDialogOpen(2, msg, NULL);
			if (m_device != NULL) {
				hsLaunchJob(new HsSubmitPinJob(
					new HsPageCallback<HsPinInputPage>(this, &HsPinInputPage::OnPinSubmitted)));
			}
		} else {
			HostSelectPageBase::OnHeaderButton(buttonId);
		}
	}

	void OnRegistered(int result)
	{
		(void)result;
		m_registering = false;
		hsBusyDialogClose(-2);
		Finish(0);
	}

	/* 0x8102174c */
	void OnPinSubmitted(int result)
	{
		if (result < 0) {
			HostSelectCallback *cb = NULL;
			if (result == HS_ERROR_REGISTER_WRONG_PIN && m_retryCount < 2) {
				result = HS_ERROR_WRONG_PIN;
				++m_retryCount;
			} else {
				m_errorNext = (result == HS_ERROR_AUTO_CONNECT_FAILED) ? 3 : 2;
				cb = new HsPageCallback<HsPinInputPage>(
					this, &HsPinInputPage::OnErrorClosed, m_errorNext);
			}
			hsErrorDialogOpen(result, cb);
		} else {
			hsLaunchJob(new HsRegisterHostJob(&m_device->m_entry.raw,
				new HsPageCallback<HsPinInputPage>(
					this, &HsPinInputPage::OnRegistered)));
		}
	}

	void OnErrorClosed(int result)
	{
		(void)result;
		Finish(m_errorNext);
	}

	void OnRegisterStopped(int result)
	{
		Finish(result >= 0 ? 0 : 2);
	}

	int m_mode;
	HsHeaderListener m_header;
	HostSelectedDevice *m_device;
	int m_retryCount;
	bool m_registering;
	int m_errorNext;
};

/* ---- 7. Register Complete Page (0x81023d34) ---- */

class HsRegisterCompletePage : public HostSelectPageBase {
public:
	HsRegisterCompletePage() : HostSelectPageBase(HS_PAGE_COMPLETE) {}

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
	HsConfirmPage() : HostSelectPageBase(HS_PAGE_CONFIRM) {}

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
	HsNasneUpdateGuidePage() : HostSelectPageBase(HS_PAGE_NASNE_UPDATE_GUIDE) {}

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
	HsPs3UpdateGuidePage() : HostSelectPageBase(HS_PAGE_PS3_UPDATE_GUIDE) {}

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
class HsConnectGuidePage : public HostSelectPageBase {
public:
	HsConnectGuidePage()
		: HostSelectPageBase(HS_PAGE_CONNECT_GUIDE), m_needStopDiscovery(true)
	{
	}

	virtual void Exit()
	{
		if (m_needStopDiscovery) {
			m_needStopDiscovery = false;
			const wchar_t *msg = hsGetString(paf::IDParam(HS_MSG_WAIT));
			hsBusyDialogOpen(0, msg, NULL);
			hsLaunchJob(new HsStopDiscoveryJob(
				new HsPageCallback<HsConnectGuidePage>(
					this, &HsConnectGuidePage::OnStopDiscoveryDone)));
		} else {
			HostSelectPageBase::Exit();
		}
	}

	void OnStopDiscoveryDone(int result)
	{
		(void)result;
		Exit();
	}

	virtual void OnSetup()
	{
		ApplyHeader(m_header, hsGetString(paf::IDParam(HS_MSG_CONNECT_PC)),
			hsGetString(paf::IDParam(HS_MSG_BACK)),
			NULL, NULL, true, false,
			new HsPageCallback<HsConnectGuidePage>(
				this, &HsConnectGuidePage::OnHeaderButton));

		paf::ui::Widget *btn = m_scene->FindChild(paf::IDParam(HS_ID_CONNECT_BUTTON), 0);
		if (btn != NULL) {
			btn->AddEventListener(0x10000008,
				new paf::ui::EventCBListener(OnConnectClick, this), false);
		}
	}

	static void OnConnectClick(int eventId, paf::ui::Handler *widget,
				   paf::ui::Event *event, void *userData)
	{
		(void)eventId;
		(void)widget;
		(void)event;
		HsConnectGuidePage *self = static_cast<HsConnectGuidePage *>(userData);
		self->Finish(0);
	}

	virtual void UpdateTransition()
	{
		if (m_result == 0)
			g_hsTransitionAnim = 2;
		else
			HostSelectPageBase::UpdateTransition();
	}

	HsHeaderListener m_header;
	bool m_needStopDiscovery;
};

/* 0x81020c68 */
class HsWaitUsbPage : public HostSelectPageBase {
public:
	HsWaitUsbPage()
		: HostSelectPageBase(HS_PAGE_WAIT_USB), m_needStopDiscovery(true)
	{
	}

	virtual void Exit()
	{
		if (m_needStopDiscovery) {
			m_needStopDiscovery = false;
			const wchar_t *msg = hsGetString(paf::IDParam(HS_MSG_WAIT));
			hsBusyDialogOpen(0, msg, NULL);
			hsLaunchJob(new HsStopDiscoveryJob(
				new HsPageCallback<HsWaitUsbPage>(
					this, &HsWaitUsbPage::OnStopDiscoveryDone)));
		} else {
			HostSelectPageBase::Exit();
		}
	}

	void OnStopDiscoveryDone(int result)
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
#if FW_TYPE_CEX
template <class T>
class HsPageJobCallback : public HostSelectCallback {
public:
	typedef void (T::*Method)(int, int);

	HsPageJobCallback(T *target, Method method)
		: m_target(target), m_method(method), m_param(0) {}

	virtual void Invoke(int result)
	{
		if (m_target->m_result != 0x7FFFFFFF)
			m_target->Exit();
		else if (m_method != NULL)
			(m_target->*m_method)(result, m_param);
	}

	T *m_target;
	Method m_method;
	int m_param;
};
#endif

class HsPcGuidePage : public HostSelectPageBase {
public:
	HsPcGuidePage()
		: HostSelectPageBase(HS_PAGE_PC_GUIDE), m_canceling(false)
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
			new HsPageCallback<HsPcGuidePage>(this, &HsPcGuidePage::OnDownloadDialog));
		hsLaunchJob(new HsPcDownloadJob(new HsPageJobCallback<HsPcGuidePage>(
			this, &HsPcGuidePage::OnDownloadDone)));
#else
		hsErrorDialogOpen(HS_ERROR_DEVKIT, NULL);
#endif
	}

#if FW_TYPE_CEX
	void OnDownloadDialog(int result)
	{
		if (result == -1) {
			hsBusyDialogOpen(0, hsGetString(paf::IDParam(HS_MSG_WAIT)), NULL);
			hsCancelActiveJob();
		}
	}

	void OnDownloadDone(int result, int)
	{
		if (result == -1) {
			hsLaunchJob(new HsCancelNetSessionJob(new HsPageJobCallback<HsPcGuidePage>(
				this, &HsPcGuidePage::OnCancelDone)));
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
	HsConnectBulletGuidePage() : HostSelectPageBase(HS_PAGE_CONNECT_BULLET_GUIDE) {}

	virtual void OnSetup()
	{
		ApplyHeader(m_header, hsGetString(paf::IDParam(HS_MSG_CONNECT_PC)),
			hsGetString(paf::IDParam(HS_MSG_BACK)),
			NULL, NULL, true, false,
			new HsPageCallback<HsConnectBulletGuidePage>(
				this, &HsConnectBulletGuidePage::OnHeaderButton));

		paf::ui::Widget *btn = m_scene->FindChild(paf::IDParam(HS_ID_CONNECT_BUTTON), 0);
		if (btn != NULL) {
			btn->AddEventListener(0x10000008,
				new paf::ui::EventCBListener(OnConnectClick, this), false);
		}
	}

	static void OnConnectClick(int eventId, paf::ui::Handler *widget,
				   paf::ui::Event *event, void *userData)
	{
		(void)eventId;
		(void)widget;
		(void)event;
		HsConnectBulletGuidePage *self = static_cast<HsConnectBulletGuidePage *>(userData);
		self->Finish(0);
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
	HsBulletGuidePage() : HostSelectPageBase(HS_PAGE_BULLET_GUIDE) {}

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

HostSelectStep *hsCreateDeleteListPage()
{
	return new HsDeleteListPage();
}

HostSelectStep *hsCreatePinInputPage(int mode)
{
	return new HsPinInputPage(mode);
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

HostSelectStep *hsCreateConnectGuidePage()
{
	return new HsConnectGuidePage();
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
