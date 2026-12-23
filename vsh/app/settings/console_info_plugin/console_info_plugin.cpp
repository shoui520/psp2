/*
 * SceSettings console_info_plugin Entry & UIManager Callbacks
 * (0x81024a08..0x810272a8 CEX):
 * Plugin lifecycle, UIManager dispatch for System Information, Error History,
 * Intellectual Property Notices, Auto-Start Settings, and PSM Runtime.
 */
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <std/string>
#include <common/char_encoding.h>
#include <common/shared_ptr.h>
#include <plugin.h>
#include <rtc/rtc.h>
#include <timer/timer.h>
#include <system/system.h>
#include <widget/w_scene.h>
#include <widget/w_plane.h>
#include <widget/w_text.h>
#include <widget/w_list_view.h>
#include <widget/w_check_box.h>
#include <element_types.h>
#include <data_accessor/data_accessor.h>
#include <datetime/datetime.h>
#include <locale_format/locale_format.h>
#include <ui_manager/ui_manager.h>
#include <telephony_internal.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <driver/udcd_user.h>
#include "console_info_plugin.h"

using namespace paf;

extern "C" {
int32_t sceRegMgrSrvGetRegion(void);
int32_t sceErrorHistoryUpdateSequenceInfo(const void *info, int32_t flag);
const char *SceSystemSettingsCore_0277BC7A(void);
DataAccessor *SceSystemSettingsCore_51A8F9FA(void);
int32_t SceUdcd_FCD876FB(int32_t enable);
}

void formatByteSize(wstring *text, SceUInt64 size)
{
	wchar_t buf[16];
	if (size > 0x9C3C00ULL) {
		if (size > 0x270F00000ULL)
			sce_paf_swprintf(buf, 16, L"%llu GB", (size + 0x3FFFFFFFULL) >> 30);
		else
			sce_paf_swprintf(buf, 16, L"%llu MB", (size + 0xFFFFFULL) >> 20);
	} else {
		sce_paf_swprintf(buf, 16, L"%llu KB", (size + 0x3FFULL) >> 10);
	}
	text->assign(buf, sce_paf_wcslen(buf));
}

namespace {

static common::SharedPtr<AutoStartSettings> s_autoStartSettings;
static common::SharedPtr<LegalInformationController> s_legalInfoCtrl;
static NetCtlInfo *s_netCtlInfo = NULL;
static Element *s_usbChargeElem = NULL;

class UsbPowerConfirmDialogHandler : public CommonGuiDialogHandler {
public:
	UsbPowerConfirmDialogHandler(Element *elem, const char *value, ui::Widget *widget)
		: m_elem(elem), m_value(value), m_widget(widget)
	{
	}

	virtual ~UsbPowerConfirmDialogHandler()
	{
	}

	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		if (button == 4) {
			SceAppSettings_736A13B1(m_elem, m_value.c_str());
			DataAccessor *da = SceSystemSettingsCore_51A8F9FA();
			const string *key = SceAppSettings_EECA5057(m_elem, "key");
			da->setString(key->c_str(), m_value.c_str());
			SceInt32 enable = (sce_paf_strcmp(m_value.c_str(), "0") != 0) ? 1 : 0;
			SceUdcd_FCD876FB(enable);
		} else if (button == 5) {
			ui::CheckBox *cb = (m_widget != NULL &&
					    m_widget->IsInherit(ui::CheckBox::TypeName()))
						   ? static_cast<ui::CheckBox *>(m_widget)
						   : NULL;
			bool restore = (sce_paf_strcmp(m_value.c_str(), "0") == 0);
			cb->SetCheck(restore, -0.1f, false);
		}
		SceCommonGuiDialog_BC311DC0(dialogId);
	}

	Element *m_elem;
	string m_value;
	ui::Widget *m_widget;
};

template <typename T>
static inline T *findChildAs(ui::Widget *parent, const char *idName)
{
	return (parent->FindChild(IDParam(idName), 0) != NULL &&
		parent->FindChild(IDParam(idName), 0)->IsInherit(T::TypeName()))
		? (T *)parent->FindChild(IDParam(idName), 0)
		: NULL;
}

template <typename T>
static inline T *findChildAs(ui::Widget *parent, SceUInt32 idHash)
{
	return (parent->FindChild(IDParam("", idHash), 0) != NULL &&
		parent->FindChild(IDParam("", idHash), 0)->IsInherit(T::TypeName()))
		? (T *)parent->FindChild(IDParam("", idHash), 0)
		: NULL;
}

/* 0x81024df6 */
void onConsoleInfoStartPageTransition(const char *pageId, SceInt32 type, ui::Scene *page)
{
	aboutSystemOnPageInit(pageId);

	if (sce_paf_strcmp(pageId, "id_error_details") == 0) {
		ui::Text *title = findChildAs<ui::Text>(page, "main_page_title_text");
		ErrorHistoryEntry *entry = errorHistoryGetSelected();
		if (title != NULL && entry != NULL) {
			wstring wcode;
			common::Utf8ToUtf16(entry->errorCodeStr, &wcode);
			title->SetString(wcode);
		}
	}

	if (sce_paf_strcmp(pageId, "id_status") == 0) {
		if (type != 0) {
			delete s_netCtlInfo;
			s_netCtlInfo = NULL;
		} else {
			s_netCtlInfo = new NetCtlInfo(2);
		}
	}

	if (sce_paf_strcmp(pageId, "id_error_history") == 0) {
		int changed = errorHistoryRefresh();
		if (type == 1 && changed != 0)
			UIManager::reloadPage(false, NULL);
	}
}

/* 0x810250d4 */
void onConsoleInfoPageActivate(const char *pageId, SceInt32 type, ui::Scene *page)
{
	if (sce_paf_strcmp(pageId, "id_error_history") == 0 && errorHistoryCount() == 0) {
		Plugin *plugin = Plugin::Find("console_info_plugin");
		ui::Widget *listView = page->FindChild(IDParam("", 0x90531F74u), 0);
		ui::Widget *w = plugin->CreateWidget(listView, ui::Text::TypeName(),
						     IDParam("no_history"), IDParam("", 0));
		if (w != NULL && w->IsInherit(ui::Text::TypeName())) {
			ui::Text *text = (ui::Text *)w;
			text->SetAlign(text->m_align_x, 4, text->m_align_z, NULL);
			text->SetAnchor(text->m_anchor_x, 1, text->m_anchor_z, NULL);
			text->SetPos(math::v4(0.0f, 280.0f, 0.0f, 0.0f), NULL, 0x10000, 0,
				     0.0f, NULL, NULL);
			text->SetAdjust(2, text->m_adjust_y, text->m_adjust_z);
			text->SetAdjust(text->m_adjust_x, 2, text->m_adjust_z);
			text->SetColor(math::v4(1.0f, 1.0f, 1.0f, 1.0f), NULL, 0x10001, 0,
				       0.0f, NULL, NULL);
			wstring msg(plugin->GetString(IDParam("", 0x3D12ADF2u)));
			text->SetString(msg);
		}
		UIManager::focusDefaultWidget();
		return;
	}

	if (sce_paf_strcmp(pageId, "id_error_details") == 0 ||
	    sce_paf_strcmp(pageId, "id_about_system") == 0) {
		ui::Widget *listView = page->FindChild(IDParam("", 0x90531F74u), 0);
		listView->SetFocusDirection(1, IDParam("", 0x90531F74u));
	}

	if (sce_paf_strcmp(pageId, "id_auto_start") == 0)
		s_autoStartSettings->onPageActivate();

	if (sce_paf_strcmp(pageId, "id_legal_information") == 0 ||
	    sce_paf_strcmp(pageId, "id_system") == 0)
		s_legalInfoCtrl->onPageActivate(pageId, type, page);

	if (sce_paf_strcmp(pageId, "id_psmobile") == 0) {
		psmRuntimeCheckMemoryCard();
		psmRuntimeCreateOptionButton(page);
	}
}

/* 0x81025568 */
void onConsoleInfoPageDeactivate(const char *pageId, SceInt32 type, ui::Scene *page)
{
	aboutSystemOnPageClose(pageId);

	if (sce_paf_strcmp(pageId, "id_auto_start") == 0)
		s_autoStartSettings->onPageDeactivate();

	if (sce_paf_strcmp(pageId, "id_legal_information") == 0)
		s_legalInfoCtrl->onPageDeactivate(pageId, type, page);

	if (sce_paf_strcmp(pageId, "id_psmobile") == 0)
		PsMobileInfo::destroyInstance();
}

/* 0x81025656 */
SceInt32 onConsoleInfoCheckVisible(const char *elementId, bool *visible)
{
	if (elementId == NULL || visible == NULL)
		return (SceInt32)0x80100801u;

	if (aboutSystemCheckVisible(elementId, visible) > 0)
		return 0;

	if (mediaTransferCheckVisible(elementId, visible) > 0)
		return 0;

	if (sce_paf_strcmp(elementId, "id_status") == 0) {
		int enabled = 0;
		if (sceTelephonyInternalIsEnableWwan(&enabled) != 0 || enabled == 0)
			*visible = false;
		else
			*visible = true;
		return 0;
	}

	if (sce_paf_strcmp(elementId, "id_status_accumulated_time") == 0 &&
	    sceRegMgrSrvGetRegion() == 1) {
		*visible = false;
		return 0;
	}

	size_t prefixLen = sce_paf_strlen("id_error_history_");
	if (sce_paf_strncmp(elementId, "id_error_history_", prefixLen) == 0) {
		int idx = elementId[prefixLen] - '0';
		*visible = (errorHistoryGetEntry(idx)->errorCode != 0);
		return 0;
	}

	if (sce_paf_strcmp(elementId, "id_suggested_actions") == 0) {
		ErrorHistoryEntry *sel = errorHistoryGetSelected();
		*visible = (sel != NULL && sel->errorCodeStr[350] != 0);
		return 0;
	}

	if (system::Model::GetType() != 0) {
		if (sce_paf_strcmp(elementId, "id_use_system_button") == 0 ||
		    sce_paf_strcmp(elementId, "id_usb_charge") == 0) {
			*visible = false;
			return 0;
		}
	} else {
		if (sce_paf_strcmp(elementId, "id_hdmi_device_link") == 0 ||
		    sce_paf_strcmp(elementId, "id_remote_start") == 0) {
			*visible = false;
			return 0;
		}
	}

	*visible = true;
	return 0;
}

/* 0x810257ee */
SceInt32 onConsoleInfoPreCreate(const char *elementId, Element *element)
{
	if (elementId == NULL || element == NULL)
		return (SceInt32)0x80100801u;

	Plugin *plugin = Plugin::Find("console_info_plugin");
	if (plugin == NULL)
		return (SceInt32)0x801008A1u;

	aboutSystemPreCreate(elementId, element);

	if (sce_paf_strcmp(elementId, "id_status_transmit") == 0 && s_netCtlInfo != NULL) {
		wstring text(L"-");
		SceUInt32 active = 0;
		sce_paf_memcpy(&active, s_netCtlInfo->m_data, sizeof(active));
		if (active != 0) {
			SceUInt64 txBytes = 0;
			sce_paf_memcpy(&txBytes, s_netCtlInfo->m_data + 4, sizeof(txBytes));
			formatByteSize(&text, txBytes);
		}
		string utf8;
		common::Utf16ToUtf8(text, &utf8);
		SceAppSettings_736A13B1(element, utf8.c_str());
	}

	if (sce_paf_strcmp(elementId, "id_status_received") == 0 && s_netCtlInfo != NULL) {
		wstring text(L"-");
		SceUInt32 active = 0;
		sce_paf_memcpy(&active, s_netCtlInfo->m_data, sizeof(active));
		if (active != 0) {
			SceUInt64 rxBytes = 0;
			sce_paf_memcpy(&rxBytes, s_netCtlInfo->m_data + 12, sizeof(rxBytes));
			formatByteSize(&text, rxBytes);
		}
		string utf8;
		common::Utf16ToUtf8(text, &utf8);
		SceAppSettings_736A13B1(element, utf8.c_str());
	}

	if (sce_paf_strcmp(elementId, "id_status_accumulated_time") == 0 && s_netCtlInfo != NULL) {
		wstring text(L"");
		SceUInt32 secs = 0;
		sce_paf_memcpy(&secs, s_netCtlInfo->m_data, sizeof(secs));
		if (secs != 0) {
			int totalMins = (int)(secs / 60u);
			int totalHours = totalMins / 60;
			int days = totalHours / 24;
			int hours = totalHours % 24;
			int mins = totalMins % 60;

			wstring sep(L" ");
			int loc = plugin->m_locale;
			if (loc == 8 || loc == 16)
				sep = L"  ";

			if (days > 1) {
				wchar_t numBuf[6];
				sce_paf_swprintf(numBuf, 6, L"%d", days);
				const wchar_t *fmt = plugin->GetString(IDParam("", 0xF3C900E6u));
				wstring part = vshFormatMessage(fmt, numBuf);
				text.append(part.c_str(), part.size());
				text.append(sep.c_str(), sep.size());
			} else if (days == 1) {
				const wchar_t *s = plugin->GetString(IDParam("", 0xAF524F0Eu));
				text.append(s, sce_paf_wcslen(s));
				text.append(sep.c_str(), sep.size());
			}

			if (hours > 1 || (hours == 0 && days > 0)) {
				wchar_t numBuf[3];
				sce_paf_swprintf(numBuf, 3, L"%d", hours);
				const wchar_t *fmt = plugin->GetString(IDParam("", 0x95E84DEBu));
				wstring part = vshFormatMessage(fmt, numBuf);
				text.append(part.c_str(), part.size());
				text.append(sep.c_str(), sep.size());
			} else if (hours == 1) {
				const wchar_t *s = plugin->GetString(IDParam("", 0x3A1A5491u));
				text.append(s, sce_paf_wcslen(s));
				text.append(sep.c_str(), sep.size());
			}

			if (mins == 1) {
				const wchar_t *s = plugin->GetString(IDParam("", 0x7D9EEEB2u));
				text.append(s, sce_paf_wcslen(s));
			} else {
				wchar_t numBuf[3];
				sce_paf_swprintf(numBuf, 3, L"%d", mins);
				const wchar_t *fmt = plugin->GetString(IDParam("", 0x04A9BD22u));
				wstring part = vshFormatMessage(fmt, numBuf);
				text.append(part.c_str(), part.size());
			}
		} else {
			text = L"-";
		}
		string utf8;
		common::Utf16ToUtf8(text, &utf8);
		SceAppSettings_736A13B1(element, utf8.c_str());
	}

	if (sce_paf_strcmp(elementId, "id_status_transmit_date") == 0 && s_netCtlInfo != NULL) {
		SceUInt64 tick = 0;
		sce_paf_memcpy(&tick, s_netCtlInfo->m_data + 20, sizeof(tick));
		if (tick != 0) {
			datetime::DateTime dt = datetime::DateTime::ConvertRtcTickToDateTime(&tick);
			wchar_t buf[16];
			dt.Format(buf, 16, L"%x", false);
			string utf8;
			common::Utf16ToUtf8(buf, &utf8);
			SceAppSettings_736A13B1(element, utf8.c_str());
		} else {
			SceAppSettings_736A13B1(element, "-");
		}
	}

	if (sce_paf_strcmp(elementId, "id_error_date") == 0) {
		ErrorHistoryEntry *sel = errorHistoryGetSelected();
		SceUInt64 utcTick = 0;
		sce_paf_memcpy(&utcTick, sel->header + 8, sizeof(utcTick));
		SceUInt64 localTick = 0;
		rtc::ConvertUtcToLocalTime(&utcTick, &localTick);
		wstring dateStr = formatErrorDateTime(&localTick);
		wstring relStr = formatRelativeTime(&localTick);
		if (!relStr.empty()) {
			dateStr.append(L"\n", 1);
			dateStr.append(relStr.c_str(), relStr.size());
		}
		string utf8;
		common::Utf16ToUtf8(dateStr, &utf8);
		SceAppSettings_736A13B1(element, utf8.c_str());
	}

	if (sce_paf_strcmp(elementId, "id_error_code") == 0) {
		ErrorHistoryEntry *sel = errorHistoryGetSelected();
		SceAppSettings_736A13B1(element, sel->errorCodeStr);
	}

	if (sce_paf_strcmp(elementId, "id_error_application") == 0) {
		ErrorHistoryEntry *sel = errorHistoryGetSelected();
		SceUInt32 build = 0;
		sce_paf_memcpy(&build, sel->tail, sizeof(build));
		string appStr = formatSystemVersionWithBuild((const char *)(sel->tail + 12), build);
		wstring wapp;
		common::Utf8ToUtf16(appStr, &wapp);
		string utf8;
		common::Utf16ToUtf8(wapp, &utf8);
		SceAppSettings_736A13B1(element, utf8.c_str());
	}

	if (sce_paf_strcmp(elementId, "id_error_nat_type") == 0) {
		ErrorHistoryEntry *sel = errorHistoryGetSelected();
		int nat = 0;
		sce_paf_memcpy(&nat, sel->tail + 8, sizeof(nat));
		wstring natStr = formatNatTypeString(nat);
		string utf8;
		common::Utf16ToUtf8(natStr, &utf8);
		SceAppSettings_736A13B1(element, utf8.c_str());
	}

	if (sce_paf_strcmp(elementId, "id_error_system_software") == 0) {
		ErrorHistoryEntry *sel = errorHistoryGetSelected();
		SceUInt32 ver = 0;
		sce_paf_memcpy(&ver, sel->tail + 4, sizeof(ver));
		string verStr = formatBcdSystemVersion(ver);
		SceAppSettings_736A13B1(element, verStr.c_str());
	}

	if (sce_paf_strcmp(elementId, "id_error_message") == 0) {
		ErrorHistoryEntry *sel = errorHistoryGetSelected();
		string msgStr = truncateUtf8String(sel->errorCodeStr + 32);
		SceAppSettings_736A13B1(element, msgStr.c_str());
	}

	if (sce_paf_strcmp(elementId, "id_psmobile_version") == 0) {
		string ver = PsMobileInfo::getInstance()->getDisplayVersion();
		SceAppSettings_736A13B1(element, ver.c_str());
	}

	if (sce_paf_strcmp(elementId, "id_usb_charge") == 0)
		s_usbChargeElem = element;

	return 0;
}

/* 0x8102617e */
SceInt32 onConsoleInfoPostCreate(const char *elementId, ui::Widget *widget)
{
	if (elementId == NULL || widget == NULL)
		return (SceInt32)0x80100801u;

	if (Plugin::Find("system_settings_main") == NULL)
		return 0;
	Plugin *plugin = Plugin::Find("console_info_plugin");
	if (plugin == NULL)
		return 0;

	aboutSystemPostCreate(elementId, widget);

	if (sce_paf_strcmp(elementId, "id_legal_information_text") == 0)
		return s_legalInfoCtrl->onCreateRichText(elementId, widget);

	mediaTransferPostCreate(elementId, widget);
	if (s_autoStartSettings.get() != NULL)
		s_autoStartSettings->onPostCreate(elementId, widget);

	size_t prefixLen = sce_paf_strlen("id_error_history_");
	if (sce_paf_strncmp(elementId, "id_error_history_", prefixLen) == 0) {
		Plugin::TemplateOpenParam tplParam;
		plugin->TemplateOpen(widget, IDParam("", 0x333B4A9Du), tplParam);

		int idx = elementId[prefixLen] - '0';
		ErrorHistoryEntry *entry = errorHistoryGetEntry(idx);

		ui::Text *codeText = findChildAs<ui::Text>(widget, 0xD12CA650u);
		if (codeText != NULL) {
			wstring wcode;
			common::Utf8ToUtf16(entry->errorCodeStr, &wcode);
			codeText->SetString(wcode);
		}

		ui::Text *dateText = findChildAs<ui::Text>(widget, 0x422B9264u);
		if (dateText != NULL) {
			SceUInt64 utcTick = 0;
			sce_paf_memcpy(&utcTick, entry->header + 8, sizeof(utcTick));
			SceUInt64 localTick = 0;
			rtc::ConvertUtcToLocalTime(&utcTick, &localTick);
			wstring dateStr = formatErrorDateTime(&localTick);
			dateText->SetString(dateStr);
		}

		ui::Text *msgText = findChildAs<ui::Text>(widget, 0x8A59ACDDu);
		if (msgText != NULL) {
			wstring wmsg;
			common::Utf8ToUtf16(entry->errorCodeStr + 16, &wmsg);
			msgText->SetString(wmsg);
		}

		ui::Plane *newBadge = findChildAs<ui::Plane>(widget, 0x50CF6DB4u);
		if (newBadge != NULL) {
			if ((entry->header[1] & 1) == 0) {
				intrusive_ptr<graph::Surface> tex =
					plugin->GetTexture(IDParam("", 0x50CF6DB4u));
				newBadge->SetTexture(tex);
				newBadge->SetMetaAlpha(1.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
			} else {
				newBadge->SetMetaAlpha(0.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
			}
		}
	}

	return 0;
}

/* 0x81026a5a */
SceInt32 onConsoleInfoPress(const char *elementId, const char *newValue, ui::Widget *widget)
{
	if (elementId == NULL || widget == NULL)
		return (SceInt32)0x80100801u;

	Plugin *plugin = Plugin::Find("console_info_plugin");
	if (plugin == NULL)
		return (SceInt32)0x801008A1u;

	if (sce_paf_strcmp(elementId, "id_status_reset") == 0 && s_netCtlInfo != NULL) {
		s_netCtlInfo->getState();
		s_netCtlInfo->update();
		UIManager::reloadPage(false, NULL);
	}

	size_t prefixLen = sce_paf_strlen("id_error_history_");
	if (sce_paf_strncmp(elementId, "id_error_history_", prefixLen) == 0) {
		int idx = elementId[prefixLen] - '0';
		errorHistorySelect((unsigned int)idx);
		ui::Plane *newBadge = findChildAs<ui::Plane>(widget, 0x50CF6DB4u);
		if (newBadge != NULL && newBadge->m_meta_alpha == 1.0f) {
			intrusive_ptr<graph::Surface> empty;
			newBadge->SetTexture(empty);
			newBadge->SetMetaAlpha(0.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
			unsigned char seqInfo[32];
			sce_paf_memset(seqInfo, 0, sizeof(seqInfo));
			ErrorHistoryEntry *sel = errorHistoryGetSelected();
			if (sel != NULL) {
				seqInfo[0] = sel->header[2];
				seqInfo[1] = sel->header[1] | 1;
				sce_paf_memcpy(seqInfo + 8, sel->header + 8, 8);
				sceErrorHistoryUpdateSequenceInfo(seqInfo, 0);
			}
		}
	}

	if (sce_paf_strcmp(elementId, "id_suggested_actions") == 0) {
		class SuggestedActionsDialogHandler : public CommonGuiDialogHandler {
		public:
			virtual void operator()(SceInt32, SceInt32) {}
		};
		ErrorHistoryEntry *sel = errorHistoryGetSelected();
		if (sel != NULL) {
			CommonGuiMessageDetailsParam param;
			param.resourcePlugin = plugin;
			param.itemIds.resize(sel->suggestedActionCount, 0);
			for (SceSize i = 0; i < sel->suggestedActionCount; ++i)
				param.itemIds[i] = sel->suggestedActionIds[i];
			param.handler = new SuggestedActionsDialogHandler();
			SceCommonGuiDialog_5F13DF1F(&param);
		}
	}

	if (sce_paf_strcmp(elementId, "id_usb_charge") == 0) {
		UdcdUserDeviceState state;
		sce_paf_memset(&state, 0, sizeof(state));
		SceInt32 ret = sceUdcdGetDeviceState(&state);
		if (ret != 0)
			return ret;
		if (state.activation == SCE_UDCD_STATUS_ACTIVATED) {
			Plugin *ciPlugin = Plugin::Find("console_info_plugin");
			CommonGuiLayoutDialogParam param;
			param.resourcePlugin = ciPlugin;
			param.text = ciPlugin->GetString(IDParam("", 0xCFD0D2DCu));
			param.layout = SceCommonGuiDialog_6CD802FC;
			param.handler = new UsbPowerConfirmDialogHandler(
				s_usbChargeElem, newValue, widget);
			SceCommonGuiDialog_CCFCD9A6(&param);
			return (SceInt32)0x8010084Cu;
		}
		SceUdcd_FCD876FB(sce_paf_atoi(newValue) != 0);
	}

	if (sce_paf_strcmp(elementId, "id_use_system_button") == 0) {
		bool enable = (newValue != NULL && sce_paf_strcmp(newValue, "1") == 0);
		showUseSystemButtonConfirm(plugin, enable, widget);
		return (SceInt32)0x8010084Cu;
	}

	mediaTransferOnPress(elementId);
	if (sce_paf_strncmp(elementId, "id_auto_start_app_",
			    sce_paf_strlen("id_auto_start_app_")) == 0 &&
	    s_autoStartSettings.get() != NULL) {
		return s_autoStartSettings->onPress(elementId, newValue);
	}
	return 0;
}

/* 0x81027000 */
SceInt32 onConsoleInfoPress2(const char *elementId, const char *newValue, ui::Widget *widget)
{
	(void)widget;
	return mediaTransferOnPress2(elementId, newValue);
}

/* 0x8102700a */
void onConsoleInfoCustomEvent(SceInt32 event)
{
	SceUInt32 *ev = (SceUInt32 *)event;
	if (s_autoStartSettings.get() != NULL)
		s_autoStartSettings->onCustomEvent(ev);
	if (*ev == 0x10000003u) {
		const char *pageId = SceSystemSettingsCore_0277BC7A();
		if (sce_paf_strcmp(pageId, "id_error_history") == 0) {
			if (errorHistoryRefresh() != 0) {
				Plugin *plugin = Plugin::Find("console_info_plugin");
				const char *curPage = SceSystemSettingsCore_0277BC7A();
				ui::Scene *root = plugin->PageRoot(IDParam(curPage));
				if (root != NULL) {
					ui::Widget *noHist = root->FindChild(IDParam("no_history"), 0);
					if (noHist != NULL)
						noHist->Hide(0xff, new Timer(0.0f, 0, 0, -1, NULL), NULL, 0.0f);
				}
				UIManager::reloadPage(false, NULL);
			}
		} else if (sce_paf_strcmp(pageId, "id_psmobile") == 0) {
			PsMobileInfo::getInstance()->refresh();
			UIManager::reloadElement("id_psmobile_version", false);
		}
	}
}

static UIManagerCallbacks s_consoleInfoCallbacks = {
	onConsoleInfoStartPageTransition,
	onConsoleInfoPageActivate,
	onConsoleInfoPageDeactivate,
	onConsoleInfoCheckVisible,
	onConsoleInfoPreCreate,
	onConsoleInfoPostCreate,
	onConsoleInfoPress,
	onConsoleInfoPress2,
	onConsoleInfoCustomEvent,
};

} /* namespace */

/* 0x81024a08 */
void consoleInfoPluginInit(Plugin *plugin)
{
	s_autoStartSettings = common::SharedPtr<AutoStartSettings>(new AutoStartSettings());
	s_autoStartSettings->onPluginInit(plugin);

	s_legalInfoCtrl = common::SharedPtr<LegalInformationController>(
		new LegalInformationController());
	s_legalInfoCtrl->init(plugin);

	plugin->SetInterface(1, &s_consoleInfoCallbacks);
	errorHistoryInit();
}

/* 0x81024c8e */
void consoleInfoPluginStart(Plugin *plugin)
{
	s_autoStartSettings->onPluginStart(plugin);
	s_legalInfoCtrl->onPluginStart(plugin);
}

/* 0x81024cb4 */
void consoleInfoPluginStop(Plugin *plugin)
{
	s_autoStartSettings->onPluginStop(plugin);
	s_legalInfoCtrl->onPluginStop(plugin);
}

/* 0x81024cda */
void consoleInfoPluginExit(Plugin *plugin)
{
	s_autoStartSettings->onPluginExit(plugin);
	s_autoStartSettings.reset();
	s_legalInfoCtrl->term();
	s_legalInfoCtrl.reset();
	errorHistoryTerm();
	setDebugGestureListenerEnabled(false);
}
