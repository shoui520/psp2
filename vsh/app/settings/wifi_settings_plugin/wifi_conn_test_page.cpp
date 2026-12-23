/*
 * SceSettings wifi_settings_plugin — Connection Test page handler (0x81144188..0x8114b8b0 CEX)
 * and WifiSettingsNpGetTicketJob (0x81152e02..0x81152f22 CEX).
 */
#include "wifi_settings_internal.h"
#include <common/state_check.h>
#include <http/http.h>
#include <np/np_auth.h>
#include <vsh/app/telephony/common/include/telephony_internal.h>
#include <widget/w_box.h>
#include <widget/w_list_item.h>
#include <widget/w_list_view.h>
#include <widget/w_scroll_view_base.h>

extern "C" {
int32_t ScePafMisc_C51EF81D(void);
int32_t sceErrorGetExternalString(char *outBuf, int32_t errCode);
}

using namespace paf;

namespace {


static void formatPercent1(wstring &out, const wchar_t *fmt, const wchar_t *arg)
{
	out.clear();
	if (fmt == NULL)
		return;
	const wchar_t *p = fmt;
	while (*p != L'\0') {
		if (p[0] == L'%' && p[1] == L'1') {
			if (arg != NULL)
				out.append(arg);
			p += 2;
		} else {
			out.append(1, *p++);
		}
	}
}

struct WifiConnTestBandwidthResult {
	SceInt32 status;
	SceInt32 direction;
	float speedBps;
	SceInt32 errorCode;
	SceInt32 elapsedMs;
	SceInt32 bytesTransferred;
};

struct WifiConnTestApResult {
	SceInt32 errorCode;           /* +0x000 */
	SceInt32 hasCustomError;      /* +0x004 */
	char errorDetail[0x2fc];      /* +0x008 */
	SceInt32 responseCode;        /* +0x304 */
	SceInt32 httpSubCode;         /* +0x308 */
};

class WifiSettingsNpGetTicketJob : public job::JobItem {
public:
	typedef void (*CompleteCb)(SceInt32 result, void *userData);

	WifiSettingsNpGetTicketJob(CompleteCb cb, void *userData);

	virtual ~WifiSettingsNpGetTicketJob()
	{
		if (m_cb != NULL)
			m_cb = NULL;
		if (m_userData != NULL)
			m_userData = NULL;
	}

	virtual SceInt32 Run(void)
	{
		SceInt32 reqId = sceNpAuthCreateStartRequest(NULL);
		if (reqId >= 0) {
			m_reqId = reqId;
			return wifiNpGetSigninState((void *)reqId);
		}
		return reqId;
	}

	virtual void Finish(SceInt32 result)
	{
		if (m_reqId >= 0)
			sceNpAuthDestroyRequest(m_reqId);
		if (m_cb != NULL)
			m_cb(result, m_userData);
		m_reqId = -1;
	}

	virtual void Cancel(void);

	void AbortAndCancel(void);

	void DetachAndCancel(void)
	{
		Cancel();
	}

private:
	SceInt32 m_reqId;             /* +0x1c */
	CompleteCb m_cb;              /* +0x20 */
	void *m_userData;             /* +0x24 */
};

WifiSettingsNpGetTicketJob::WifiSettingsNpGetTicketJob(CompleteCb cb, void *userData)
	: job::JobItem("WifiSettingsNpGetTicketJob", NULL)
	, m_reqId(0)
	, m_cb(cb)
	, m_userData(userData)
{
}

void WifiSettingsNpGetTicketJob::AbortAndCancel(void)
{
	if (m_reqId >= 0) {
		sceNpAuthAbortRequest(m_reqId);
		job::JobItem::Cancel();
	}
}

void WifiSettingsNpGetTicketJob::Cancel(void)
{
	if (m_reqId >= 0) {
		m_cb = NULL;
		sceNpAuthAbortRequest(m_reqId);
		job::JobItem::Cancel();
	}
}

class WifiApConnTestPageHandler : public WifiPageHandlerBase {
public:
	WifiApConnTestPageHandler();
	virtual ~WifiApConnTestPageHandler();

	virtual SceInt32 onPageOpen(const char *pageId);
	virtual SceInt32 onCheckVisible(const char *elementId, bool *visible);
	virtual SceInt32 onGetValue(const char *elementId, void *value);
	virtual SceInt32 onElementCreated(const char *elementId, void *element);
	virtual SceInt32 onElementSelect(const char *elementId, const char *value, void *arg);
	virtual void onInit(void);

	SceInt32 RunHttpCheck(void);
	void OnHttpCheckDone(SceInt32 result);
	void OnInetEvent(SceInt32 eventType, SceInt32 arg);
	void OnAdhocEvent(SceInt32 eventType, SceInt32 arg);

private:
	class HttpConnectionJob : public job::JobItem {
	public:
		explicit HttpConnectionJob(WifiApConnTestPageHandler *owner)
			: job::JobItem("HttpConnectionJob", NULL)
			, m_owner(owner)
			, m_active(true)
			, m_owner2(owner)
		{
		}
		virtual ~HttpConnectionJob() {}
		virtual void Cancel(void)
		{
			m_owner->m_testModeFlags = 1;
			job::JobItem::Cancel();
		}
		virtual SceInt32 Run(void) { return m_owner->RunHttpCheck(); }
		virtual void Finish(SceInt32 result)
		{
			if (m_active && m_owner2 != NULL)
				m_owner2->OnHttpCheckDone(result);
		}
	private:
		WifiApConnTestPageHandler *m_owner;
		bool m_active;
		WifiApConnTestPageHandler *m_owner2;
	};

	class NetCtlEventAdapter : public WifiNetCtlEventHandler {
	public:
		typedef void (WifiApConnTestPageHandler::*Method)(SceInt32, SceInt32);
		NetCtlEventAdapter(WifiApConnTestPageHandler *owner, Method method)
			: m_owner(owner), m_method(method) {}
		virtual ~NetCtlEventAdapter() {}
		virtual void OnEvent(SceInt32 eventType, SceInt32 arg)
		{
			(m_owner->*m_method)(eventType, arg);
		}
	private:
		WifiApConnTestPageHandler *m_owner;
		Method m_method;
	};

	void SetStatusText(const wstring &text);
	inline void __attribute__((always_inline)) SetStatusMessageId(SceUInt32 msgHash);
	void ShowNatType3Notice(void);
	void ShowNoIpFragmentsNotice(void);
	IDParam ResolveTestErrorMessage(SceInt32 errCode, bool *found);
	void ShowErrorDetail(SceInt32 errCode);
	void FinishTestUi(void);
	void StopStepTimer(void);
	void StartStepTimer(void);
	void ScrollToStep(SceInt32 step);
	void RegisterNetCtlHandlers(void);
	SceInt32 SetupLayoutWidgets(void);
	void AttachItemBusy(ui::Widget *item);
	inline void __attribute__((always_inline)) RemoveItemBusy(ui::Widget *item);
	void AddNoticeText(ui::Widget *parent, const char *name, SceUInt32 msgHash, const wstring &text, bool altTemplate);
	void ResetResultStrings(void);
	SceInt32 StartNpSigninJob(void);
	SceInt32 StartHttpJob(void);
	void BeginNpSigninStep(void);
	void BeginHttpCheckStep(void);
	SceInt32 ConnectWiredConfig(void);
	wstring FormatSpeed(float bps);
	SceInt32 StartBandwidthStep(SceInt32 step);
	SceInt32 PollNatType(bool *failed);
	void PollSsid(void);
	void PollConfName(void);
	SceInt32 CheckApConnectDetail(void);

	static void OnNpSigninDoneCb(SceInt32 result, void *userData);
	static void OnMainThreadTickCb(void *userData);
	static void OnStepTimeoutCb(SceInt32 type, ui::Handler *self, ui::Event *ev, void *userData);

	wstring m_name;                     /* +0x04 */
	wstring m_ssid;                     /* +0x10 */
	wstring m_obtainIp;                 /* +0x1c */
	wstring m_internetConn;             /* +0x28 */
	wstring m_psnSignin;                /* +0x34 */
	wstring m_natType;                  /* +0x40 */
	wstring m_speedDown;                /* +0x4c */
	wstring m_speedUp;                  /* +0x58 */
	WifiSettingsNpGetTicketJob *m_npJob;/* +0x64 */
	SceInt32 m_npJobResult;             /* +0x68 */
	SceInt32 m_lastInetState;           /* +0x6c */
	SceInt32 m_lastBwState;             /* +0x70 */
	SceInt32 m_step;                    /* +0x74 */
	SceInt32 m_ipPhase;                 /* +0x78 */
	SceInt32 m_selectedApIdx;           /* +0x7c */
	SceInt32 m_errorCode;               /* +0x80 */
	SceInt32 m_npJobDone;               /* +0x84 */
	SceInt32 m_httpJobDone;             /* +0x88 */
	SceInt32 m_hasNpAccount;            /* +0x8c */
	SceInt32 m_testModeFlags;              /* +0x90 */
	bool m_nameLoaded;                  /* +0x94 */
	bool m_ssidLoaded;                  /* +0x95 */
	bool m_obtainIpDone;                /* +0x96 */
	bool m_internetDone;                /* +0x97 */
	bool m_psnDone;                     /* +0x98 */
	bool m_natDone;                     /* +0x99 */
	bool m_stepFlags;                  /* +0x9a */
	bool m_npTimedOut;                  /* +0x9b */
	bool m_uploadDone;                  /* +0x9c */
	bool m_downloadDone;                /* +0x9d */
	bool m_canceled;                    /* +0x9e */
	bool m_waitingDisconnect;           /* +0x9f */
	bool m_isMobile;                    /* +0xa0 */
	SceInt32 m_connMode;                /* +0xa4 (1=wifi, 2=eth, 3=mobile) */
	ui::Widget *m_timerWidget;          /* +0xa8 */
	ui::Widget *m_noticeBox;            /* +0xac */
	ui::ListView *m_listView;           /* +0xb0 */
	ui::Text *m_statusText;             /* +0xb4 */
	ui::Text *m_nat3Text;               /* +0xb8 */
	ui::Text *m_noFragText;             /* +0xbc */
	HttpConnectionJob *m_httpJob;       /* +0xc0 */
};

WifiApConnTestPageHandler::WifiApConnTestPageHandler()
	: m_lastInetState(-1)
	, m_lastBwState(-1)
	, m_step(0)
	, m_ipPhase(0)
	, m_selectedApIdx(-1)
	, m_errorCode(0)
	, m_npJobDone(1)
	, m_httpJobDone(1)
	, m_hasNpAccount(0)
	, m_testModeFlags(0)
	, m_nameLoaded(false)
	, m_ssidLoaded(false)
	, m_obtainIpDone(true)
	, m_internetDone(true)
	, m_psnDone(true)
	, m_natDone(true)
	, m_stepFlags(false)
	, m_npTimedOut(false)
	, m_uploadDone(true)
	, m_downloadDone(true)
	, m_canceled(false)
	, m_waitingDisconnect(false)
	, m_isMobile(false)
	, m_connMode(0)
	, m_timerWidget(NULL)
	, m_noticeBox(NULL)
	, m_listView(NULL)
	, m_statusText(NULL)
	, m_nat3Text(NULL)
	, m_noFragText(NULL)
{
	m_name.assign((const wchar_t *)NULL, 0);
	m_ssid.assign((const wchar_t *)NULL, 0);
	m_obtainIp.assign((const wchar_t *)NULL, 0);
	m_internetConn.assign((const wchar_t *)NULL, 0);
	m_psnSignin.assign((const wchar_t *)NULL, 0);
	m_natType.assign((const wchar_t *)NULL, 0);
	m_speedDown.assign((const wchar_t *)NULL, 0);
	m_speedUp.assign((const wchar_t *)NULL, 0);
}

WifiApConnTestPageHandler::~WifiApConnTestPageHandler()
{
	if (wifiIsEasySetupMode())
		WifiNetCtl::GetInstance()->ReleaseEthLock();
	else
		WifiNetCtl::GetInstance()->SetNetIfaceMode(0, 0);
	WifiNetCtl::GetInstance()->ClearInetHandler();
	WifiNetCtl::GetInstance()->ClearEventHandler();
	common::MainThreadCallList::Unregister(OnMainThreadTickCb, this);
	m_timerWidget = NULL;
}

void WifiApConnTestPageHandler::SetStatusText(const wstring &text)
{
	if (m_statusText == NULL && m_noticeBox != NULL) {
		Plugin *plugin = wifiGetPlugin();
		if (plugin->TemplateOpen(m_noticeBox, IDParam(0xB7741982u), Plugin::TemplateOpenParam()) == 0) {
			ui::Widget *w = m_noticeBox->FindChild(IDParam(0x49580896u), 0);
			if (w != NULL && w->IsInherit(ui::Widget::TypeName()))
				m_statusText = (ui::Text *)w;
		}
	}
	if (m_statusText != NULL)
		m_statusText->SetString(text);
}

void WifiApConnTestPageHandler::SetStatusMessageId(SceUInt32 msgHash)
{
	if (m_statusText == NULL && m_noticeBox != NULL) {
		Plugin *plugin = wifiGetPlugin();
		if (plugin->TemplateOpen(m_noticeBox, IDParam(0xB7741982u), Plugin::TemplateOpenParam()) == 0) {
			ui::Widget *w = m_noticeBox->FindChild(IDParam(0x49580896u), 0);
			if (w != NULL && w->IsInherit(ui::Widget::TypeName()))
				m_statusText = (ui::Text *)m_noticeBox->FindChild(IDParam(0x49580896u), 0);
		}
	}
	if (m_statusText != NULL) {
		const wchar_t *s = wifiGetString(IDParam(msgHash));
		wstring text(s != NULL ? s : L"");
		m_statusText->SetString(text);
	}
}

void WifiApConnTestPageHandler::ShowNatType3Notice(void)
{
	if (m_nat3Text == NULL && m_noticeBox != NULL) {
		Plugin *plugin = wifiGetPlugin();
		if (plugin->TemplateOpen(m_noticeBox, IDParam(0xA584A87Cu), Plugin::TemplateOpenParam()) == 0) {
			ui::Widget *w = m_noticeBox->FindChild(IDParam(0xA26C7BDAu), 0);
			if (w != NULL && w->IsInherit(ui::Widget::TypeName()))
				m_nat3Text = (ui::Text *)w;
		}
	}
	if (m_nat3Text != NULL) {
		const wchar_t *s = wifiGetString(IDParam(0xAC3B04D3u));
		m_nat3Text->SetString(wstring(s != NULL ? s : L""));
	}
}

void WifiApConnTestPageHandler::ShowNoIpFragmentsNotice(void)
{
	if (m_noFragText == NULL && m_noticeBox != NULL) {
		Plugin *plugin = wifiGetPlugin();
		if (plugin->TemplateOpen(m_noticeBox, IDParam(0xD9B92960u), Plugin::TemplateOpenParam()) == 0) {
			ui::Widget *w = m_noticeBox->FindChild(IDParam(0x18D94719u), 0);
			if (w != NULL && w->IsInherit(ui::Widget::TypeName()))
				m_noFragText = (ui::Text *)w;
		}
	}
	if (m_noFragText != NULL) {
		const wchar_t *s = wifiGetString(IDParam(0xC51B5D1Bu));
		m_noFragText->SetString(wstring(s != NULL ? s : L""));
	}
}

IDParam WifiApConnTestPageHandler::ResolveTestErrorMessage(SceInt32 errCode, bool *found)
{
	IDParam id((uint32_t)0);
	*found = true;
	switch (errCode) {
	case (SceInt32)0x8055050A: id.SetIDHash(0xAF35D0ABu); return id;
	case (SceInt32)0x80550421: id.SetIDHash(0x0DDF4EC9u); return id;
	case (SceInt32)0x80550412: id.SetIDHash(0xE8E8C3D2u); return id;
	case (SceInt32)0x80412408: id.SetIDHash(0x139C1684u); return id;
	case (SceInt32)0x80412403: id.SetIDHash(0xADAF0EBAu); return id;
	case (SceInt32)0x80411608: id.SetIDHash(0xC6743586u); return id;
	case (SceInt32)0x80102320: id.SetIDHash(0x27E1BF18u); return id;
	case (SceInt32)0x80102321: id.SetIDHash(0xF2A5DACDu); return id;
	case (SceInt32)0x80102322: id.SetIDHash(0xC6743586u); return id;
	case (SceInt32)0x80102323: id.SetIDHash(0xADAF0EBAu); return id;
	case (SceInt32)0x80102324: id.SetIDHash(0xCBDA11BDu); return id;
	case (SceInt32)0x80102325: id.SetIDHash(0xADAF0EBAu); return id;
	case (SceInt32)0x80102326: id.SetIDHash(0xADAF0EBAu); return id;
	case (SceInt32)0x80102327:
		id.SetIDHash((m_connMode == 1) ? 0xA4A07417u : 0xFFC2FAABu);
		return id;
	case (SceInt32)0x80102328: id.SetIDHash(0x929BA9CEu); return id;
	default:
		*found = false;
		return id;
	}
}

void WifiApConnTestPageHandler::ShowErrorDetail(SceInt32 errCode)
{
	IDParam msgId((uint32_t)0);
	bool found = false;
	wstring text;
	wstring codeStr;

	if (errCode == (SceInt32)0x80411608) {
		WifiApInfo *ap = wifiGetSelectedSavedAp();
		msgId.SetIDHash((ap != NULL && ap->security == 2) ? 0x52D3CD67u : 0xB653A742u);
		found = true;
	} else {
		msgId = ResolveTestErrorMessage(errCode, &found);
		if (!found)
			msgId = wifiResolveErrorMessage(errCode, &found);
	}

	if (found) {
		const wchar_t *s = wifiGetString(msgId);
		if (s != NULL)
			text = s;
		text.append(L"\n(");
		char extBuf[64];
		sceErrorGetExternalString(extBuf, errCode);
		WifiEncodedStr extStr(extBuf);
		text.append(extStr.GetWString().c_str());
		text.append(L")");
	} else {
		CommonGuiMessageDialogParam param;
		param.resourcePlugin = wifiGetPlugin();
		param.type = errCode;
		param.option.flags = 0;
		param.buttonType = -2;
		param.buttonCount = 2;
		param.defaultButton = 1;
		param.cancelButton = 2;
		param.messageId = 0;
		param.closeOnSelect = false;
		param.modal = true;
		param.useLayout = false;
		param.handler = NULL;
		param.openHandler = NULL;
		wifiGetErrorDialogText(&param, &text, &codeStr);
		if (!codeStr.empty()) {
			text.append(L"\n");
			text.append(codeStr);
		}
	}

	SetStatusText(text);
}

void WifiApConnTestPageHandler::FinishTestUi(void)
{
	WifiNetCtl *ctl = WifiNetCtl::GetInstance();
	ctl->ClearInetHandler();
	ctl->ClearEventHandler();
	common::MainThreadCallList::Unregister(OnMainThreadTickCb, this);
	UIManager::setFooterButtonStatus(0, s_cancelButtonId);
	UIManager::setFooterButtonStatus(1, s_okButtonId);
	ui::Widget *page = wifiGetCurrentPage();
	if (page != NULL) {
		ui::Widget *okBtn = page->FindChild(IDParam(s_okButtonId), 0);
		if (okBtn != NULL)
			okBtn->SetFocus(NULL);
	}
}

void WifiApConnTestPageHandler::StopStepTimer(void)
{
	if (m_timerWidget != NULL) {
		SceInt32 timerId = 0x01000001;
		if (m_timerWidget->m_map_t_listener.find(timerId) != m_timerWidget->m_map_t_listener.end())
			m_timerWidget->KillTimer(timerId);
	}
}

void WifiApConnTestPageHandler::StartStepTimer(void)
{
	if (m_timerWidget == NULL)
		m_timerWidget = new ui::Widget(wifiGetCurrentPage(), NULL);
	m_timerWidget->SetTimerListener(0x01000001, 60000.0f, new ui::EventCBListener(OnStepTimeoutCb, this));
}

#define WIFI_TEST_FIND_CHILD(Type, parent, idExpr) \
	(((parent)->FindChild((idExpr), 0) != NULL && \
	  (parent)->FindChild((idExpr), 0)->IsInherit(Type::TypeName())) \
	 ? static_cast<Type *>((parent)->FindChild((idExpr), 0)) : NULL)

void WifiApConnTestPageHandler::ScrollToStep(SceInt32 step)
{
	if (m_listView == NULL)
		return;
	ui::ListItem *item = NULL;
	switch (step) {
	case 1:
		item = WIFI_TEST_FIND_CHILD(ui::ListItem, m_listView, IDParam("id_obtain_ipaddress"));
		break;
	case 2:
		item = WIFI_TEST_FIND_CHILD(ui::ListItem, m_listView, IDParam("id_internet_conn"));
		break;
	case 3:
		item = WIFI_TEST_FIND_CHILD(ui::ListItem, m_listView, IDParam("id_psn_signin"));
		break;
	case 4:
		item = WIFI_TEST_FIND_CHILD(ui::ListItem, m_listView, IDParam("id_nat_type"));
		break;
	case 5:
		item = WIFI_TEST_FIND_CHILD(ui::ListItem, m_listView, IDParam("id_conn_speed_upload"));
		break;
	case 6:
		item = WIFI_TEST_FIND_CHILD(ui::ListItem, m_listView, IDParam("id_conn_speed_download"));
		break;
	case 8:
		item = WIFI_TEST_FIND_CHILD(ui::ListItem, m_listView, IDParam("predicted_speed_desc"));
		break;
	default:
		break;
	}
	if (item != NULL) {
		SceInt32 idx = item->GetCellIndex();
		if (idx > 0) {
			Timer *t = new Timer();
			t->InitTimer(300.0f, 0, 0, -1, NULL);
			m_listView->SetFocus(0, idx, (ui::ListView::FocusAlignType)2, t);
		}
	}
}

void WifiApConnTestPageHandler::RegisterNetCtlHandlers(void)
{
	WifiNetCtl::GetInstance()->SetEventHandler(new NetCtlEventAdapter(this, &WifiApConnTestPageHandler::OnAdhocEvent));
	WifiNetCtl::GetInstance()->SetInetHandler(new NetCtlEventAdapter(this, &WifiApConnTestPageHandler::OnInetEvent));
}

SceInt32 WifiApConnTestPageHandler::SetupLayoutWidgets(void)
{
	Plugin *plugin = wifiGetPlugin();
	if (plugin == NULL)
		return (SceInt32)0x80102300;
	ui::Widget *page = wifiGetCurrentPage();
	if (page == NULL)
		return (SceInt32)0x80102300;

	ui::Widget *lv = page->FindChild(IDParam(0x90531F74u), 0);
	if (lv != NULL && lv->IsInherit(ui::ListView::TypeName()))
		m_listView = (ui::ListView *)lv;
	if (m_listView == NULL)
		return (SceInt32)0x80102300;

	m_listView->EnableAnchor(true);
	math::v4 lvSize(960.0f, 256.0f, 0.0f, 0.0f);
	m_listView->SetSize(lvSize, NULL, 0x10004, 0, 0.0f, NULL, NULL);

	if (plugin->TemplateOpen(page, IDParam(0xAB3E69A5u), Plugin::TemplateOpenParam()) != 0)
		return (SceInt32)0x80102300;
	ui::Widget *line = page->FindChild(IDParam(0x0B088F26u), 0);
	if (line == NULL)
		return (SceInt32)0x80102300;
	if (plugin->TemplateOpen(page, IDParam(0x91226226u), Plugin::TemplateOpenParam()) != 0)
		return (SceInt32)0x80102300;
	ui::Widget *box = page->FindChild(IDParam(0x7BB6610Fu), 0);
	if (box != NULL && box->IsInherit(ui::Box::TypeName()))
		m_noticeBox = box;
	return (m_noticeBox != NULL) ? 0 : (SceInt32)0x80102300;
}

SceInt32 WifiApConnTestPageHandler::onPageOpen(const char *)
{
	WifiNetCtl *ctl = WifiNetCtl::GetInstance();
	SceInt32 ret;
	if (wifiIsEasySetupMode())
		ret = ctl->AcquireEthLock();
	else
		ret = ctl->SetNetIfaceMode((m_selectedApIdx >= 0) ? 1 : 2, 0);

	if (ret >= 0) {
		SetupLayoutWidgets();
		RegisterNetCtlHandlers();
		m_step = 1;
		ScrollToStep(1);

		bool adhocDisconnecting = false;
		if (ctl->m_adhocState >= 2 && ctl->m_adhocState <= 5) {
			ret = ctl->AdhocDisconnect();
			adhocDisconnecting = true;
		}
		if (ret >= 0 && !adhocDisconnecting) {
			ret = ctl->InetDisconnect();
			m_waitingDisconnect = (ret >= 0);
			if (ret >= 0)
				ctl->GetApConnectResult();
		}
	}

	if (ret != 0) {
		StopStepTimer();
		m_obtainIpDone = true;
		const wchar_t *s = wifiGetString(IDParam(0x2486D6FCu));
		if (s != NULL)
			m_obtainIp = s;
		UIManager::reloadElement("id_obtain_ipaddress", false);
		FinishTestUi();
		if (m_errorCode != (SceInt32)0x80102327 && !m_canceled) {
			m_errorCode = ret;
			ShowErrorDetail(ret);
		}
	}
	return 0;
}

SceInt32 WifiApConnTestPageHandler::onCheckVisible(const char *elementId, bool *visible)
{
	*visible = true;
	if (sce_paf_strcmp(elementId, "id_name") == 0 && m_isMobile)
		*visible = false;
	if (sce_paf_strcmp(elementId, "id_ssid") == 0) {
		if (m_connMode == 2 || m_isMobile || wifiIsPsSpotAvailable()) {
			*visible = false;
			return 0;
		}
	}
	if (m_hasNpAccount == 0 &&
	    (sce_paf_strcmp(elementId, "id_psn_signin") == 0 ||
	     sce_paf_strcmp(elementId, "id_nat_type") == 0 ||
	     sce_paf_strcmp(elementId, "id_conn_speed_download") == 0 ||
	     sce_paf_strcmp(elementId, "id_conn_speed_upload") == 0)) {
		*visible = false;
	}
	return 0;
}

static void setTestElementValue(void *element, const wstring &val)
{
	WifiEncodedStr utf8(val);
	SceAppSettings_736A13B1((Element *)element, utf8.GetString().c_str());
}

SceInt32 WifiApConnTestPageHandler::onGetValue(const char *elementId, void *value)
{
	if (sce_paf_strcmp(elementId, "id_name") == 0) {
		if (m_connMode == 2) {
			WifiEncodedStr lan(wifiGetString(IDParam(0xAA4C3F7Eu)));
			SceAppSettings_736A13B1((Element *)value, lan.GetString().c_str());
			return 0;
		}
		setTestElementValue(value, m_name);
	}
	if (sce_paf_strcmp(elementId, "id_ssid") == 0)
		setTestElementValue(value, m_ssid);
	if (sce_paf_strcmp(elementId, "id_obtain_ipaddress") == 0)
		setTestElementValue(value, m_obtainIp);
	if (sce_paf_strcmp(elementId, "id_internet_conn") == 0)
		setTestElementValue(value, m_internetConn);
	if (sce_paf_strcmp(elementId, "id_psn_signin") == 0)
		setTestElementValue(value, m_psnSignin);
	if (sce_paf_strcmp(elementId, "id_nat_type") == 0)
		setTestElementValue(value, m_natType);
	if (sce_paf_strcmp(elementId, "id_conn_speed_download") == 0)
		setTestElementValue(value, m_speedDown);
	if (sce_paf_strcmp(elementId, "id_conn_speed_upload") == 0)
		setTestElementValue(value, m_speedUp);
	return 0;
}

void WifiApConnTestPageHandler::AttachItemBusy(ui::Widget *item)
{
	Plugin *plugin = wifiGetPlugin();
	if (plugin == NULL || item == NULL)
		return;
	ui::Widget *val = item->FindChild(IDParam(0x4C5DFE96u), 0);
	if (val == NULL || !val->IsInherit(ui::Text::TypeName()))
		return;

	math::v4 valPos(45.0f, 12.0f, 0.0f, 0.0f);
	val->SetPos(valPos, NULL, 0x10000, 0, 0.0f, NULL, NULL);

	ui::Widget *w = plugin->CreateWidget(val, ui::BusyIndicator::TypeName(), IDParam("busy"), IDParam(0xE211CE05u));
	if (w == NULL || !w->IsInherit(ui::BusyIndicator::TypeName()))
		return;
	ui::BusyIndicator *busy = (ui::BusyIndicator *)w;
	math::v4 pos(-24.0f, -12.0f, 0.0f, 0.0f);
	math::v4 size(32.0f, 32.0f, 0.0f, 0.0f);
	busy->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
	busy->SetSize(size, NULL, 0x10004, 0, 0.0f, NULL, NULL);
	intrusive_ptr<graph::Surface> tex = plugin->GetTexture(IDParam(0xBA195A37u));
	busy->SetTexture(tex);
	if (ScePafMisc_C51EF81D() & 1) {
		math::v4 cur = busy->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		cur.set_y(cur.extract_y() - 3.0f);
		busy->SetPos(cur, NULL, 0x10000, 0, 0.0f, NULL, NULL);
	}
	busy->Start();
}

void WifiApConnTestPageHandler::RemoveItemBusy(ui::Widget *item)
{
	if (item->FindChild(IDParam("busy"), 0) != NULL) {
		ui::Widget *w = item->FindChild(IDParam("busy"), 0);
		if (w->IsInherit(ui::BusyIndicator::TypeName())) {
			ui::BusyIndicator *busy = (ui::BusyIndicator *)item->FindChild(IDParam("busy"), 0);
			if (busy != NULL) {
				ScePafWidget_4588699E(busy, NULL, 2, 0.0f, NULL);
				busy->Stop();
				busy->DestroyWidget();
			}
		}
	}
}

void WifiApConnTestPageHandler::AddNoticeText(ui::Widget *parent, const char *name, SceUInt32 msgHash, const wstring &text, bool altTemplate)
{
	Plugin *plugin = wifiGetPlugin();
	if (plugin == NULL || parent == NULL)
		return;
	SceUInt32 tmplHash = altTemplate ? 0xDBC0F3A0u : 0x2EE038A9u;
	if (plugin->TemplateOpen(parent, IDParam(tmplHash), Plugin::TemplateOpenParam()) != 0)
		return;
	ui::Widget *child = parent->FindChild(IDParam(0x4CE8E4B5u), 0);
	if (child == NULL)
		return;
	if (!text.empty()) {
		((ui::Text *)child)->SetString(text);
	} else if (msgHash != 0) {
		const wchar_t *s = wifiGetString(IDParam(msgHash));
		((ui::Text *)child)->SetString(wstring(s != NULL ? s : L""));
	}
	(void)name;
}

SceInt32 WifiApConnTestPageHandler::onElementCreated(const char *elementId, void *element)
{
	ui::Widget *widget = (ui::Widget *)element;
	if (sce_paf_strcmp(elementId, "predicted_speed_desc") == 0 && m_hasNpAccount != 0) {
		wstring empty;
		AddNoticeText(widget, "notice_desc", 0x5A46D2FCu, empty, false);
	}
	if (sce_paf_strcmp(elementId, "id_obtain_ipaddress") == 0) {
		if (m_obtainIpDone)
			RemoveItemBusy(widget);
		else if (m_step == 1)
			AttachItemBusy(widget);
	}
	if (sce_paf_strcmp(elementId, "id_internet_conn") == 0) {
		if (m_internetDone)
			RemoveItemBusy(widget);
		else if (m_step == 2)
			AttachItemBusy(widget);
	}
	if (sce_paf_strcmp(elementId, "id_psn_signin") == 0) {
		if (m_psnDone)
			RemoveItemBusy(widget);
		else if (m_step == 3)
			AttachItemBusy(widget);
		if (ScePafMisc_C51EF81D() & 1) {
			ui::Text *t = WIFI_TEST_FIND_CHILD(ui::Text, widget, IDParam("", 0x2FBCDEAEu));
			if (t != NULL) {
				t->SetStyleAttribute((graph::TextStyleAttribute)14, 0, 0, false);
				t->SetLayoutAttribute((graph::TextLayoutAttribute)18, false);
			}
		}
	}
	if (sce_paf_strcmp(elementId, "id_nat_type") == 0) {
		if (m_natDone)
			RemoveItemBusy(widget);
		else if (m_step == 4)
			AttachItemBusy(widget);
	}
	if (sce_paf_strcmp(elementId, "id_conn_speed_download") == 0) {
		if (m_downloadDone)
			RemoveItemBusy(widget);
		else if (m_step == 6)
			AttachItemBusy(widget);
		if (wifiGetPlugin()->m_locale == 4) {
			ui::Text *t = WIFI_TEST_FIND_CHILD(ui::Text, widget, IDParam("", 0x2FBCDEAEu));
			if (t != NULL)
				scePafWidgetSetFontSize(t, 26.0f, (graph::TextStyleAttribute)1, 0, 0);
		}
		if ((ScePafMisc_C51EF81D() & 1) &&
		    (wifiGetPlugin()->m_locale == 14 || wifiGetPlugin()->m_locale == 4 ||
		     wifiGetPlugin()->m_locale == 13)) {
			ui::Text *t = WIFI_TEST_FIND_CHILD(ui::Text, widget, IDParam("", 0x2FBCDEAEu));
			if (t != NULL) {
				t->SetStyleAttribute((graph::TextStyleAttribute)14, 0, 0, false);
				t->SetLayoutAttribute((graph::TextLayoutAttribute)18, false);
			}
		}
	}
	if (sce_paf_strcmp(elementId, "id_conn_speed_upload") == 0) {
		if (m_uploadDone)
			RemoveItemBusy(widget);
		else if (m_step == 5)
			AttachItemBusy(widget);
		if (wifiGetPlugin()->m_locale == 4) {
			ui::Text *t = WIFI_TEST_FIND_CHILD(ui::Text, widget, IDParam("", 0x2FBCDEAEu));
			if (t != NULL)
				scePafWidgetSetFontSize(t, 26.0f, (graph::TextStyleAttribute)1, 0, 0);
		}
		if ((ScePafMisc_C51EF81D() & 1) &&
		    (wifiGetPlugin()->m_locale == 14 || wifiGetPlugin()->m_locale == 4 ||
		     wifiGetPlugin()->m_locale == 13)) {
			ui::Text *t = WIFI_TEST_FIND_CHILD(ui::Text, widget, IDParam("", 0x2FBCDEAEu));
			if (t != NULL) {
				t->SetStyleAttribute((graph::TextStyleAttribute)14, 0, 0, false);
				t->SetLayoutAttribute((graph::TextLayoutAttribute)18, false);
			}
		}
	}
	if (sce_paf_strcmp(elementId, s_okButtonId) == 0)
		UIManager::setFooterButtonStatus(0, s_okButtonId);
	return 0;
}

SceInt32 WifiApConnTestPageHandler::onElementSelect(const char *elementId, const char *, void *)
{
	m_canceled = true;
	WifiNetCtl *ctl = WifiNetCtl::GetInstance();
	if (sce_paf_strcmp(elementId, s_okButtonId) == 0) {
		RegisterNetCtlHandlers();
		SceInt32 ret = ctl->InetDisconnect();
		m_waitingDisconnect = (ret >= 0);
		if (ret < 0) {
			ctl->ClearInetHandler();
			ctl->ClearEventHandler();
			return 0;
		}
		UIManager::setFooterButtonStatus(2, s_okButtonId);
		return (SceInt32)0x8010084C;
	}
	if (sce_paf_strcmp(elementId, s_cancelButtonId) == 0) {
		StopStepTimer();
		if (m_step != 6 && m_step != 5)
			common::MainThreadCallList::Unregister(OnMainThreadTickCb, this);

		if (m_httpJob != NULL && m_httpJobDone == 0) {
			m_httpJob->Cancel();
		} else if (m_npJob != NULL && m_npJobDone == 0) {
			m_npJob->AbortAndCancel();
		} else if (m_uploadDone && m_downloadDone) {
			RegisterNetCtlHandlers();
			SceInt32 ret = ctl->InetDisconnect();
			m_waitingDisconnect = (ret >= 0);
			if (ret < 0) {
				ctl->ClearInetHandler();
				ctl->ClearEventHandler();
				return 0;
			}
		} else {
			ctl->AbortBandwidthTest();
		}
		UIManager::setFooterButtonStatus(2, s_cancelButtonId);
	}
	return (SceInt32)0x8010084C;
}

void WifiApConnTestPageHandler::ResetResultStrings(void)
{
	const wchar_t *none = wifiGetString(IDParam(0xAF471967u));
	m_name = none;
	m_ssid = none;
	m_obtainIp = none;
	m_internetConn = none;
	m_psnSignin = none;
	m_natType = none;
	m_speedDown = none;
	m_speedUp = none;
}

void WifiApConnTestPageHandler::onInit(void)
{
	ResetResultStrings();
	WifiNetCtl *ctl = WifiNetCtl::GetInstance();
	SceUInt32 buf[64];
	sce_paf_memset(buf, 0, sizeof(buf));
	if (ctl->GetInfo(2, buf) == 0)
		m_isMobile = (buf[0] == 2);

	if (wifiGetSelectedSavedApIndex(&m_selectedApIdx) >= 0 && m_selectedApIdx >= 0) {
		m_connMode = 1;
	} else {
		m_selectedApIdx = -1;
		if (wifiIsEasySetupMode()) {
			m_connMode = 2;
		} else {
			sce_paf_memset(buf, 0, sizeof(buf));
			if (ctl->GetInfo(2, buf) == 0) {
				if (buf[0] == 0)
					m_connMode = 1;
				else if (buf[0] == 1)
					m_connMode = 2;
				else if (buf[0] == 2)
					m_connMode = 3;
			}
		}
	}
	ctl->SetAllEventsEnabled();
	if (ctl->CheckNpSignin(&m_hasNpAccount) < 0)
		m_hasNpAccount = 0;
}

SceInt32 WifiApConnTestPageHandler::StartNpSigninJob(void)
{
	if (m_canceled)
		return 0;
	m_npJob = new WifiSettingsNpGetTicketJob(OnNpSigninDoneCb, this);
	if (m_npJob == NULL)
		return -1;
	m_npJobDone = 0;
	common::SharedPtr<job::JobItem> sp(m_npJob);
	WifiJobQueueMgr::GetInstance()->GetQueue(1)->Enqueue(sp);
	m_npJobDone = 0;
	return 0;
}

void WifiApConnTestPageHandler::OnNpSigninDoneCb(SceInt32 result, void *userData)
{
	WifiApConnTestPageHandler *self = (WifiApConnTestPageHandler *)userData;
	self->m_npJobDone = 1;
	WifiNetCtl *ctl = WifiNetCtl::GetInstance();
	if (self->m_canceled) {
		self->RegisterNetCtlHandlers();
		self->m_waitingDisconnect = (ctl->InetDisconnect() >= 0);
		return;
	}
	self->m_psnDone = true;
	if (self->m_errorCode == (SceInt32)0x80102327) {
		const wchar_t *s = wifiGetString(IDParam(0x2486D6FCu));
		if (s != NULL)
			self->m_psnSignin = s;
		self->m_step = 8;
		UIManager::reloadElement("id_psn_signin", false);
		return;
	}
	if (self->m_npTimedOut) {
		const wchar_t *s = wifiGetString(IDParam(0x2486D6FCu));
		if (s != NULL)
			self->m_psnSignin = s;
		UIManager::reloadElement("id_psn_signin", false);
		self->FinishTestUi();
		if (self->m_errorCode != (SceInt32)0x80102327 && !self->m_canceled) {
			self->m_errorCode = (SceInt32)0x80102324;
			self->ShowErrorDetail((SceInt32)0x80102324);
		}
		return;
	}
	self->StopStepTimer();
	if (result != 0) {
		const wchar_t *s = wifiGetString(IDParam(0x2486D6FCu));
		if (s != NULL)
			self->m_psnSignin = s;
		UIManager::reloadElement("id_psn_signin", false);
		self->FinishTestUi();
		if (self->m_errorCode != (SceInt32)0x80102327 && !self->m_canceled) {
			self->m_errorCode = result;
			self->ShowErrorDetail(result);
		}
		return;
	}
	const wchar_t *ok = wifiGetString(IDParam(0x491D8A5Au));
	if (ok != NULL)
		self->m_psnSignin = ok;
	UIManager::reloadElement("id_psn_signin", false);
	self->m_natDone = false;
	self->m_step = 4;
	self->ScrollToStep(4);
	const wchar_t *chk = wifiGetString(IDParam(0x5E258065u));
	if (chk != NULL)
		self->m_natType = chk;
	UIManager::reloadElement("id_nat_type", false);
	self->StartStepTimer();
}

SceInt32 WifiApConnTestPageHandler::StartHttpJob(void)
{
	if (m_canceled)
		return 0;
	m_httpJob = new HttpConnectionJob(this);
	if (m_httpJob == NULL)
		return WIFI_ERR_NO_MEMORY;
	m_httpJobDone = 0;
	common::SharedPtr<job::JobItem> sp(m_httpJob);
	WifiJobQueueMgr::GetInstance()->GetQueue(1)->Enqueue(sp);
	return 0;
}

SceInt32 WifiApConnTestPageHandler::RunHttpCheck(void)
{
	class HttpCancelChecker : public StateCheck {
	public:
		explicit HttpCancelChecker(WifiApConnTestPageHandler *owner) : m_owner(owner) {}
		virtual ~HttpCancelChecker() {}
		virtual int IsReady() { return m_owner->m_testModeFlags != 0; }
	private:
		WifiApConnTestPageHandler *m_owner;
	};

	http::Client::Param param;
	http::Client client(param);
	http::Transaction trans(client);
	HttpCancelChecker cancelChecker(this);

	string url("http://static.dl.playstation.net/networktest/get_2m");
	SceInt32 ret = ScePafMisc_A86A5D0E(&trans, url.c_str(), "GET", &cancelChecker);
	if (ret != 0)
		return ret;
	ret = trans.SendRequest(NULL, 0);
	if (ret != 0)
		return ret;
	SceInt32 status = 0;
	ret = trans.GetStatusCode(status);
	if (ret == 0 && status != 200)
		ret = (SceInt32)0x80102328;
	return ret;
}

void WifiApConnTestPageHandler::BeginNpSigninStep(void)
{
	SceInt32 ret = StartNpSigninJob();
	if (ret == 0) {
		m_psnDone = false;
		m_step = 3;
		ScrollToStep(3);
		StartStepTimer();
		const wchar_t *s = wifiGetString(IDParam(0x5E258065u));
		if (s != NULL)
			m_psnSignin = s;
		UIManager::reloadElement("id_psn_signin", false);
		return;
	}
	if (ret < 0) {
		m_psnDone = true;
		const wchar_t *s = wifiGetString(IDParam(0x2486D6FCu));
		if (s != NULL)
			m_psnSignin = s;
		UIManager::reloadElement("id_psn_signin", false);
		if (m_errorCode != (SceInt32)0x80102327 && !m_canceled) {
			m_errorCode = ret;
			ShowErrorDetail(ret);
		}
		m_canceled = true;
		FinishTestUi();
	}
}

void WifiApConnTestPageHandler::OnHttpCheckDone(SceInt32 result)
{
	m_httpJobDone = 1;
	WifiNetCtl *ctl = WifiNetCtl::GetInstance();
	if (m_canceled) {
		RegisterNetCtlHandlers();
		m_waitingDisconnect = (ctl->InetDisconnect() >= 0);
		return;
	}
	if (m_errorCode == (SceInt32)0x80102327) {
		m_step = 8;
		const wchar_t *s = wifiGetString(IDParam(0x2486D6FCu));
		if (s != NULL)
			m_internetConn = s;
	} else if (result >= 0) {
		const wchar_t *s = wifiGetString(IDParam(0x491D8A5Au));
		if (s != NULL)
			m_internetConn = s;
		if (m_hasNpAccount != 0) {
			BeginNpSigninStep();
		} else {
			SetStatusMessageId(0x648AF0AFu);
			FinishTestUi();
		}
	} else {
		const wchar_t *s = wifiGetString(IDParam(0x2486D6FCu));
		if (s != NULL)
			m_internetConn = s;
		FinishTestUi();
		if (m_errorCode != (SceInt32)0x80102327 && !m_canceled) {
			m_errorCode = result;
			ShowErrorDetail(result);
		}
	}
	m_internetDone = true;
	UIManager::reloadElement("id_internet_conn", false);
}

void WifiApConnTestPageHandler::BeginHttpCheckStep(void)
{
	SceInt32 ret = StartHttpJob();
	if (ret == 0) {
		m_internetDone = false;
		m_step = 2;
		ScrollToStep(2);
		const wchar_t *s = wifiGetString(IDParam(0x5E258065u));
		if (s != NULL)
			m_internetConn = s;
		UIManager::reloadElement("id_internet_conn", false);
		return;
	}
	if (ret < 0) {
		m_internetDone = true;
		const wchar_t *s = wifiGetString(IDParam(0x2486D6FCu));
		if (s != NULL)
			m_internetConn = s;
		UIManager::reloadElement("id_internet_conn", false);
		if (m_errorCode != (SceInt32)0x80102327 && !m_canceled) {
			m_errorCode = ret;
			ShowErrorDetail(ret);
		}
		m_canceled = true;
		FinishTestUi();
	}
}

SceInt32 WifiApConnTestPageHandler::ConnectWiredConfig(void)
{
	WifiNetRegConfig netCfg;
	WifiNetActiveConfig tmpCfg;
	sce_paf_memset(&netCfg, 0, sizeof(netCfg));
	sce_paf_memset(&tmpCfg, 0, sizeof(tmpCfg));
	tmpCfg.device = 1;
	netCfg.device = 1;

	SceInt32 mtu = 0;
	SceInt32 ret = wifiRegGetInt("/CONFIG/NET/ETH", "/COMMON/mtu", &mtu);
	if (ret != 0)
		return ret;
	netCfg.mtu = mtu;
	tmpCfg.mtu = mtu;

	SceInt32 ipCfg = 0;
	ret = wifiRegGetInt("/CONFIG/NET/ETH", "/IP/ip_config", &ipCfg);
	if (ret != 0)
		return ret;
	netCfg.ipConfig = ipCfg;
	tmpCfg.ipConfig = ipCfg;

	if (ipCfg == 0) {
		ret = wifiRegGetStr("/CONFIG/NET/ETH", "/IP/dhcp_hostname", tmpCfg.dhcpHostname, 256);
		if (ret != 0)
			return ret;
		sce_paf_memcpy(netCfg.dhcpHostname, tmpCfg.dhcpHostname, 256);
	} else if (ipCfg == 1) {
		ret = wifiRegGetStr("/CONFIG/NET/ETH", "/IP/ip_address", tmpCfg.ipAddress, 16);
		if (ret != 0)
			return ret;
		sce_paf_memcpy(netCfg.ipAddress, tmpCfg.ipAddress, 16);
		ret = wifiRegGetStr("/CONFIG/NET/ETH", "/IP/netmask", tmpCfg.netmask, 16);
		if (ret != 0)
			return ret;
		sce_paf_memcpy(netCfg.netmask, tmpCfg.netmask, 16);
		ret = wifiRegGetStr("/CONFIG/NET/ETH", "/IP/default_route", tmpCfg.defaultRoute, 16);
		if (ret != 0)
			return ret;
		sce_paf_memcpy(netCfg.defaultRoute, tmpCfg.defaultRoute, 16);
	} else if (ipCfg == 2) {
		ret = wifiRegGetStr("/CONFIG/NET/ETH", "/IP/auth_name", tmpCfg.authName, 128);
		if (ret != 0)
			return ret;
		sce_paf_memcpy(netCfg.authName, tmpCfg.authName, 128);
		ret = wifiRegGetStr("/CONFIG/NET/ETH", "/IP/auth_key", tmpCfg.authKey, 128);
		if (ret != 0)
			return ret;
		sce_paf_memcpy(netCfg.authKey, tmpCfg.authKey, 128);
	}

	SceInt32 dnsFlag = 0;
	ret = wifiRegGetInt("/CONFIG/NET/ETH", "/IP/dns_flag", &dnsFlag);
	if (ret != 0)
		return ret;
	netCfg.dnsFlag = dnsFlag;
	tmpCfg.dnsFlag = dnsFlag;

	if (dnsFlag == 1 || ipCfg == 1) {
		ret = wifiRegGetStr("/CONFIG/NET/ETH", "/IP/primary_dns", tmpCfg.primaryDns, 16);
		if (ret != 0)
			return ret;
		sce_paf_memcpy(netCfg.primaryDns, tmpCfg.primaryDns, 16);
		ret = wifiRegGetStr("/CONFIG/NET/ETH", "/IP/secondary_dns", tmpCfg.secondaryDns, 16);
		if (ret != 0)
			return ret;
		sce_paf_memcpy(netCfg.secondaryDns, tmpCfg.secondaryDns, 16);
	}

	SceInt32 proxyFlag = 0;
	ret = wifiRegGetInt("/CONFIG/NET/ETH", "/APP/http_proxy_flag", &proxyFlag);
	if (ret != 0)
		return ret;
	netCfg.httpProxyFlag = proxyFlag;
	tmpCfg.httpProxyFlag = proxyFlag;

	if (proxyFlag == 1) {
		ret = wifiRegGetStr("/CONFIG/NET/ETH", "/APP/http_proxy_server", tmpCfg.httpProxyServer, 256);
		if (ret != 0)
			return ret;
		sce_paf_memcpy(netCfg.httpProxyServer, tmpCfg.httpProxyServer, 256);
		SceInt32 proxyPort = 0;
		ret = wifiRegGetInt("/CONFIG/NET/ETH", "/APP/http_proxy_port", &proxyPort);
		if (ret != 0)
			return ret;
		netCfg.httpProxyPort = proxyPort;
		tmpCfg.httpProxyPort = proxyPort;
	}

	ret = wifiNetCtlNotifyConfigDeleted((SceInt32)&netCfg);
	if (ret == 0)
		ret = WifiNetCtl::GetInstance()->ConnectByTempConfig(&tmpCfg);
	return ret;
}

wstring WifiApConnTestPageHandler::FormatSpeed(float bps)
{
	wstring out;
	wchar_t num[16];
	sce_paf_memset(num, 0, sizeof(num));

	if (bps > 1000000.0f) {
		sce_paf_swprintf(num, 16, L"%0.01f", (double)(bps / 1000000.0f));
		formatPercent1(out, wifiGetString(IDParam(0x7D3C5C5Au)), num);
	} else if (bps > 0.0f) {
		sce_paf_swprintf(num, 16, L"%0.01f", (double)(bps / 1000.0f));
		formatPercent1(out, wifiGetString(IDParam(0x47630BD7u)), num);
	} else {
		const wchar_t *s = wifiGetString(IDParam(0x2486D6FCu));
		if (s != NULL)
			out = s;
	}
	return out;
}

SceInt32 WifiApConnTestPageHandler::StartBandwidthStep(SceInt32 step)
{
	if (m_canceled)
		return 0;

	WifiNetCtl *ctl = WifiNetCtl::GetInstance();
	SceInt32 ret;
	if (step == 6) {
		ret = ctl->InitBandwidthTest((void *)96, NULL);
		if (ret >= 0) {
			m_downloadDone = false;
			m_lastBwState = -1;
			m_step = 6;
			ScrollToStep(6);
			const wchar_t *s = wifiGetString(IDParam(0x5E258065u));
			if (s != NULL)
				m_speedDown = s;
			UIManager::reloadElement("id_conn_speed_download", false);
			StartStepTimer();
		} else {
			const wchar_t *s = wifiGetString(IDParam(0x2486D6FCu));
			if (s != NULL)
				m_speedDown = s;
			UIManager::reloadElement("id_conn_speed_download", false);
			FinishTestUi();
			if (m_errorCode != (SceInt32)0x80102327 && !m_canceled) {
				m_errorCode = ret;
				ShowErrorDetail(ret);
			}
		}
	} else {
		ret = ctl->StartBandwidthTest((void *)96, NULL);
		if (ret >= 0) {
			m_uploadDone = false;
			m_lastBwState = -1;
			m_step = 5;
			ScrollToStep(5);
			const wchar_t *s = wifiGetString(IDParam(0x5E258065u));
			if (s != NULL)
				m_speedUp = s;
			UIManager::reloadElement("id_conn_speed_upload", false);
			StartStepTimer();
		} else {
			const wchar_t *s = wifiGetString(IDParam(0x2486D6FCu));
			if (s != NULL)
				m_speedUp = s;
			UIManager::reloadElement("id_conn_speed_upload", false);
			FinishTestUi();
			if (m_errorCode != (SceInt32)0x80102327 && !m_canceled) {
				m_errorCode = ret;
				ShowErrorDetail(ret);
			}
		}
	}
	if (ret < 0)
		ScrollToStep(8);
	return 0;
}

SceInt32 WifiApConnTestPageHandler::PollNatType(bool *failed)
{
	SceUInt32 natInfo[10];
	sce_paf_memset(natInfo, 0, sizeof(natInfo));
	natInfo[0] = sizeof(natInfo);

	SceInt32 ret = WifiNetCtl::GetInstance()->GetNatTypeInfo(natInfo);
	if (ret != 0)
		return ret;

	SceInt32 natType = (SceInt32)natInfo[4];
	if (natType <= 1 || natType > 5)
		return ret;

	if (natType == 2) {
		const wchar_t *s = wifiGetString(IDParam(0x2486D6FCu));
		if (s != NULL)
			m_natType = s;
		UIManager::reloadElement("id_nat_type", false);
		SceInt32 errCode = 0;
		if (wifiNetCtlGetConnError() >= 0) {
			if (m_errorCode != (SceInt32)0x80102327 && !m_canceled) {
				m_errorCode = errCode;
				ShowErrorDetail(errCode);
			}
		}
		FinishTestUi();
		*failed = true;
	} else if (natType == 3) {
		formatPercent1(m_natType, wifiGetString(IDParam(0xE1E9CDFAu)), L"1");
	} else if (natType == 4) {
		formatPercent1(m_natType, wifiGetString(IDParam(0xE1E9CDFAu)), L"2");
	} else if (natType == 5) {
		formatPercent1(m_natType, wifiGetString(IDParam(0xE1E9CDFAu)), L"3");
		ShowNatType3Notice();
	}

	StopStepTimer();
	if (!*failed && natInfo[8] == 0)
		ShowNoIpFragmentsNotice();
	m_natDone = true;
	UIManager::reloadElement("id_nat_type", false);
	return ret;
}

void WifiApConnTestPageHandler::PollSsid(void)
{
	SceUInt32 buf[64];
	sce_paf_memset(buf, 0, sizeof(buf));
	WifiNetCtl *ctl = WifiNetCtl::GetInstance();
	if (ctl->GetInfo(2, buf) == 0 && buf[0] == 0 && ctl->GetInfo(7, buf) == 0) {
		WifiEncodedStr s((const char *)buf);
		m_ssid = s.GetWString();
		m_ssidLoaded = true;
		if (m_step == 1) {
			WifiEncodedStr ssidUtf8(m_ssid);
			if (sce_paf_strncmp(ssidUtf8.GetString().c_str(), "attwifi", sce_paf_strlen("attwifi")) == 0) {
				StopStepTimer();
				StartStepTimer();
			}
		}
		UIManager::reloadElement("id_ssid", false);
	}
}

void WifiApConnTestPageHandler::PollConfName(void)
{
	char buf[256];
	sce_paf_memset(buf, 0, sizeof(buf));
	if (WifiNetCtl::GetInstance()->GetInfo(1, buf) == 0 && sce_paf_strlen(buf) != 0) {
		WifiEncodedStr s(buf);
		m_name = s.GetWString();
		m_nameLoaded = true;
		UIManager::reloadElement("id_name", false);
	}
}

void WifiApConnTestPageHandler::OnMainThreadTickCb(void *userData)
{
	WifiApConnTestPageHandler *self = (WifiApConnTestPageHandler *)userData;
	WifiNetCtl *ctl = WifiNetCtl::GetInstance();

	if (!self->m_isMobile) {
		SceUInt32 buf[64];
		sce_paf_memset(buf, 0, sizeof(buf));
		if (ctl->GetInfo(2, buf) == 0) {
			if (buf[0] == 2) {
				self->m_isMobile = true;
				UIManager::reloadElement("id_name", false);
				UIManager::reloadElement("id_ssid", false);
			} else {
				self->m_isMobile = false;
			}
		}
	}

	if (self->m_selectedApIdx >= 0) {
		self->m_connMode = 1;
	} else if (wifiIsEasySetupMode()) {
		self->m_connMode = 2;
	} else {
		SceUInt32 buf[64];
		sce_paf_memset(buf, 0, sizeof(buf));
		if (ctl->GetInfo(2, buf) == 0) {
			if (buf[0] == 0)
				self->m_connMode = 1;
			else if (buf[0] == 1)
				self->m_connMode = 2;
			else if (buf[0] == 2)
				self->m_connMode = 3;
		}
	}

	if (self->m_connMode == 2) {
		if (!self->m_nameLoaded) {
			UIManager::reloadElement("id_name", false);
			self->m_nameLoaded = true;
		}
		if (!self->m_ssidLoaded) {
			UIManager::reloadElement("id_ssid", false);
			self->m_ssidLoaded = true;
		}
	}

	switch (self->m_step) {
	case 1:
		if (!self->m_isMobile) {
			if (!self->m_nameLoaded)
				self->PollConfName();
			if (!self->m_ssidLoaded)
				self->PollSsid();
		}
		{
			SceInt32 state = -1;
			if (wifiNetCtlInetGetState(&state) >= 0 && state >= 2 &&
			    self->m_lastInetState != state) {
				self->m_lastInetState = state;
				if (state == 2) {
					self->m_ipPhase = 2;
					self->SetStatusMessageId(0xC692B45Cu);
				} else if (state == 3) {
					self->m_ipPhase = 4;
					self->SetStatusMessageId(0xDF322BF4u);
				} else if (state == 4) {
					self->m_ipPhase = 5;
				}
			}
		}
		break;

	case 4:
		if (!self->m_natDone) {
			if (self->m_errorCode == (SceInt32)0x80102327) {
				self->m_step = 8;
				self->m_natDone = true;
				self->m_natType = wifiGetString(IDParam("", 0x2486D6FCu));
				UIManager::reloadElement("id_nat_type", false);
			} else {
				bool failed = false;
				SceInt32 ret = self->PollNatType(&failed);
				if (ret >= 0) {
					if (self->m_natDone) {
						if (failed)
							self->m_canceled = true;
						else
							self->StartBandwidthStep(6);
					}
				} else {
					self->m_natDone = true;
					self->m_natType = wifiGetString(IDParam("", 0x2486D6FCu));
					UIManager::reloadElement("id_nat_type", false);
					if (self->m_errorCode != (SceInt32)0x80102327 && !self->m_canceled) {
						self->m_errorCode = ret;
						self->ShowErrorDetail(ret);
					}
					self->FinishTestUi();
					self->m_canceled = true;
				}
			}
		}
		break;

	case 6:
		if (!self->m_downloadDone) {
			SceInt32 st = ctl->GetBandwidthTestStatus();
			if (st >= 0 && self->m_lastBwState != st) {
				self->m_lastBwState = st;
				if (st == 2) {
					self->m_downloadDone = true;
					WifiConnTestBandwidthResult res;
					sce_paf_memset(&res, 0, sizeof(res));
					ctl->ShutdownBandwidthTest(&res);
					if (self->m_canceled) {
						self->RegisterNetCtlHandlers();
						self->m_waitingDisconnect = (ctl->InetDisconnect() >= 0);
					} else {
						self->StopStepTimer();
						if (self->m_errorCode == (SceInt32)0x80102327) {
							self->m_step = 8;
							self->m_speedDown = wifiGetString(IDParam("", 0x2486D6FCu));
							self->ScrollToStep(8);
							self->FinishTestUi();
						} else if (res.errorCode < 0 && res.speedBps == 0.0f) {
							self->m_speedDown = wifiGetString(IDParam("", 0x2486D6FCu));
							if (self->m_errorCode >= 0) {
								if (!self->m_canceled) {
									self->m_errorCode = res.errorCode;
									self->ShowErrorDetail(res.errorCode);
								}
							} else if (self->m_errorCode != (SceInt32)0x80102327 && !self->m_canceled) {
								self->ShowErrorDetail(self->m_errorCode);
							}
							self->ScrollToStep(8);
							self->FinishTestUi();
						} else {
							self->m_speedDown = self->FormatSpeed(res.speedBps);
							self->StartBandwidthStep(5);
						}
						UIManager::reloadElement("id_conn_speed_download", false);
					}
				}
			}
		}
		break;

	case 5:
		if (!self->m_uploadDone) {
			SceInt32 st = ctl->GetBandwidthTestStatus();
			if (st >= 0 && self->m_lastBwState != st) {
				self->m_lastBwState = st;
				if (st == 2) {
					self->m_uploadDone = true;
					WifiConnTestBandwidthResult res;
					sce_paf_memset(&res, 0, sizeof(res));
					ctl->ShutdownBandwidthTest(&res);
					if (self->m_canceled) {
						self->RegisterNetCtlHandlers();
						self->m_waitingDisconnect = (ctl->InetDisconnect() >= 0);
					} else {
						self->StopStepTimer();
						if (self->m_errorCode == (SceInt32)0x80102327) {
							self->m_speedUp = wifiGetString(IDParam("", 0x2486D6FCu));
						} else if (res.errorCode >= 0) {
							self->m_speedUp = self->FormatSpeed(res.speedBps);
							self->SetStatusMessageId(0x648AF0AFu);
						} else {
							self->m_speedUp = wifiGetString(IDParam("", 0x2486D6FCu));
							if (self->m_errorCode >= 0) {
								if (!self->m_canceled) {
									self->m_errorCode = res.errorCode;
									self->ShowErrorDetail(res.errorCode);
								}
							} else if (self->m_errorCode != (SceInt32)0x80102327 && !self->m_canceled) {
								self->ShowErrorDetail(self->m_errorCode);
							}
						}
						UIManager::reloadElement("id_conn_speed_upload", false);
						self->ScrollToStep(8);
						self->m_step = 8;
						self->FinishTestUi();
					}
				}
			}
		}
		break;

	default:
		break;
	}
}

void WifiApConnTestPageHandler::OnStepTimeoutCb(SceInt32, ui::Handler *, ui::Event *, void *userData)
{
	WifiApConnTestPageHandler *self = (WifiApConnTestPageHandler *)userData;
	WifiNetCtl *ctl = WifiNetCtl::GetInstance();
	ctl->ClearInetHandler();
	ctl->ClearEventHandler();

	SceInt32 errCode = 0;
	switch (self->m_step) {
	case 3:
		self->m_npTimedOut = true;
		if (self->m_npJob != NULL && self->m_npJobDone == 0)
			self->m_npJob->AbortAndCancel();
		return;
	case 1:
		self->m_obtainIpDone = true;
		{
			const wchar_t *s = wifiGetString(IDParam(0x2486D6FCu));
			if (s != NULL)
				self->m_obtainIp = s;
		}
		if (self->m_ipPhase == 2) {
			errCode = (SceInt32)0x80102320;
		} else if (self->m_ipPhase == 4) {
			WifiApInfo *ap = wifiGetSelectedSavedAp();
			errCode = (ap != NULL && ap->security == 1) ? (SceInt32)0x80102322 : (SceInt32)0x80102321;
		} else {
			errCode = (SceInt32)0x80102320;
		}
		UIManager::reloadElement("id_obtain_ipaddress", false);
		return;
	case 4:
		self->m_natDone = true;
		{
			const wchar_t *s = wifiGetString(IDParam(0x2486D6FCu));
			if (s != NULL)
				self->m_natType = s;
		}
		UIManager::reloadElement("id_nat_type", false);
		return;
	case 5:
	case 6:
		ctl->AbortBandwidthTest();
		self->m_errorCode = (SceInt32)0x80102326;
		return;
	default:
		self->FinishTestUi();
		if (self->m_errorCode != (SceInt32)0x80102327 && !self->m_canceled) {
			self->m_errorCode = errCode;
			self->ShowErrorDetail(errCode);
		}
		return;
	}
}

SceInt32 WifiApConnTestPageHandler::CheckApConnectDetail(void)
{
	WifiConnTestApResult apRes;
	sce_paf_memset(&apRes, 0, sizeof(apRes));
	SceInt32 ret = wifiNetCtlGetConnTestResult(&apRes);
	if (ret != 0) {
		if (m_errorCode != (SceInt32)0x80102327 && !m_canceled) {
			m_errorCode = ret;
			ShowErrorDetail(ret);
		}
		return ret;
	}
	if (apRes.hasCustomError != 0) {
		wstring msg;
		if (apRes.responseCode == 100) {
			msg = L"Your credentials were not recognized. Please contact AT&T Mobility Customer Care 1-800-331-0500";
		} else if (apRes.responseCode == 102 || apRes.responseCode == 255) {
			msg = L"Please contact AT&T Mobility Customer Care 1-800-331-0500";
		} else {
			char buf[256];
			sce_paf_memset(buf, 0, sizeof(buf));
			sce_paf_snprintf(buf, sizeof(buf),
				"Please contact AT&T Mobility Customer Care 1-800-331-0500\n(Response Code: %d)",
				apRes.responseCode);
			WifiEncodedStr s(buf);
			msg = s.GetWString().c_str();
		}
		SetStatusText(msg);
		return -1;
	}
	if (apRes.errorCode < 0 && m_errorCode != (SceInt32)0x80102327 && !m_canceled) {
		m_errorCode = apRes.errorCode;
		ShowErrorDetail(apRes.errorCode);
	}
	return apRes.errorCode;
}

void WifiApConnTestPageHandler::OnInetEvent(SceInt32 eventType, SceInt32)
{
	WifiNetCtl *ctl = WifiNetCtl::GetInstance();
	switch (eventType) {
	case 3:
		if (!m_waitingDisconnect)
			return;
		m_waitingDisconnect = false;
		m_ipPhase = 1;
		if (m_canceled) {
			ctl->GetConnTestResult();
			if (wifiIsFromSubPage())
				UIManager::backToPage("network_settings", false);
			else
				wifiBackToMainPage();
			return;
		}
		m_obtainIpDone = false;
		{
			SceInt32 ret;
			if (wifiIsEasySetupMode()) {
				ret = ConnectWiredConfig();
			} else {
				WifiApInfo *ap = wifiGetSelectedSavedAp();
				if (ap != NULL)
					ret = ctl->ConnectByIndex(ap->confIndex);
				else
					ret = ctl->RunIcmCheck();
			}
			if (ret != 0) {
				m_step = 8;
				m_ipPhase = 6;
				m_obtainIpDone = true;
				const wchar_t *s = wifiGetString(IDParam(0x2486D6FCu));
				if (s != NULL)
					m_obtainIp = s;
				UIManager::reloadElement("id_obtain_ipaddress", false);
				FinishTestUi();
				if (m_errorCode != (SceInt32)0x80102327 && !m_canceled) {
					m_errorCode = ret;
					ShowErrorDetail(ret);
				}
			} else {
				StartStepTimer();
				common::MainThreadCallList::Register(OnMainThreadTickCb, this);
				const wchar_t *s = wifiGetString(IDParam(0x5E258065u));
				if (s != NULL)
					m_obtainIp = s;
				UIManager::reloadElement("id_obtain_ipaddress", false);
			}
		}
		return;

	case 2:
		if ((m_selectedApIdx >= 0 || wifiIsEasySetupMode()) && !m_canceled && !m_obtainIpDone) {
			SetStatusText(wstring(L" "));
			StopStepTimer();
			m_obtainIpDone = true;
			SceInt32 errCode = -1;
			ctl->GetResult(2, &errCode);
			if (errCode >= 0) {
				errCode = CheckApConnectDetail();
				if (errCode >= 0) {
					m_ipPhase = 3;
					const wchar_t *s = wifiGetString(IDParam(0x491D8A5Au));
					if (s != NULL)
						m_obtainIp = s;
				} else {
					m_step = 8;
					m_ipPhase = 6;
					const wchar_t *s = wifiGetString(IDParam(0x2486D6FCu));
					if (s != NULL)
						m_obtainIp = s;
					FinishTestUi();
				}
			} else {
				m_step = 8;
				m_ipPhase = 6;
				const wchar_t *s = wifiGetString(IDParam(0x2486D6FCu));
				if (s != NULL)
					m_obtainIp = s;
				FinishTestUi();
				if (m_errorCode != (SceInt32)0x80102327 && !m_canceled) {
					m_errorCode = errCode;
					ShowErrorDetail(errCode);
				}
			}
			UIManager::reloadElement("id_obtain_ipaddress", false);
			if (errCode >= 0)
				BeginHttpCheckStep();
		}
		return;

	case 7:
		if (m_selectedApIdx >= 0 || m_canceled || m_obtainIpDone)
			return;
		SetStatusText(wstring(L" "));
		StopStepTimer();
		m_obtainIpDone = true;
		{
			SceInt32 errCode = -1;
			ctl->GetResult(7, &errCode);
			if (errCode >= 0) {
				errCode = CheckApConnectDetail();
				if (errCode >= 0) {
					m_ipPhase = 3;
					const wchar_t *s = wifiGetString(IDParam(0x491D8A5Au));
					if (s != NULL)
						m_obtainIp = s;
				} else {
					m_step = 8;
					m_ipPhase = 6;
					const wchar_t *s = wifiGetString(IDParam(0x2486D6FCu));
					if (s != NULL)
						m_obtainIp = s;
					FinishTestUi();
				}
			} else {
				m_step = 8;
				m_ipPhase = 6;
				const wchar_t *s = wifiGetString(IDParam(0x2486D6FCu));
				if (s != NULL)
					m_obtainIp = s;
				FinishTestUi();
				if (m_ipPhase == 4 || m_ipPhase == 5) {
					if (m_errorCode != (SceInt32)0x80102327 && !m_canceled) {
						m_errorCode = errCode;
						ShowErrorDetail(errCode);
					}
				} else {
					SceInt32 is3g = 0;
					SceUInt32 msgHash = 0xAA56B0E2u;
					if (sceTelephonyInternalIs3GModel(&is3g) == 0 && is3g != 0 && wifiHasWiredSavedAp() == 0)
						msgHash = 0xDC60454Cu;
					wstring text;
					const wchar_t *s = wifiGetString(IDParam(msgHash));
					if (s != NULL)
						text = s;
					text.append(L"\n(");
					char extBuf[64];
					sceErrorGetExternalString(extBuf, errCode);
					WifiEncodedStr extStr(extBuf);
					text.append(extStr.GetWString().c_str());
					text.append(L")");
					m_errorCode = errCode;
					SetStatusText(text);
				}
			}
			UIManager::reloadElement("id_obtain_ipaddress", false);
			if (errCode >= 0)
				BeginHttpCheckStep();
		}
		return;

	case 1:
		if (m_canceled)
			return;
		m_ipPhase = 1;
		switch (m_step) {
		case 2:
			if (m_httpJob != NULL && m_httpJobDone == 0)
				m_httpJob->Cancel();
			break;
		case 3:
			if (m_npJob != NULL && m_npJobDone == 0)
				m_npJob->AbortAndCancel();
			break;
		case 4:
			m_natDone = true;
			{
				const wchar_t *s = wifiGetString(IDParam(0x2486D6FCu));
				if (s != NULL)
					m_natType = s;
			}
			UIManager::reloadElement("id_nat_type", false);
			break;
		case 5:
			if (!m_uploadDone)
				ctl->AbortBandwidthTest();
			break;
		case 6:
			if (!m_downloadDone)
				ctl->AbortBandwidthTest();
			break;
		default:
			return;
		}
		ctl->ClearInetHandler();
		ctl->ClearEventHandler();
		if (m_errorCode != (SceInt32)0x80102327 && !m_canceled) {
			m_errorCode = (SceInt32)0x80102327;
			ShowErrorDetail((SceInt32)0x80102327);
		}
		FinishTestUi();
		return;

	default:
		return;
	}
}

void WifiApConnTestPageHandler::OnAdhocEvent(SceInt32 eventType, SceInt32)
{
	if (eventType != 3)
		return;
	SceInt32 ret = WifiNetCtl::GetInstance()->InetDisconnect();
	m_waitingDisconnect = (ret >= 0);
	if (ret != 0 && m_errorCode != (SceInt32)0x80102327 && !m_canceled) {
		m_errorCode = ret;
		ShowErrorDetail(ret);
	}
}

} /* namespace */

WifiPageHandlerBase *wifiCreateApConnTestPageHandler(void)
{
	return new WifiApConnTestPageHandler();
}
