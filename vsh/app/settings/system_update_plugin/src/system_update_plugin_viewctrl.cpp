/*
 * system_update_plugin_viewctrl.cpp: dialogs, debug list view & IPMI client
 * Covers 0x810c7c38..0x810c9bd0 (CEX).
 */
#include "system_update_plugin_viewctrl.h"
#include "system_update_plugin_controller.h"
#include "system_update_wizard_senario.h"
#include "page/system_update_debug_detected_view.h"
#include <std/string.h>
#include <common/encoded_string.h>
#include <widget/w_box.h>
#include <widget/w_text.h>
#include <widget/w_list_view.h>
#include <widget/w_list_item.h>
#include <widget/core/event.h>
#include <vsh/lowlayer/src/ipmi/client.h>
#include <vsh/app/common/src/system_update/system_update_file.h>
#include <vsh/app/common/src/system_update/system_update_error.h>
#include <vsh/app/common/src/locale_format/locale_format.h>

extern "C" {
int sceRegMgrIsBlueScreen(void);
int SceShellUtil_BB54D049(int type, int err, int arg);
}

#define RCO_ID_COMMON_SND12			0xE0D9F918u
#define RCO_ID_MSG_CANCEL_UPDATE_NEXT_TIME	0xCBDE9351u
#define RCO_ID_MSG_ALREADY_DOWNLOADED		0x1F1A3C4Eu
#define RCO_ID_MSG_VERSION_VARIABLE		0xEC28B1FEu
#define RCO_ID_MSG_ERROR_OCCURRED		0xC51AA4A4u
#define RCO_ID_LIST_VIEW_DEBUG_MENU		0xBB61FCDAu
#define RCO_ID_MENUITEM_TITLE			0x2FBCDEAEu
#define RCO_ID_MENUITEM_DESC			0x53FF84DEu
#define RCO_ID_TEMPLATE_DLG_VERSION		0x9971B866u
#define RCO_ID_TEXT_DLG_VERSION			0x33EA928Au
#define SYSTEM_UPDATE_ERROR_REGMGR_FATAL	((int)0x801825FD)

using namespace paf;
using namespace paf::ui;

SystemUpdateViewCtrl *SystemUpdateViewCtrl::s_instance = NULL;

namespace {

static void onCancelDialogResult(int dialogId, int button, void *userData)
{
	(void)userData;
	SystemUpdateViewCtrl *vc = SystemUpdateViewCtrl::Instance();
	SceCommonGuiDialog_BC311DC0(dialogId);
	vc->m_cancelDialogOpen = false;
	if (button == 4)
		SystemUpdateController::Instance()->RequestCancel();
}

static void onBatteryDialogResult(int dialogId, int button, void *userData)
{
	SystemUpdateViewCtrl *vc = SystemUpdateViewCtrl::Instance();
	SceCommonGuiDialog_BC311DC0(dialogId);
	vc->m_batteryDialogOpen = false;

	SystemUpdateViewCtrl *self = (SystemUpdateViewCtrl *)userData;
	if (self == NULL)
		return;

	if (self->m_batteryDialogType == 3) {
		if (button == 3)
			SystemUpdateController::Instance()->RequestCancel();
		return;
	}
	if (!self->m_batteryFlag) {
		if (button == 2)
			SystemUpdateController::Instance()->RequestCancel();
		return;
	}
	if (button == 2)
		SystemUpdateController::Instance()->CheckBatteryAndConfirmCloseApps();
	else if (button == 3)
		SystemUpdateController::Instance()->RequestCancel();
}

static int onBatteryDialogInterval(int dialogId, void *userData)
{
	(void)dialogId;
	SystemUpdateViewCtrl *self = (SystemUpdateViewCtrl *)userData;
	if (self != NULL && self->m_batteryDialogOpen) {
		bool ok = false;
		SystemUpdateResult res = SystemUpdateController::Instance()->CheckBattery(true, &ok);
		if (res.error == 0 && ok) {
			SceCommonGuiDialog_BC311DC0(self->m_batteryDialogId);
			self->m_batteryDialogOpen = false;
			SystemUpdateController::Instance()->StartUpdateReboot();
		}
	}
	return 0;
}

static void onCloseAppDialogResult(int dialogId, int button, void *userData)
{
	(void)userData;
	SystemUpdateViewCtrl *vc = SystemUpdateViewCtrl::Instance();
	SceCommonGuiDialog_BC311DC0(dialogId);
	vc->m_closeAppDialogOpen = false;
	if (button == 4) {
		SystemUpdateResult res = SystemUpdateController::Instance()->LockShellUtil(0);
		if (res.error == 0)
			SystemUpdateController::Instance()->DisableUpdateSettingsButtons();
	} else if (button == 5) {
		SystemUpdateController::Instance()->RequestCancel();
	}
}

static void onDownloadedDialogResult(int dialogId, int button, void *userData)
{
	(void)userData;
	SystemUpdateViewCtrl *vc = SystemUpdateViewCtrl::Instance();
	SceCommonGuiDialog_BC311DC0(dialogId);
	vc->m_downloadedDialogOpen = false;
	if (button == 4)
		vc->m_scenario->StartDownloadedUpdate(5);
	else if (button == 5)
		SystemUpdateController::EnqueueClearBgdlJob();
}

static void onInfoDialogResult(int dialogId, int button, void *userData)
{
	(void)userData;
	SystemUpdateViewCtrl *vc = SystemUpdateViewCtrl::Instance();
	SceCommonGuiDialog_BC311DC0(dialogId);
	vc->m_infoDialogOpen = false;
	if (button == 4)
		SystemUpdateController::Instance()->RequestCancel();
}

static void onMobileNetDialogResult(int dialogId, int button, void *userData)
{
	(void)button;
	(void)userData;
	SystemUpdateViewCtrl *vc = SystemUpdateViewCtrl::Instance();
	SceCommonGuiDialog_BC311DC0(dialogId);
	vc->m_mobileNetDialogOpen = false;
}

class ErrorDialogHandler : public CommonGuiDialogHandler {
public:
	ErrorDialogHandler(SystemUpdateViewCtrl *vc) : m_vc(vc) {}
	virtual ~ErrorDialogHandler() {}
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)button;
		SceCommonGuiDialog_BC311DC0(value);
		if (m_vc != NULL)
			m_vc->m_errorDialogOpen = false;
		SystemUpdateController::Instance()->RequestCancel();
	}

	SystemUpdateViewCtrl *m_vc;
};

class ErrorDialogDummyHandler : public CommonGuiMessageDialogOpenHandler {
public:
	ErrorDialogDummyHandler() {}
	virtual ~ErrorDialogDummyHandler() {}
	virtual void operator()(CommonGuiMessageDialogParam *param)
	{
		(void)param;
	}
};

static void onDebugItemTextLayoutAdjust(int eventId, Handler *handler, Event *event, void *userData);

static void onDebugItemTitleFontAdjust(int eventId, Handler *handler, Event *event, void *userData)
{
	(void)event;
	(void)userData;
	if (handler == NULL)
		return;

	Text *text = static_cast<Text *>(handler);
	float fontSize = 0.0f;
	text->GetStyleAttribute(graph::TextStyleAttribute_Point, 0, fontSize);
	if (fontSize == 24.0f) {
		text->SetMetaAlpha(1.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
		handler->DeleteEventCallback(eventId, onDebugItemTitleFontAdjust, NULL);
		return;
	}

	uint32_t lineCount = 0;
	text->GetLineCount(lineCount);
	if (lineCount <= 1) {
		handler->DeleteEventCallback(eventId, onDebugItemTitleFontAdjust, NULL);
		return;
	}

	bool ellipsis = false;
	text->GetLayoutAttribute(graph::TextLayoutAttribute_Ellipsis, ellipsis);
	if (!ellipsis) {
		handler->DeleteEventCallback(eventId, onDebugItemTitleFontAdjust, NULL);
		return;
	}

	text->SetMetaAlpha(0.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
	scePafWidgetSetFontSize(text, 24.0f, graph::TextStyleAttribute_Point, 0, 0xFFFFFFFFu);
	handler->AddEventListener(0x100004,
		new EventCBListener(onDebugItemTextLayoutAdjust, NULL), false);
}

static void onDebugItemTextLayoutAdjust(int eventId, Handler *handler, Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	(void)userData;
	if (handler == NULL)
		return;

	Widget *w = static_cast<Widget *>(handler);
	Widget *parent = w->m_parent;
	if (w->m_name.GetIDHash() == RCO_ID_MENUITEM_DESC)
		parent = parent->m_parent;

	Widget *titleW = parent->FindChild(IDParam(RCO_ID_MENUITEM_TITLE), 0);
	Text *title = (titleW != NULL && titleW->IsInherit(Text::TypeName()))
		? static_cast<Text *>(titleW) : NULL;

	Widget *descW = parent->FindChild(IDParam(RCO_ID_MENUITEM_DESC), 0);
	Text *desc = (descW != NULL && descW->IsInherit(Text::TypeName()))
		? static_cast<Text *>(descW) : NULL;

	if (title != NULL && desc != NULL) {
		uint32_t descLen = 0;
		desc->GetLength(descLen);
		if (descLen != 0) {
			uint32_t titleLines = 0;
			uint32_t descLines = 0;
			title->GetLineCount(titleLines);
			desc->GetLineCount(descLines);
			if (titleLines > 1 || descLines > 1) {
				float titleFont = 0.0f, descFont = 0.0f;
				float titlePitch = 0.0f, descPitch = 0.0f;
				title->GetStyleAttribute(graph::TextStyleAttribute_Point, 0, titleFont);
				title->GetLayoutAttribute(graph::TextLayoutAttribute_LinePitch, titlePitch);
				desc->GetStyleAttribute(graph::TextStyleAttribute_Point, 0, descFont);
				desc->GetLayoutAttribute(graph::TextLayoutAttribute_LinePitch, descPitch);

				float titleH = titleFont + titlePitch * (float)(titleLines - 1);
				float descH = descFont + descPitch * (float)(descLines - 1);
				math::v4 sz = *parent->GetSize(0);
				sz = math::v4(sz.extract_x(), titleH + 78.0f + descH,
					      sz.extract_z(), sz.extract_w());
				parent->SetSize(sz, NULL, 0x10004, 0, 0.0f, NULL, NULL);
			}
		}
	}
}

class DebugPupItemFactory : public listview::ItemFactory {
public:
	DebugPupItemFactory() {}
	virtual ~DebugPupItemFactory() {}

	virtual ListItem *Create(CreateParam &param)
	{
		Plugin *plugin = SystemUpdateViewCtrl::Instance()->m_plugin;
		Plugin::TemplateOpenParam openParam;
		plugin->TemplateOpen(param.m_parent, IDParam("list_item_template"), openParam);

		ListItem *item = static_cast<ListItem *>(
			param.m_parent->FindChild(IDParam("list_item"), 0));
		if (item == NULL)
			return NULL;

		item->SetName(IDParam(""));
		math::v4 cellSize = param.m_list_view->GetCellSize(param.m_segment, param.m_cell);
		item->SetSize(cellSize, NULL, 0x10004, 0, 0.0f, NULL, NULL);
		if (param.m_list_view->GetSegmentLayoutType(param.m_segment) != 1)
			item->SetAdjust(1, item->m_adjust_y, item->m_adjust_z);

		Widget *btn = item->FindChild(IDParam("list_item_button"), 0);
		if (btn == NULL)
			return NULL;

		Widget *titleW = btn->FindChild(IDParam("menuitem_title"), 0);
		if (titleW != NULL) {
			titleW->AddEventListener(0x100004,
				new EventCBListener(onDebugItemTitleFontAdjust, NULL), true);
		}

		string fullPath = SystemUpdateController::Instance()->m_debugPaths[param.m_cell];
		size_t slash = fullPath.rfind('/');
		string fileName = fullPath.substr(slash + 1, string::npos);
		common::EncodedString enc;
		enc.Construct(fileName.c_str(), common::EncodedString::Encoding_Utf8);
		wstring label(enc.GetWideString());
		ScePafMisc_B45A7521(&enc);

		if (param.m_segment != 0) {
			if (titleW != NULL)
				titleW->SetString(wstring(L"No Data"));
		} else if (titleW != NULL) {
			titleW->SetString(label);
		}

		btn->AddEventListener(0x10000008,
			new EventCBListener(SystemUpdateDebugDetectedView::OnItemDecide, NULL), false);
		return item;
	}
};

} // namespace

/* ---- SystemUpdateViewCtrl ---- */

bool SystemUpdateViewCtrl::Create()
{
	if (s_instance != NULL)
		return false;
	s_instance = new SystemUpdateViewCtrl();
	return s_instance != NULL;
}

void SystemUpdateViewCtrl::Destroy()
{
	if (s_instance != NULL) {
		delete s_instance;
		s_instance = NULL;
	}
}

bool SystemUpdateViewCtrl::Init(Plugin *plugin, SystemUpdateWizardScenario *scenario)
{
	m_scenario = scenario;
	m_plugin = plugin;
	m_mobileNetDialogOpen = false;
	m_infoDialogOpen = false;
	m_downloadedDialogOpen = false;
	m_errorDialogOpen = false;
	m_closeAppDialogOpen = false;
	m_cancelDialogOpen = false;
	m_batteryDialogOpen = false;
	m_downloadedVersionText.assign((const wchar_t *)NULL, 0);
	return true;
}

int SystemUpdateViewCtrl::CloseAllDialogs()
{
	if (m_errorDialogOpen)
		SceCommonGuiDialog_BC311DC0(m_errorDialogId);
	if (m_cancelDialogOpen)
		SceCommonGuiDialog_BC311DC0(m_cancelDialogId);
	if (m_batteryDialogOpen)
		SceCommonGuiDialog_BC311DC0(m_batteryDialogId);
	if (m_closeAppDialogOpen)
		SceCommonGuiDialog_BC311DC0(m_closeAppDialogId);
	if (m_downloadedDialogOpen)
		SceCommonGuiDialog_BC311DC0(m_downloadedDialogId);
	if (m_infoDialogOpen)
		SceCommonGuiDialog_BC311DC0(m_infoDialogId);
	if (m_mobileNetDialogOpen)
		SceCommonGuiDialog_BC311DC0(m_mobileNetDialogId);

	m_mobileNetDialogOpen = false;
	m_infoDialogOpen = false;
	m_downloadedDialogOpen = false;
	m_closeAppDialogOpen = false;
	m_batteryDialogOpen = false;
	m_cancelDialogOpen = false;
	m_errorDialogOpen = false;
	return 0;
}

int SystemUpdateViewCtrl::Term()
{
	return CloseAllDialogs();
}

void SystemUpdateViewCtrl::ShowDialog(wstring message, int dialogType, bool flag)
{
	if (dialogType == 0)
		return;

	switch (dialogType) {
	case 1:
		if (!m_cancelDialogOpen) {
			wstring emptyTitle;
			int id = SceCommonGuiDialog_6CE14F66(m_plugin, emptyTitle, message,
							     &SceCommonGuiDialog_92752DE2,
							     onCancelDialogResult, this);
			m_cancelDialogId = id;
			if (id >= 0)
				SceCommonGuiDialog_D3F78BA5(id, RCO_ID_COMMON_SND12);
			m_cancelDialogOpen = true;
			wstring nextTime(m_plugin->GetString(IDParam(RCO_ID_MSG_CANCEL_UPDATE_NEXT_TIME)));
			sce_paf_wcscmp(message.c_str(), nextTime.c_str());
		}
		break;
	case 2:
	case 3:
		if (!m_batteryDialogOpen) {
			m_batteryDialogType = dialogType;
			m_batteryFlag = flag;
			wstring emptyTitle;
			int id;
			if (dialogType == 2) {
				if (flag)
					id = SceCommonGuiDialog_6CE14F66(m_plugin, emptyTitle, message,
									 &SceCommonGuiDialog_92752DE2,
									 onBatteryDialogResult, this);
				else
					id = SceCommonGuiDialog_6CE14F66(m_plugin, emptyTitle, message,
									 &SceCommonGuiDialog_AF75CA6D,
									 onBatteryDialogResult, this);
			} else {
				id = SceCommonGuiDialog_6CE14F66(m_plugin, emptyTitle, message,
								 &SceCommonGuiDialog_F8B2D7E1,
								 onBatteryDialogResult, this);
				m_batteryDialogId = id;
				SceCommonGuiDialog_F1A40838(id, onBatteryDialogInterval, this, 1000.0f);
			}
			m_batteryDialogId = id;
			if (id >= 0)
				SceCommonGuiDialog_D3F78BA5(id, RCO_ID_COMMON_SND12);
			m_batteryDialogOpen = true;
		}
		break;
	case 4:
		if (!m_closeAppDialogOpen) {
			wstring emptyTitle;
			int id = SceCommonGuiDialog_6CE14F66(m_plugin, emptyTitle, message,
							     &SceCommonGuiDialog_92752DE2,
							     onCloseAppDialogResult, this);
			m_closeAppDialogId = id;
			if (id >= 0)
				SceCommonGuiDialog_D3F78BA5(id, RCO_ID_COMMON_SND12);
			m_closeAppDialogOpen = true;
		}
		break;
	case 5:
		if (!m_downloadedDialogOpen) {
			wstring emptyTitle;
			int id = SceCommonGuiDialog_6CE14F66(m_plugin, emptyTitle, message,
							     &SceCommonGuiDialog_92752DE2,
							     onDownloadedDialogResult, this);
			m_downloadedDialogId = id;
			if (id >= 0)
				SceCommonGuiDialog_D3F78BA5(id, RCO_ID_COMMON_SND12);
			m_downloadedDialogOpen = true;
			if (id >= 0) {
				Widget *box = SceCommonGuiDialog_8947FC23(id, 4);
				if (box != NULL && box->IsInherit(Box::TypeName())) {
					Plugin::TemplateOpenParam openParam;
					if (m_plugin->TemplateOpen(box, IDParam(RCO_ID_TEMPLATE_DLG_VERSION), openParam) >= 0) {
						Widget *verText = box->FindChild(IDParam(RCO_ID_TEXT_DLG_VERSION), 0);
						if (verText != NULL)
							verText->SetString(m_downloadedVersionText);
					}
				}
			}
		}
		break;
	case 6:
		if (!m_infoDialogOpen) {
			wstring emptyTitle;
			int id = SceCommonGuiDialog_6CE14F66(m_plugin, emptyTitle, message,
							     &SceCommonGuiDialog_92752DE2,
							     onInfoDialogResult, this);
			m_infoDialogId = id;
			if (id >= 0)
				SceCommonGuiDialog_D3F78BA5(id, RCO_ID_COMMON_SND12);
			m_infoDialogOpen = true;
		}
		break;
	case 7:
		if (!m_mobileNetDialogOpen) {
			wstring emptyTitle;
			int id = SceCommonGuiDialog_6CE14F66(m_plugin, emptyTitle, message,
							     &SceCommonGuiDialog_AF75CA6D,
							     onMobileNetDialogResult, this);
			m_mobileNetDialogId = id;
			if (id >= 0)
				SceCommonGuiDialog_D3F78BA5(m_infoDialogId, RCO_ID_COMMON_SND12);
			m_mobileNetDialogOpen = true;
		}
		break;
	default:
		break;
	}
}

SystemUpdateResult SystemUpdateViewCtrl::CheckAlreadyDownloaded(
	Plugin *plugin, bool *outShown)
{
	*outShown = false;
	SystemUpdateCtrl ctrl(0, SystemUpdateController::GetPupInfoPath(),
			      SystemUpdateController::GetPupPath());
	SystemUpdateStatus status;
	SystemUpdateResult res = ctrl.Bgdl_81132558(&status, true, true);
	if (res.error != 0) {
		SystemUpdateController::Instance()->SetNeedClearBgdl();
		return res;
	}

	if (status.state == 2) {
		wstring msg(plugin->GetString(IDParam(RCO_ID_MSG_ALREADY_DOWNLOADED)));
		if (status.version.size() != 0)
			SystemUpdateController::Instance()->SetDetectedVersion(status.version);
		common::EncodedString enc;
		enc.Construct(status.version.c_str(), common::EncodedString::Encoding_Utf8);
		const wchar_t *fmt = m_plugin->GetString(IDParam(RCO_ID_MSG_VERSION_VARIABLE));
		wstring verLine = vshFormatMessage(fmt, enc.GetWideString());
		ScePafMisc_B45A7521(&enc);
		m_downloadedVersionText.append(L"\n", sce_paf_wcslen(L"\n"));
		m_downloadedVersionText.append(verLine.c_str(), verLine.size());
		s_instance->ShowDialog(msg, 5, true);
		*outShown = true;
	}
	return res;
}

int SystemUpdateViewCtrl::OpenErrorDialog(
	const CommonGuiMessageDialogParam &param, int err, int detail)
{
	(void)err;
	(void)detail;
	ErrorDialogHandler *handler = new ErrorDialogHandler(this);
	ErrorDialogDummyHandler *openHandler = new ErrorDialogDummyHandler();
	m_errorDialogId = SceCommonGuiDialog_A6422883(m_plugin, &param, handler, openHandler);
	m_errorDialogOpen = true;
	return 1;
}

void SystemUpdateViewCtrl::ShowError(int err, int detail)
{
	wstring msg(L"");
	bool useSystemError = false;
	uint32_t msgId = RCO_ID_MSG_ERROR_OCCURRED;

	if (err == 0)
		return;

	if (err == SYSTEM_UPDATE_ERROR_REGMGR_FATAL) {
		if (sceRegMgrIsBlueScreen() == 1)
			SceShellUtil_BB54D049(4, detail, 0);
		else
			SceShellUtil_BB54D049(5, detail, 0);
		return;
	}

	SystemUpdateResult res = { err, detail };
	systemUpdateGetErrorMessageId(res, &msgId, &useSystemError);
	SystemUpdateController::Instance()->HandleStorageError(err, detail);

	CommonGuiMessageDialogParam param;
	param.type = detail;
	param.buttonType = -2;
	param.defaultButton = 1;
	if (!useSystemError) {
		systemUpdateSetDialogErrorCode(res, &param);
		const wchar_t *str = m_plugin->GetString(IDParam(msgId));
		msg.append(str, sce_paf_wcslen(str));
		param.message = msg;
	}
	OpenErrorDialog(param, err, detail);
}

void SystemUpdateViewCtrl::SetupDebugListView(Widget *root)
{
	if (SystemUpdateController::Instance()->m_debugPaths.size() == 0)
		return;

	Widget *lvWidget = root->FindChild(IDParam(RCO_ID_LIST_VIEW_DEBUG_MENU), 0);
	ListView *lv = (lvWidget != NULL && lvWidget->IsInherit(ListView::TypeName()))
		? static_cast<ListView *>(lvWidget) : NULL;
	if (lv == NULL)
		return;

	lv->Clear();
	lv->SetScrollType(ListView::SCROLL_TYPE_VERTICAL);
	math::v2 margin(480.0f, 480.0f);
	lv->SetGenerateMargin(margin);
	lv->SetItemFactory(new DebugPupItemFactory());
	lv->InsertSegment(0, 1);
	math::v4 cellSize(840.0f, 80.0f, 0.0f, 0.0f);
	lv->SetCellSizeDefault(0, cellSize);
	lv->InsertCell(0, 0, SystemUpdateController::Instance()->m_debugPaths.size());
}

string SystemUpdateViewCtrl::GetDebugSelectedPath(Widget *button)
{
	string result("");
	if (button == NULL)
		return result;

	ListItem *item = static_cast<ListItem *>(button->m_parent);
	if (item == NULL)
		return result;
	if (item->GetListView() == NULL)
		return result;
	if (item->GetSegmentIndex() != 0)
		return result;

	SceUInt32 idx = item->GetCellIndex();
	result = SystemUpdateController::Instance()->m_debugPaths[idx];
	SystemUpdateController::Instance()->m_debugSelectedIndex = idx;
	return result;
}

/* ---- SystemUpdateIpmiClient ---- */

int SystemUpdateIpmiClient::Connect(const char *clientName)
{
	m_connected = false;
	if (m_client != NULL)
		return -2;

	IPMI::Client::Config cfg;
	sce_paf_strncpy(cfg.serviceName, "SceSystemUpdate", sizeof(cfg.serviceName));
	cfg.syncCallCount = 1;
	cfg.maxSyncCallInSize = 3840;
	cfg.maxSyncCallOutSize = 3840;
	cfg.asyncCallCount = 1;
	cfg.maxAsyncCallInSize = 3840;
	cfg.maxAsyncCallOutSize = 3840;
	cfg.eventFlagCount = 1;
	cfg.openLimit = -1;

	SceSize bufSize = IPMI::Client::getBufferSize(&cfg);
	m_buf = new unsigned char[bufSize];
	if (m_buf == NULL)
		return -20;

	int ret = IPMI::Client::create(&m_client, &cfg, this, m_buf);
	if (ret != 0) {
		delete[] m_buf;
		return ret;
	}

	char nameBuf[256];
	sce_paf_strncpy(nameBuf, clientName, 255);
	nameBuf[255] = '\0';
	int connectRes = 0;
	ret = m_client->connect(nameBuf, sizeof(nameBuf), &connectRes);
	if (ret != 0) {
		int err = (ret == (int)0x80020583) ? -11 : -99;
		m_client->destroy();
		m_client = NULL;
		delete[] m_buf;
		return err;
	}

	m_connected = true;
	return 0;
}

int SystemUpdateIpmiClient::Disconnect()
{
	if (!m_connected)
		return 0;
	if (m_client == NULL)
		return -4;
	if (m_client->disconnect() == (int)0x8002050A)
		return -2;

	m_client->destroy();
	m_client = NULL;
	delete[] m_buf;
	m_buf = NULL;
	return 0;
}

int SystemUpdateIpmiClient::NotifyUpdateStarted(const char *arg)
{
	if (m_client == NULL)
		return -4;
	int result = 0;
	m_client->invokeSyncMethod(1001, arg, sce_paf_strlen(arg), &result, NULL, NULL, 0);
	return result;
}

int SystemUpdateIpmiClient::SuspendBgdl()
{
	if (m_client == NULL)
		return -4;
	int result = 0;
	m_client->invokeSyncMethod(1003, NULL, 0, &result, NULL, NULL, 0);
	return result;
}

int SystemUpdateIpmiClient::ResumeBgdl(bool flag)
{
	if (m_client == NULL)
		return -4;
	int result = 0;
	bool val = flag;
	m_client->invokeSyncMethod(1002, &val, 1, &result, NULL, NULL, 0);
	return result;
}
