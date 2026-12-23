/*
 * SceSettings wifi_settings_plugin — context, validators, dialogs, UI helpers
 * (0x81120cf4..0x81123f56 CEX).
 */
#include "wifi_settings_internal.h"

#include <std/string.h>
#include <std/stdio.h>
#include <kernel/processmgr.h>
#include <system/system.h>
#include <common/encoded_string.h>
#include <graphics/surface/surface.h>
#include <timer/timer.h>
#include <math/math.h>

extern "C" {
int32_t sceNetInetPton(int32_t af, const char *src, void *dst);
}

using namespace paf;

static Plugin *s_wifiPlugin = NULL;
static ui::Widget *s_wifiCurrentPage = NULL;
static bool s_fromSubPage = false;
static bool s_dolceSubMode = false;
static bool s_easySetupMode = false;
static SceInt32 s_dolceMenuAction = -1;

void wifiContextInit(Plugin *plugin)
{
	s_wifiPlugin = plugin;
	s_wifiCurrentPage = NULL;
	s_fromSubPage = false;
	s_easySetupMode = false;
}

void wifiContextTerm(void)
{
	s_wifiPlugin = NULL;
	s_wifiCurrentPage = NULL;
	s_easySetupMode = false;
}

Plugin *wifiGetPlugin(void)
{
	return s_wifiPlugin;
}

bool wifiIsFromSubPage(void)
{
	return s_fromSubPage;
}

void wifiSetFromSubPage(bool flag)
{
	s_fromSubPage = flag;
}

bool wifiIsDolceSubMode(void)
{
	return s_dolceSubMode;
}

void wifiSetDolceSubMode(bool flag)
{
	s_dolceSubMode = flag;
}

void wifiSetCurrentPage(ui::Widget *page)
{
	s_wifiCurrentPage = page;
}

ui::Widget *wifiGetCurrentPage(void)
{
	return s_wifiCurrentPage;
}

const wchar_t *wifiGetString(const IDParam &id)
{
	return s_wifiPlugin->GetString(id);
}

bool wifiValidateText(wstring text, SceInt32 mode)
{
	SceSize len = text.size();
	bool valid = true;
	if (len == 0)
		return false;

	if (mode == 2) {
		char buf[len + 1];
		sce_paf_memset(buf, 0, len + 1);
		common::EncodedString enc;
		ScePafMisc_7709D1B2(&enc, text, 2);
		const char *utf8 = ScePafMisc_A7C6AF5C(&enc);
		sce_paf_strncpy(buf, utf8, text.size());
		ScePafMisc_B45A7521(&enc);
		uint32_t addr;
		valid = (sceNetInetPton(2, buf, &addr) > 0);
	} else if (mode == 1) {
		for (SceSize i = 0; i < text.size(); ++i) {
			if ((sceClibLookCtypeTable(text[i]) & 0x17) == 0) {
				valid = false;
				break;
			}
		}
	} else if (mode == 3) {
		for (SceSize i = 0; i < text.size(); ++i) {
			if ((sceClibLookCtypeTable(text[i]) & 0x04) == 0) {
				valid = false;
				break;
			}
		}
	} else if (mode == 4) {
		for (SceSize i = 0; i < text.size(); ++i) {
			if ((sceClibLookCtypeTable(text[i]) & 0x44) == 0) {
				valid = false;
				break;
			}
		}
	} else if (mode == 5) {
		const wchar_t *p = text.c_str();
		for (SceSize i = 0; i < len; ++i) {
			uint16_t c = (uint16_t)p[i];
			if (c >= 0xD800u && c <= 0xDFFFu) {
				valid = false;
				break;
			}
		}
	} else {
		valid = false;
	}
	return valid;
}

SceInt32 wifiIsValidWepKey(wstring key)
{
	if (wifiValidateText(key, 1)) {
		if (key.size() == 5 || key.size() == 13)
			return 1;
	}
	if (wifiValidateText(key, 4)) {
		if (key.size() == 10 || key.size() == 26)
			return 1;
	}
	return 0;
}

SceInt32 wifiIsValidWpaKey(wstring key)
{
	if (wifiValidateText(key, 1)) {
		if (key.size() >= 8 && key.size() <= 64)
			return 1;
	}
	if (wifiValidateText(key, 4)) {
		if (key.size() == 64)
			return 1;
	}
	return 0;
}

SceInt32 wifiOpenMessageDialog(
	const CommonGuiMessageDialogParam *param,
	CommonGuiDialogHandler *handler,
	CommonGuiMessageDialogOpenHandler *openHandler)
{
	return SceCommonGuiDialog_A6422883(s_wifiPlugin, param, handler, openHandler);
}

void wifiGetErrorDialogText(const CommonGuiMessageDialogParam *param, wstring *text, wstring *code)
{
	SceCommonGuiDialog_6FF8219B(param, text, code);
}

SceInt32 wifiShowConfirmDialog(
	const IDParam &msgId,
	CommonGuiDialogFunction func,
	void *userData)
{
	wstring msg(s_wifiPlugin->GetString(msgId));
	wstring title;
	return SceCommonGuiDialog_6CE14F66(s_wifiPlugin, title, msg, &SceCommonGuiDialog_92752DE2, func, userData);
}

SceInt32 wifiShowOkCancelDialog(
	const IDParam &msgId,
	CommonGuiDialogFunction func,
	bool isYesNo,
	void *userData)
{
	if (isYesNo) {
		wstring msg(s_wifiPlugin->GetString(msgId));
		wstring title;
		return SceCommonGuiDialog_6CE14F66(s_wifiPlugin, title, msg, &SceCommonGuiDialog_F8B2D7E1, func, userData);
	} else {
		wstring msg(s_wifiPlugin->GetString(msgId));
		wstring title;
		return SceCommonGuiDialog_6CE14F66(s_wifiPlugin, title, msg, &SceCommonGuiDialog_EF7F04DD, func, userData);
	}
}

IDParam wifiResolveErrorMessage(SceInt32 errCode, bool *found)
{
	IDParam id((uint32_t)0);
	*found = true;
	switch (errCode) {
	case (SceInt32)0x80411412:
		id.SetIDHash(0x3B7051CDu);
		break;
	case (SceInt32)0x80411601:
		id.SetIDHash(0x10F96F60u);
		break;
	case (SceInt32)0x80411602:
	case (SceInt32)0x80411603:
		id.SetIDHash(0xB653A742u);
		break;
	case (SceInt32)0x80411604:
	case (SceInt32)0x80411605:
		id.SetIDHash(0x5D325893u);
		break;
	case (SceInt32)0x80411607:
		id.SetIDHash(0x52D3CD67u);
		break;
	default:
		*found = false;
		break;
	}
	if (!*found) {
		SceUInt32 group = ((SceUInt32)errCode) >> 8;
		if (group == 0x00804114u) {
			*found = true;
			id.SetIDHash(0x50C42E45u);
		}
		if (group == 0x00804115u) {
			*found = true;
			id.SetIDHash(0x52FBEA92u);
		}
	}
	return id;
}

SceInt32 wifiShowErrorDialog(
	const IDParam &msgId,
	SceInt32 errCode,
	CommonGuiDialogHandler *handler,
	CommonGuiMessageDialogOpenHandler *openHandler)
{
	CommonGuiMessageDialogParam param(errCode);
	param.buttonType = -2;
	param.buttonCount = 2;
	param.defaultButton = 2;
	param.cancelButton = 2;
	param.messageId = 0;
	param.closeOnSelect = false;
	param.modal = true;
	param.useLayout = false;
	param.handler = NULL;
	param.openHandler = NULL;

	if (msgId.GetIDHash() == 0xC51AA4A4u) {
		bool found = false;
		IDParam resolved = wifiResolveErrorMessage(errCode, &found);
		if (found)
			param.messageId = resolved.GetIDHash();
	} else {
		param.messageId = msgId.GetIDHash();
	}

	if (errCode == 0)
		param.defaultButton = 0;

	return SceCommonGuiDialog_A6422883(s_wifiPlugin, &param, handler, openHandler);
}

SceInt32 wifiOpenPasswordDialog(
	const IDParam &titleId, const IDParam &secId,
	const char *ssid, const wstring *initialText,
	SceInt32 imeType, SceUInt32 maxLen, bool passwordMode,
	ui::HandlerCB onTextChange,
	ui::HandlerCB onBeginEdit,
	ui::HandlerCB onEndEdit,
	ui::HandlerCB onEnter,
	ui::HandlerCB onOk,
	ui::HandlerCB onCancel,
	ui::HandlerCB onCheckBox,
	void *userData)
{
	Plugin::PageOpenParam openParam;
	openParam.overwrite_draw_priority = 8;
	openParam.option = 1;

	ui::Widget *page = s_wifiPlugin->PageOpen(IDParam("dialog_base"), openParam);
	if (page == NULL)
		return -1;

	ui::Plane *bg = new ui::Plane(page, NULL);
	if (bg == NULL)
		return WIFI_ERR_PAF_ALLOC;

	math::v4 pageSize = *page->GetSize(0);
	math::v4 bgSize(pageSize.extract_x() * 1.5f, pageSize.extract_y() * 1.5f, 0.0f, 0.0f);
	bg->SetSize(bgSize, NULL, 0x10004, 0, 0.0f, NULL, NULL);
	math::v4 bgColor(0.0f, 0.0f, 0.0f, 0.85f);
	bg->SetColor(bgColor, NULL, 0x10001, 0, 0.0f, NULL, NULL);

	SceInt32 ret = s_wifiPlugin->TemplateOpen(bg, IDParam(0x3A918C2Cu), Plugin::TemplateOpenParam());
	if (ret != 0)
		return ret;

	ui::Widget *dlgBase = page->FindChild(IDParam(0x438C7285u), 0);
	if (dlgBase == NULL)
		return WIFI_ERR_PAF_NOT_FOUND;

	ret = s_wifiPlugin->TemplateOpen(dlgBase, IDParam(0x63AFEDA2u), Plugin::TemplateOpenParam());
	if (ret != 0)
		return ret;

	if (!dlgBase->IsInherit(ui::Dialog::TypeName()))
		return WIFI_ERR_PAF_NOT_FOUND;

	ScePafWidget_42C5A4D4(dlgBase, 0, 0);

	ui::TextBox *titleBox = NULL;
	if (page->FindChild(IDParam(0x34B37956u), 0) != NULL) {
		ui::Widget *w = page->FindChild(IDParam(0x34B37956u), 0);
		if (w->IsInherit(ui::TextBox::TypeName()))
			titleBox = (ui::TextBox *)page->FindChild(IDParam(0x34B37956u), 0);
	}
	if (titleBox == NULL)
		return -1;

	wstring titleStr(s_wifiPlugin->GetString(titleId));
	titleBox->SetString(titleStr);

	ui::TextBox *ssidBox = NULL;
	if (page->FindChild(IDParam(0xBD330F62u), 0) != NULL) {
		ui::Widget *w = page->FindChild(IDParam(0xBD330F62u), 0);
		if (w->IsInherit(ui::TextBox::TypeName()))
			ssidBox = (ui::TextBox *)page->FindChild(IDParam(0xBD330F62u), 0);
	}
	if (ssidBox == NULL)
		return 0;

	if (ssid != NULL) {
		wstring ssidLine(s_wifiPlugin->GetString(IDParam(0x36BBC887u)));
		common::EncodedString enc;
		ScePafMisc_C11CB5E4(&enc, ssid, 1);
		const wchar_t *wssid = ScePafMisc_53948F03(&enc);
		ssidLine.append(wssid, sce_paf_wcslen(wssid));
		ScePafMisc_B45A7521(&enc);
		ssidBox->SetString(ssidLine);
	}

	ui::TextBox *secBox = NULL;
	if (page->FindChild(IDParam(0x1CD88BDAu), 0) != NULL) {
		ui::Widget *w = page->FindChild(IDParam(0x1CD88BDAu), 0);
		if (w->IsInherit(ui::TextBox::TypeName()))
			secBox = (ui::TextBox *)page->FindChild(IDParam(0x1CD88BDAu), 0);
	}
	if (secBox == NULL)
		return -1;

	wstring secLine(s_wifiPlugin->GetString(IDParam(0x0B265DA0u)));
	wstring secVal(s_wifiPlugin->GetString(secId));
	{
		common::EncodedString enc;
		ScePafMisc_DCBA2BD4(&enc, secVal.c_str(), 2);
		const wchar_t *wsec = ScePafMisc_53948F03(&enc);
		secLine.append(wsec, sce_paf_wcslen(wsec));
		ScePafMisc_B45A7521(&enc);
	}
	secBox->SetString(secLine);

	ui::TextBox *inputBox = NULL;
	if (page->FindChild(IDParam(0xDABA4EE5u), 0) != NULL) {
		ui::Widget *w = page->FindChild(IDParam(0xDABA4EE5u), 0);
		if (w->IsInherit(ui::TextBox::TypeName()))
			inputBox = (ui::TextBox *)page->FindChild(IDParam(0xDABA4EE5u), 0);
	}
	if (inputBox == NULL)
		return -1;

	{
		intrusive_ptr<graph::Surface> tex = s_wifiPlugin->GetTexture(IDParam(0x35E0295Du));
		inputBox->SetTexture(tex);
	}

	ui::TextBox::ImeParam imeParam;
	imeParam.type = imeType;
	if (initialText != NULL) {
		common::EncodedString enc;
		ScePafMisc_DCBA2BD4(&enc, initialText->c_str(), 2);
		const wchar_t *winit = ScePafMisc_53948F03(&enc);
		wstring initStr(winit);
		inputBox->SetString(initStr);
		ScePafMisc_B45A7521(&enc);
	}
	inputBox->SetMaxLength(maxLen);
	inputBox->SetPasswordMode(passwordMode);
	inputBox->SetImeParam(imeParam);
	inputBox->SetEditMode(true);
	inputBox->AddEventListener(0x10000007, new ui::EventCBListener(onTextChange, userData), false);
	inputBox->AddEventListener(0x10000008, new ui::EventCBListener(onBeginEdit, userData), false);
	inputBox->AddEventListener(0x1000000B, new ui::EventCBListener(onEndEdit, userData), false);
	inputBox->AddEventListener(0x1000000C, new ui::EventCBListener(onEnter, userData), false);
	inputBox->BeginEdit();

	ui::CheckBox *chkBox = NULL;
	if (page->FindChild(IDParam(0x8F6754C3u), 0) != NULL) {
		ui::Widget *w = page->FindChild(IDParam(0x8F6754C3u), 0);
		if (w->IsInherit(ui::CheckBox::TypeName()))
			chkBox = (ui::CheckBox *)page->FindChild(IDParam(0x8F6754C3u), 0);
	}
	if (chkBox == NULL)
		return 0;

	chkBox->SetCheck(false, -0.1f);
	chkBox->AddEventListener(0x10000008, new ui::EventCBListener(onCheckBox, userData), false);

	ui::Button *btnCancel = NULL;
	if (page->FindChild(IDParam(0x7BA0DBA0u), 0) != NULL) {
		ui::Widget *w = page->FindChild(IDParam(0x7BA0DBA0u), 0);
		if (w->IsInherit(ui::Button::TypeName()))
			btnCancel = (ui::Button *)page->FindChild(IDParam(0x7BA0DBA0u), 0);
	}
	if (btnCancel == NULL)
		return -1;
	btnCancel->AddEventListener(0x10000008, new ui::EventCBListener(onCancel, userData), false);

	ui::Button *btnOk = NULL;
	if (page->FindChild(IDParam(0xF0449DC8u), 0) != NULL) {
		ui::Widget *w = page->FindChild(IDParam(0xF0449DC8u), 0);
		if (w->IsInherit(ui::Button::TypeName()))
			btnOk = (ui::Button *)page->FindChild(IDParam(0xF0449DC8u), 0);
	}
	if (btnOk == NULL)
		return -1;
	btnOk->AddEventListener(0x10000008, new ui::EventCBListener(onOk, userData), false);
	btnOk->Disable(false);

	return ret;
}

void wifiClosePasswordDialog(void)
{
	s_wifiPlugin->PageClose(IDParam("dialog_base"), Plugin::PageCloseParam());
}

SceInt32 wifiShowProgressDialog(
	const IDParam &msgId,
	CommonGuiDialogFunction func,
	void *userData)
{
	wstring msg(s_wifiPlugin->GetString(msgId));
	wstring title;
	return SceCommonGuiDialog_6CE14F66(s_wifiPlugin, title, msg, &SceCommonGuiDialog_7AEA192C, func, userData);
}

SceInt32 wifiShowProgressDialogWithTemplate(
	const IDParam &msgId,
	CommonGuiDialogHandler *handler)
{
	wstring msg(s_wifiPlugin->GetString(msgId));
	wstring title;
	SceInt32 id = SceCommonGuiDialog_FA31832E(s_wifiPlugin, title, msg, &SceCommonGuiDialog_EF7F04DD, handler);
	if (id >= 0) {
		ui::Widget *w = SceCommonGuiDialog_8947FC23(id, 10);
		if (w != NULL) {
			s_wifiPlugin->TemplateOpen(w, IDParam(0x5B9AE8B8u), Plugin::TemplateOpenParam());
		}
	}
	return id;
}

SceUInt32 wifiGetUptimeSeconds(void)
{
	return (SceUInt32)(sceKernelGetProcessTimeWide() / 1000000ULL);
}

#if FW_TYPE_TOOL
extern "C" SceUInt32 vshSblSsIsDevelopmentMode(void);

bool wifiIsNotDevelopmentMode(void)
{
	return vshSblSsIsDevelopmentMode() == 0;
}
#endif

bool wifiIsDolce(void)
{
	return ScePafMisc_B7CFFF5C();
}

SceInt32 wifiCheckEthLinkState(void)
{
	bool linked = false;
	if (WifiNetCtl::GetInstance()->CheckEthLink(&linked) != 0)
		return -1;
	return linked ? 1 : 0;
}

void wifiSetEasySetupMode(bool mode)
{
	s_easySetupMode = mode;
}

bool wifiIsEasySetupMode(void)
{
	return s_easySetupMode;
}

void wifiResetDolceMenuAction(void)
{
	s_dolceMenuAction = -1;
}

void wifiSetDolceMenuAction(const char *elementId)
{
	SceInt32 action = 0;
	if (sce_paf_strcmp(elementId, "page_ethernet_conn") != 0) {
		action = 1;
		if (sce_paf_strcmp(elementId, "link_wifi_test_connection") != 0) {
			action = 2;
			if (sce_paf_strcmp(elementId, "id_easy_settings") != 0) {
				action = -1;
				if (sce_paf_strcmp(elementId, "link_saved_ap_edit") == 0)
					action = 3;
			}
		}
	}
	s_dolceMenuAction = action;
}

SceInt32 wifiGetDolceMenuAction(void)
{
	return s_dolceMenuAction;
}

bool wifiIsWiredConnected(void)
{
	SceUInt32 info[64];
	sce_paf_memset(info, 0, sizeof(info));
	if (WifiNetCtl::GetInstance()->GetInfo(2, info) != 0)
		return false;
	return info[0] == 1;
}

const char *wifiGetPageNameVita(SceInt32 pageId)
{
	switch (pageId) {
	case WIFI_PAGE_MAIN:          return "page_wifi_main";
	case WIFI_PAGE_START_SAVE:    return "page_wifi_start_save";
	case WIFI_PAGE_SAVE_MANUALLY: return "page_wifi_save_manually";
	case WIFI_PAGE_SAVED_AP_MENU: return "page_wifi_saved_ap_menu";
	case WIFI_PAGE_AP_EDIT:       return "page_wifi_ap_edit";
	case WIFI_PAGE_AP_CONN_STATE: return "page_wifi_ap_conn_state";
	case WIFI_PAGE_AP_CONN_TEST:  return "page_wifi_ap_conn_test";
	case WIFI_PAGE_WPS:           return "page_wifi_wps";
	case WIFI_PAGE_WPS_PIN:       return "page_wifi_wps_pin";
	case WIFI_PAGE_AOSS:          return "page_wifi_aoss";
	case WIFI_PAGE_RAKURAKU:      return "page_wifi_rakuraku";
	case WIFI_PAGE_EASY_PPPOE:    return "page_easy_pppoe";
	case WIFI_PAGE_EASY_PROXY:    return "page_easy_proxy";
	case WIFI_PAGE_EASY_COMPLETE: return "page_easy_complete";
	default:                      return "";
	}
}

const char *wifiGetPageNameDolce(SceInt32 pageId)
{
	switch (pageId) {
	case WIFI_PAGE_MAIN:          return "page_wifi_main_dolce";
	case WIFI_PAGE_START_SAVE:    return "page_wifi_start_save";
	case WIFI_PAGE_SAVE_MANUALLY: return "page_wifi_save_manually";
	case WIFI_PAGE_SAVED_AP_MENU: return "page_wifi_saved_ap_menu_dolce";
	case WIFI_PAGE_AP_EDIT:       return "page_wifi_ap_edit";
	case WIFI_PAGE_AP_CONN_STATE: return "page_wifi_ap_conn_state";
	case WIFI_PAGE_AP_CONN_TEST:  return "page_wifi_ap_conn_test";
	case WIFI_PAGE_WPS:           return "page_wifi_wps";
	case WIFI_PAGE_WPS_PIN:       return "page_wifi_wps_pin";
	case WIFI_PAGE_AOSS:          return "page_wifi_aoss";
	case WIFI_PAGE_RAKURAKU:      return "page_wifi_rakuraku";
	case WIFI_PAGE_EASY_PPPOE:    return "page_easy_pppoe";
	case WIFI_PAGE_EASY_PROXY:    return "page_easy_proxy";
	case WIFI_PAGE_EASY_COMPLETE: return "page_easy_complete";
	default:                      return "";
	}
}

const char *wifiGetPageName(SceInt32 pageId)
{
	if (ScePafMisc_B7CFFF5C())
		return wifiGetPageNameDolce(pageId);
	return wifiGetPageNameVita(pageId);
}

SceInt32 wifiBackToMainPage(void)
{
	const char *page;
	if (ScePafMisc_B7CFFF5C())
		page = wifiGetPageNameDolce(WIFI_PAGE_MAIN);
	else
		page = wifiGetPageNameVita(WIFI_PAGE_MAIN);
	return UIManager::backToPage(page, false);
}

ui::BusyIndicator *wifiAttachBusyIndicator(ui::Widget *parent)
{
	if (s_wifiPlugin->TemplateOpen(parent, IDParam(0x07DF6605u), Plugin::TemplateOpenParam()) != 0)
		return NULL;

	ui::BusyIndicator *busy = NULL;
	if (parent->FindChild(IDParam(0x1332D6FCu), 0) != NULL) {
		ui::Widget *w = parent->FindChild(IDParam(0x1332D6FCu), 0);
		if (w->IsInherit(ui::BusyIndicator::TypeName()))
			busy = (ui::BusyIndicator *)parent->FindChild(IDParam(0x1332D6FCu), 0);
	}
	if (busy != NULL) {
		ScePafWidget_4588699E(busy, NULL, 2, 0.0f, NULL);
	}
	if ((ScePafMisc_C51EF81D() & 1) != 0) {
		if (parent->GetTypeName() == ui::Text::TypeName()) {
			math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
			math::v4 pos = busy->GetPos(0, NULL, zero);
			math::v4 delta(0.0f, 5.0f, 0.0f, 0.0f);
			math::v4 newPos = pos - delta;
			busy->SetPos(newPos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
		}
	}
	return busy;
}

ui::BusyIndicator *wifiAttachSmallBusyIndicator(ui::Widget *parent)
{
	ui::BusyIndicator *busy = NULL;
	if (parent->FindChild(IDParam(0x1332D6FCu), 0) != NULL) {
		ui::Widget *w = parent->FindChild(IDParam(0x1332D6FCu), 0);
		if (w->IsInherit(ui::BusyIndicator::TypeName()))
			busy = (ui::BusyIndicator *)parent->FindChild(IDParam(0x1332D6FCu), 0);
	}
	if (busy == NULL) {
		if (s_wifiPlugin->TemplateOpen(parent, IDParam(0x8EAB1507u), Plugin::TemplateOpenParam()) != 0)
			return NULL;
		if (parent->FindChild(IDParam(0x1332D6FCu), 0) != NULL) {
			ui::Widget *w = parent->FindChild(IDParam(0x1332D6FCu), 0);
			if (w->IsInherit(ui::BusyIndicator::TypeName()))
				busy = (ui::BusyIndicator *)parent->FindChild(IDParam(0x1332D6FCu), 0);
		}
	}
	if (busy != NULL) {
		ScePafWidget_4588699E(busy, NULL, 2, 0.0f, NULL);
	}
	return busy;
}

void wifiStartBusyIndicator(ui::BusyIndicator *busy)
{
	if (busy != NULL && busy->m_anim_state == ui::BusyIndicator::ANIM_STOPPED) {
		ScePafWidget_FF5BC957(busy, NULL, 2, 0.0f, NULL);
		busy->Start();
	}
}

void wifiStopBusyIndicator(ui::BusyIndicator *busy)
{
	if (busy != NULL && busy->m_anim_state != ui::BusyIndicator::ANIM_STOPPED) {
		busy->Stop();
		ScePafWidget_4588699E(busy, NULL, 2, 0.0f, NULL);
	}
}

SceInt32 wifiEndPasswordDialogEdit(void)
{
	ui::Widget *root = s_wifiPlugin->PageRoot(IDParam("dialog_base"));
	if (root == NULL)
		return 0;

	ui::TextBox *inputBox = NULL;
	if (root->FindChild(IDParam(0xDABA4EE5u), 0) != NULL) {
		ui::Widget *w = root->FindChild(IDParam(0xDABA4EE5u), 0);
		if (w->IsInherit(ui::TextBox::TypeName()))
			inputBox = (ui::TextBox *)root->FindChild(IDParam(0xDABA4EE5u), 0);
	}
	if (inputBox != NULL && inputBox->IsEditing()) {
		inputBox->EndEdit();
		return 1;
	}
	return 0;
}

SceInt32 wifiCheckPasswordString(const wstring &text, SceInt32 secType)
{
	if (text.size() == 0)
		return -1;
	if (secType == 2)
		return wifiIsValidWpaKey(text) != 0 ? 1 : 0;
	return wifiIsValidWepKey(text) != 0 ? 1 : 0;
}

SceInt32 wifiReadAndValidateDialogPassword(wstring &outText, SceInt32 secType)
{
	ui::Widget *root = s_wifiPlugin->PageRoot(IDParam("dialog_base"));
	if (root == NULL)
		return 0;

	ui::TextBox *inputBox = NULL;
	if (root->FindChild(IDParam(0xDABA4EE5u), 0) != NULL) {
		ui::Widget *w = root->FindChild(IDParam(0xDABA4EE5u), 0);
		if (w->IsInherit(ui::TextBox::TypeName()))
			inputBox = (ui::TextBox *)root->FindChild(IDParam(0xDABA4EE5u), 0);
	}
	if (inputBox == NULL)
		return 0;

	inputBox->GetString(outText);
	return wifiCheckPasswordString(outText, secType);
}

SceInt32 wifiSetPasswordDialogOkEnabled(bool enable)
{
	ui::Widget *root = s_wifiPlugin->PageRoot(IDParam("dialog_base"));
	if (root == NULL)
		return -1;

	ui::Button *btnOk = NULL;
	if (root->FindChild(IDParam(0xF0449DC8u), 0) != NULL) {
		ui::Widget *w = root->FindChild(IDParam(0xF0449DC8u), 0);
		if (w->IsInherit(ui::Button::TypeName()))
			btnOk = (ui::Button *)root->FindChild(IDParam(0xF0449DC8u), 0);
	}
	if (btnOk == NULL)
		return -1;

	if (enable)
		btnOk->Enable(false);
	else
		btnOk->Disable(false);
	return 0;
}

SceInt32 wifiTruncateUtf8(char *str, SceInt32 maxBytes)
{
	if (str == NULL)
		return -1;
	SceInt32 len = (SceInt32)sce_paf_strlen(str);
	if (len <= 0 || maxBytes <= 0)
		return -1;

	SceInt32 lastEnd = 0;
	SceInt32 pos = 0;
	SceInt32 limit = maxBytes - 1;
	const char *p = str;
	do {
		unsigned char c = (unsigned char)*p;
		if (c > 0x7Fu) {
			if (c >= 0xC2u && c <= 0xDFu) {
				++p;
				++pos;
			} else if (c >= 0xE0u && c <= 0xEFu) {
				p += 2;
				pos += 2;
			} else if (c >= 0xF0u && c <= 0xF7u) {
				p += 3;
				pos += 3;
			}
		}
		if (pos >= limit)
			break;
		lastEnd = pos++;
		++p;
	} while (pos < len);

	sce_paf_memset(str + lastEnd + 1, 0, len - (lastEnd + 1));
	return 0;
}

SceInt32 wifiSetPasswordDialogImeOffset(ui::Widget *widget, bool raised)
{
	ui::Widget *parent = widget->m_parent;
	if (parent == NULL)
		return WIFI_ERR_PAF_NOT_FOUND;

	ui::Widget *dlgBase = parent->FindChild(IDParam(0x438C7285u), 0);
	if (dlgBase == NULL)
		return WIFI_ERR_PAF_NOT_FOUND;

	if (!dlgBase->IsInherit(ui::Dialog::TypeName()))
		return WIFI_ERR_PAF_NOT_FOUND;

	float delay = 0.0f;
	math::v4 pos(0.0f, 0.0f, 0.0f, 0.0f);
	if (raised) {
		pos = math::v4(0.0f, 80.0f, 0.0f, 0.0f);
		delay = 50.0f;
	}
	Timer *t = new Timer(100.0f, 0, 0, -1, NULL);
	dlgBase->SetPos(pos, t, 0x10000, 0, delay, NULL, NULL);
	return 0;
}

void wifiCloseDialog(SceInt32 dialogId)
{
	SceCommonGuiDialog_BC311DC0(dialogId);
}

void wifiRegisterDialogOpenCallback(SceInt32 dialogId, SceInt32 (*callback)(SceInt32, void *), void *userData)
{
	SceCommonGuiDialog_B1BA8D9E(dialogId, callback, userData);
}
