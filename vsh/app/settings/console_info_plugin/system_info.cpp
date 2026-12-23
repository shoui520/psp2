/*
 * SceSettings console_info_plugin System Information & Network Status
 * (0x810280bc..0x81029600, 0x8102ef54..0x81030b1e CEX):
 * System software version, MAC address (Wi-Fi & USB Ethernet), telephony IDs,
 * hidden debug gesture listener, "Use System Button" confirmation, and NetCtl status.
 */
#include <scetypes.h>
#include <kernel/iofilemgr.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/string>
#include <std/vector>
#include <common/char_encoding.h>
#include <common/encoded_string.h>
#include <common/shared_ptr.h>
#include <file/localfile.h>
#include <framework.h>
#include <graphics/surface/surface.h>
#include <inputdevice/inputlistener.h>
#include <inputdevice/pad.h>
#include <plugin.h>
#include <system/system.h>
#include <widget/w_appicon_simple.h>
#include <widget/w_check_box.h>
#include <widget/w_list_item.h>
#include <widget/w_list_view.h>
#include <widget/w_plane.h>
#include <widget/w_text.h>
#include <widget/core/environment.h>
#include <widget/core/handler.h>
#include <element_types.h>
#include <ui_manager/ui_manager.h>
#include <telephony_internal.h>
#include <vsh/app/settings/telephony_settings_plugin/src/common/tel_settings_ipc_ext.h>
#include <index_dat.h>
#include "../common/storage_util.h"
#include "../common/white_list_info.h"
#include "console_info_plugin.h"

extern void shellSizeTextKb(paf::wstring *text, SceUInt32 sizeKb);

using namespace paf;

extern "C" {
int32_t sceSblPmMgrGetCurrentMode(int32_t *mode);
int32_t sceSblQafMgrIsAllowAllDebugMenuDisplay(void);
int32_t sceSblQafMgrIsAllowLimitedDebugMenuDisplay(void);
int32_t sceSblQafMgrIsAllowMinimumDebugMenuDisplay(void);
int32_t vshSblUtMgrHasStoreFlag(void);
int32_t vshSblAimgrGetPscode(uint16_t *pscode);
int32_t sceAppMgrGameDataMount(const char *appPath, const char *patchPath,
			       const char *rifPath, char *mountPoint);
int32_t sceAppMgrUmount(const char *mountPoint);
int32_t sceAppMgrLaunchAppByName(uint32_t flags, const char *name, const char *param);
uint64_t sceKernelGetProcessTimeWide(void);
int32_t sceShellUtilLock(uint32_t type);
int32_t sceShellUtilUnlock(uint32_t type);
int32_t SceShellUtil_F75C684D(bool enable);
int32_t SceSystemSettingsCore_5EBE3059(const char *afterId, const char *newId);
Element *SceSystemSettingsCore_15E54A2D(const char *id);
int32_t SceNetInternal_235DE96C(int32_t type, void *buf, int32_t count);
int32_t SceNetCtl_8F2C2053(int32_t type, void *info);
int32_t SceNetCtl_0815CAC5(int32_t type);
int32_t SceCommonGuiDialog_6CE14F66(Plugin *plugin, const wstring *title, const wstring *msg,
				    void *param, void (*cb)(int, int, void *), void *userData);
int32_t SceCommonGuiDialog_BC311DC0(void);
}

extern void *SceCommonGuiDialog_6CD802FC;

struct UseSystemButtonCtx {
	bool enable;
	ui::Widget *widget;
};

/* 0x810294aa */
static void onUseSystemButtonConfirmResult(int dialogId, int result, void *userData)
{
	(void)dialogId;
	UseSystemButtonCtx *ctx = (UseSystemButtonCtx *)userData;
	SceCommonGuiDialog_BC311DC0();

	if (result == 4) {
		sceShellUtilLock(0x700);
		bool en = ctx->enable;
		SceShellUtil_F75C684D(en);
		Framework *fw = Framework::Instance();
		ScePafWidget_75FB31F1(fw->GetEnvironmentInstance(), en);
		sceShellUtilUnlock(0x700);

		ui::ListItem *item = ui::ListItem::GetListItem(ctx->widget);
		int seg = item->GetSegmentIndex();
		int cell = item->GetCellIndex();
		ui::ListView *lv = item->GetListView();
		if (lv != NULL)
			lv->SetFocus(seg, cell, (ui::ListView::FocusAlignType)3, NULL);

		Element *elem = SceSystemSettingsCore_15E54A2D("id_use_system_button");
		if (elem != NULL) {
			string *key = SceAppSettings_EECA5057(elem, "key");
			DataAccessor *accessor = SceSystemSettingsCore_51A8F9FA();
			accessor->setInt(key->c_str(), ctx->enable ? 1 : 0);
		}
	} else {
		ui::CheckBox *cb = (ctx->widget != NULL && ctx->widget->IsInherit(ui::CheckBox::TypeName()))
			? (ui::CheckBox *)ctx->widget : NULL;
		if (cb != NULL)
			cb->SetCheck(!ctx->enable, 0.0f, false);
	}
	delete ctx;
}

/* 0x8102938c */
void showUseSystemButtonConfirm(Plugin *plugin, bool enable, ui::Widget *widget)
{
	UseSystemButtonCtx *ctx = new UseSystemButtonCtx();
	ctx->enable = enable;
	ctx->widget = widget;

	wstring msg(plugin->GetString(IDParam("", 0xD9C87BDDu)));
	wstring title;
	SceCommonGuiDialog_6CE14F66(plugin, &title, &msg, &SceCommonGuiDialog_6CD802FC,
				    onUseSystemButtonConfirmResult, ctx);
}

/* 0x81029598 */
SceInt32 NetCtlInfo::update()
{
	sce_paf_memset(this, 0, 0x40u);
	m_size = 64;
	return SceNetCtl_8F2C2053(m_type, this);
}

/* 0x810295b2 */
NetCtlInfo::NetCtlInfo(int type)
	: m_size(0),
	  m_type(type),
	  m_pad(0)
{
	sce_paf_memset(m_data, 0, sizeof(m_data));
	update();
}

/* 0x810295f6 */
SceInt32 NetCtlInfo::getState()
{
	return SceNetCtl_0815CAC5(m_type);
}

namespace {

struct ProductCodeEntry {
	const char *name;
	SceUInt32 code;
};

static const ProductCodeEntry kProductCodes[18] = {
	{ "TEST",     0x100 },
	{ "TOOL",     0x101 },
	{ "DEX",      0x102 },
	{ "CEX_J1",   0x103 },
	{ "CEX_UC2",  0x104 },
	{ "CEX_CEL",  0x105 },
	{ "CEX_KR2",  0x106 },
	{ "CEX_CEK",  0x107 },
	{ "CEX_MX2",  0x108 },
	{ "CEX_AU3",  0x109 },
	{ "CEX_E12",  0x10A },
	{ "CEX_TW1",  0x10B },
	{ "CEX_RU3",  0x10C },
	{ "CEX_CN9",  0x10D },
	{ "CEX_HK5",  0x10E },
	{ "CEX_RSV1", 0x10F },
	{ "CEX_RSV2", 0x110 },
	{ "CEX_RSV3", 0x111 },
};

/* 0x81027f64 */
static void addAppLaunchListVersionLabel(int titleOnly)
{
	string info;
	gameWhiteListGetVersionInfo(&info);
	LabelElement *elem = new LabelElement(true);
	SceAppSettings_5FD4997E(elem, "id", "AppLaunchListVersionInfo");
	if (titleOnly != 0) {
		SceAppSettings_5FD4997E(elem, "title", info.c_str());
	} else {
		SceAppSettings_5FD4997E(elem, "title", "App Launch List Version Info");
		SceAppSettings_736A13B1(elem, info.c_str());
	}
	UIManager::addElement(NULL, elem);
}

/* 0x81028630 */
static void addProductCodeLabel(int titleOnly)
{
	SceUInt16 pscode[4];
	vshSblAimgrGetPscode(pscode);

	const char *name = "-";
	for (unsigned int i = 0; i < 18; ++i) {
		if (kProductCodes[i].code == pscode[1]) {
			name = kProductCodes[i].name;
			break;
		}
	}

	LabelElement *elem = new LabelElement(true);
	SceAppSettings_5FD4997E(elem, "id", "product_code");
	if (titleOnly != 0) {
		SceAppSettings_5FD4997E(elem, "title", name);
	} else {
		SceAppSettings_5FD4997E(elem, "title", "Product Code");
		SceAppSettings_736A13B1(elem, name);
	}
	UIManager::addElement(NULL, elem);
}

/* 0x81028924 */
static void addPsmIndexDatLabels(void)
{
	char mountPoint[16];
	sce_paf_memset(mountPoint, 0, sizeof(mountPoint));
	string appPath("ux0:app/");
	appPath += "PCSI00011";

	if (sceAppMgrGameDataMount(appPath.c_str(), NULL, NULL, mountPoint) != 0)
		return;

	string indexPath(mountPoint);
	indexPath += "index.dat";
	int err = 0;
	common::SharedPtr<File> file = LocalFile::Open(indexPath.c_str(), SCE_O_RDONLY, 0, &err);
	if (err == 0 && file.get() != NULL) {
		SceOff fileSize = file->GetFileSize();
		if (fileSize > 0) {
			char *buf = (char *)sce_paf_malloc((size_t)fileSize);
			if (buf != NULL) {
				if (file->Read(buf, (size_t)fileSize) == (int)fileSize) {
					file->Close();
					sceAppMgrUmount(mountPoint);

					vector<string> lines;
					SplitIndexString(lines, string(buf), string("\r\n"), 4);
					sce_paf_free(buf);

					unsigned int count = lines.size() >= 3 ? 3u : (unsigned int)lines.size();
					for (unsigned int i = 0; i < count; ++i) {
						vector<string> parts;
						SplitIndexString(parts, lines[i], string(": "), 3);
						if (parts.size() == 2) {
							LabelElement *elem = new LabelElement(true);
							SceAppSettings_5FD4997E(elem, "id", parts[0].c_str());
							SceAppSettings_5FD4997E(elem, "title", parts[0].c_str());
							SceAppSettings_736A13B1(elem, parts[1].c_str());
							UIManager::addElement(NULL, elem);
						}
					}
					return;
				}
				sce_paf_free(buf);
			}
		}
	}
}

/* 0x81028fca */
static void addIndexDatLabels(int titleOnly)
{
	IndexDatEntry entries[INDEX_DAT_MAX_ENTRIES];
	if (ReadIndexDat(entries) != 0)
		return;

	if (titleOnly == 1) {
		int secRevIdx = -1;
		for (int i = 0; i < INDEX_DAT_MAX_ENTRIES; ++i) {
			if (entries[i].key == "")
				break;
			if (entries[i].key == "security-revision")
				secRevIdx = i;
			if (entries[i].key == "sys-revision" || entries[i].key == "vsh-revision") {
				if (secRevIdx >= 0 && secRevIdx < INDEX_DAT_MAX_ENTRIES) {
					entries[secRevIdx].value += ", ";
					entries[secRevIdx].value.append(entries[i].value);
				}
				entries[i].value = "";
			}
			if (entries[i].key == "security-repository-path" ||
			    entries[i].key == "sys-repository-path" ||
			    entries[i].key == "vsh-repository-path") {
				entries[i].value = "";
			}
		}
	}

	for (int i = 0; i < INDEX_DAT_MAX_ENTRIES; ++i) {
		if (entries[i].key == "")
			break;
		if (entries[i].value != "") {
			LabelElement *elem = new LabelElement(true);
			SceAppSettings_5FD4997E(elem, "id", entries[i].key.c_str());
			if (titleOnly != 0) {
				SceAppSettings_5FD4997E(elem, "title", entries[i].value.c_str());
			} else {
				SceAppSettings_5FD4997E(elem, "title", entries[i].key.c_str());
				SceAppSettings_736A13B1(elem, entries[i].value.c_str());
			}
			UIManager::addElement(NULL, elem);
		}
	}
}

/* 0x8127fa2c */
class DebugGestureListenerA : public inputdevice::InputGestureListener {
public:
	DebugGestureListenerA()
		: m_state(0),
		  m_startTime(0)
	{
	}

	virtual ~DebugGestureListenerA() {}

	virtual void OnUpdate(const inputdevice::Data *data)
	{
		SceUInt32 buttons = data->m_pad_data->buttons;
		if (buttons == data->m_pad_data_pre->buttons)
			return;
		if (m_state == 3)
			return;

		if (buttons == 0xC84u) {
			m_state = 1;
			m_startTime = sceKernelGetProcessTimeWide();
		} else if (data->m_pad_data_pre->buttons == 0xC84u) {
			if (m_startTime + 5000000ULL >= sceKernelGetProcessTimeWide())
				m_state = 0;
			else
				m_state = 2;
		} else if (buttons == 0x200u && m_state == 2) {
			m_state = 3;
			addIndexDatLabels(0);
			addPsmIndexDatLabels();
			addProductCodeLabel(0);
			addRegistryVersionLabel(0);
			addAppLaunchListVersionLabel(0);
		} else if ((buttons & ~0xC84u) != 0) {
			m_state = 0;
		}
	}

	SceInt32 m_state;
	SceUInt64 m_startTime;
};

/* 0x8127fa50 */
class DebugGestureListenerB : public inputdevice::InputGestureListener {
public:
	DebugGestureListenerB()
		: m_state(0),
		  m_startTime(0)
	{
	}

	virtual ~DebugGestureListenerB() {}

	virtual void OnUpdate(const inputdevice::Data *data)
	{
		SceUInt32 buttons = data->m_pad_data->buttons;
		SceUInt32 curRx = data->m_pad_data->rx;
		SceUInt32 prevRx = data->m_pad_data_pre->rx;
		if (buttons == data->m_pad_data_pre->buttons &&
		    ((curRx > 0xB4u && prevRx > 0xB4u) || (curRx < 0xB4u && prevRx < 0xB4u)))
			return;

		if (m_state == 0) {
			if (buttons == 0 && curRx > 0xB4u)
				m_state = 1;
		} else if (m_state == 1) {
			if (buttons == 0x800u && curRx > 0xB4u)
				m_state = 2;
			else
				m_state = 0;
		} else if (m_state == 2) {
			if (buttons == 0x801u && curRx > 0xB4u) {
				m_state = 3;
				m_startTime = sceKernelGetProcessTimeWide();
			} else {
				m_state = 0;
			}
		} else {
			if (m_state == 3) {
				if (buttons == 0 && sce_paf_abs((int)curRx) < 180) {
					if (m_startTime + 5000000ULL >= sceKernelGetProcessTimeWide())
						m_state = 0;
					else
						m_state = 4;
					return;
				}
				if ((buttons & ~0x801u) != 0) {
					m_state = 0;
					return;
				}
			}
			if (m_state == 4 || m_state == 5) {
				if (buttons == 0x300u) {
					m_state = 6;
					addIndexDatLabels(1);
					addProductCodeLabel(1);
					addRegistryVersionLabel(1);
					addAppLaunchListVersionLabel(1);
				} else if ((buttons & ~0x300u) != 0) {
					m_state = 0;
				} else if (m_state == 4 && (buttons & 0x300u) != 0) {
					m_state = 5;
				} else if (m_state == 5 && buttons == 0) {
					m_state = 0;
				}
			}
		}
	}

	SceInt32 m_state;
	SceUInt64 m_startTime;
};

} /* anonymous namespace */

/* 0x810280bc */
void setDebugGestureListenerEnabled(bool enable)
{
	static common::SharedPtr<inputdevice::InputListener> s_listener;

	if (enable) {
		if (sceSblQafMgrIsAllowAllDebugMenuDisplay() != 0 ||
		    sceSblQafMgrIsAllowLimitedDebugMenuDisplay() != 0 ||
		    sceSblQafMgrIsAllowMinimumDebugMenuDisplay() != 0 ||
		    vshSblUtMgrHasStoreFlag() != 0) {
			s_listener = common::SharedPtr<inputdevice::InputListener>(
				new DebugGestureListenerA());
		} else {
			s_listener = common::SharedPtr<inputdevice::InputListener>(
				new DebugGestureListenerB());
		}
		inputdevice::AddInputListener(s_listener);
	} else {
		inputdevice::DelInputListener(s_listener);
		s_listener.reset();
	}
}

/* 0x8102ef54 */
void aboutSystemOnPageInit(const char *pageId)
{
	if (sce_paf_strcmp(pageId, "id_about_system") == 0)
		setDebugGestureListenerEnabled(true);
	if (ScePafMisc_B7CFFF5C() != 0)
		SceSystemSettingsCore_5EBE3059("id_mac_address", "id_mac_address_usb");
}

/* 0x8102ef8a */
void aboutSystemOnPageClose(const char *pageId)
{
	if (sce_paf_strcmp(pageId, "id_about_system") == 0)
		setDebugGestureListenerEnabled(false);
}

/* 0x8102efa4 */
int aboutSystemCheckVisible(const char *elementId, bool *visible)
{
	if (sce_paf_strcmp(elementId, "id_mac_address_usb") == 0) {
		*visible = (ScePafMisc_B7CFFF5C() != 0);
		return 1;
	}

	if (sce_paf_strcmp(elementId, "id_phone_number") == 0 ||
	    sce_paf_strcmp(elementId, "id_imei") == 0 ||
	    sce_paf_strcmp(elementId, "id_iccid") == 0 ||
	    sce_paf_strcmp(elementId, "id_com_firm_rev") == 0) {
		int enabled = 0;
		if (sceTelephonyInternalIsEnableWwan(&enabled) != 0 || enabled == 0) {
			*visible = false;
			return 1;
		}
		if (sce_paf_strcmp(elementId, "id_com_firm_rev") == 0) {
			*visible = false;
			int mode = 0;
			if (sceSblPmMgrGetCurrentMode(&mode) == 0 && mode == 1)
				*visible = true;
			return 1;
		}
	}
	return 0;
}

/* 0x8102f090 */
string formatMacAddress(int type)
{
	int netType;
	if (type == 0)
		netType = 4;
	else if (type == 1)
		netType = 1;
	else
		return string("-");

	unsigned char buf[128];
	if (SceNetInternal_235DE96C(netType, buf, 1) == 1) {
		char macStr[18];
		sce_paf_snprintf(macStr, sizeof(macStr), "%02X:%02X:%02X:%02X:%02X:%02X",
				 buf[80], buf[81], buf[82], buf[83], buf[84], buf[85]);
		return string(macStr);
	}
	return string("-");
}

#if FW_TYPE_TOOL
/* 0x8102f19c TOOL */
static string formatSystemSoftwareVersion(void)
{
	IndexDatEntry entries[INDEX_DAT_MAX_ENTRIES];
	if (ReadIndexDat(entries) != 0) {
		sce_paf_printf_dummy();
		return string("-");
	}
	for (int i = 0; i < INDEX_DAT_MAX_ENTRIES; ++i) {
		if (entries[i].key == "release") {
			const char *val = entries[i].value.c_str();
			char dst[32];
			sce_paf_snprintf(dst, sizeof(dst), "%d.%03d.%03d",
					 (val[2] - '0') * 10 + (val[3] - '0'),
					 (val[4] - '0') * 100 + (val[5] - '0') * 10 + (val[6] - '0'),
					 (val[7] - '0') * 100 + (val[8] - '0') * 10 + (val[9] - '0'));
			return string(dst);
		}
		if (entries[i].key == "")
			break;
	}
	return string("-");
}
#endif

/* 0x8102f1a8 */
SceInt32 aboutSystemPreCreate(const char *elementId, Element *element)
{
	Plugin *plugin = Plugin::Find("console_info_plugin");

	if (sce_paf_strcmp(elementId, "id_system_software") == 0) {
#if FW_TYPE_TOOL
		string verStr = formatSystemSoftwareVersion();
#else
		SceKernelSystemSwVersion fwInfo;
		fwInfo.size = sizeof(fwInfo);
		string verStr;
		if (sceKernelGetSystemSwVersion(&fwInfo) != 0)
			verStr = "-";
		else
			verStr = fwInfo.versionString;
#endif
		SceAppSettings_736A13B1(element, verStr.c_str());
	}

	if (sce_paf_strcmp(elementId, "id_mac_address") == 0) {
		if (ScePafMisc_B7CFFF5C() != 0) {
			wstring label(plugin->GetString(IDParam("", 0x88949CE2u)));
			string utf8;
			common::Utf16ToUtf8(label, &utf8);
			SceAppSettings_5FD4997E(element, "title", utf8.c_str());
		}
		string mac = formatMacAddress(0);
		SceAppSettings_736A13B1(element, mac.c_str());
	}

	if (sce_paf_strcmp(elementId, "id_mac_address_usb") == 0) {
		string mac = formatMacAddress(1);
		SceAppSettings_736A13B1(element, mac.c_str());
	}

	if (sce_paf_strcmp(elementId, "id_phone_number") == 0) {
		char phoneBuf[33];
		if (sceTelephonyInternalGetPhoneNumber(phoneBuf) != 0)
			sce_paf_strncpy(phoneBuf, "-", sizeof(phoneBuf));
		SceAppSettings_736A13B1(element, phoneBuf);
	}

	if (sce_paf_strcmp(elementId, "id_imei") == 0) {
		char imeiBuf[32];
		if (sceTelephonyInternalGetImei(imeiBuf) != 0) {
			SceAppSettings_736A13B1(element, "-");
			return 0;
		}
		string imei(imeiBuf);
		if (imei.size() == 15) {
			imei.insert(2, "-");
			imei.insert(9, "-");
			imei.insert(16, "-");
		}
		SceAppSettings_736A13B1(element, imei.c_str());
	}

	if (sce_paf_strcmp(elementId, "id_iccid") == 0) {
		char iccidBuf[21];
		if (sceTelephonyInternalGetIccid(iccidBuf) != 0)
			sce_paf_strncpy(iccidBuf, "-", sizeof(iccidBuf));
		SceAppSettings_736A13B1(element, iccidBuf);
	}

	if (sce_paf_strcmp(elementId, "id_com_firm_rev") == 0) {
		char comFirmRevBuf[33];
		if (sceTelephonyInternalGetComFirmRev(comFirmRevBuf) != 0)
			sce_paf_strncpy(comFirmRevBuf, "-", sizeof(comFirmRevBuf));
		SceAppSettings_736A13B1(element, comFirmRevBuf);
	}

	return 0;
}

/* 0x8102f558 */
static void onManageContentPress(SceInt32 eventId, ui::Handler *handler,
				 ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	(void)userData;
	sceAppMgrLaunchAppByName(0x20000, "NPXS10026", "mc_mgmt");
}

/* 0x810309ca */
static void onMacAddrUpdateCb(SceInt32 eventId, ui::Handler *handler,
			      ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	(void)userData;
	ui::Text *text = (handler != NULL &&
			  ((ui::Widget *)handler)->IsInherit(ui::Text::TypeName()))
		? (ui::Text *)handler : NULL;
	string mac = formatMacAddress(1);
	common::EncodedString enc;
	wstring wmac = ScePafMisc_1BE491D4(ScePafMisc_09BAD2FF(&enc, mac, 1));
	ScePafMisc_B45A7521(&enc);

	wstring cur;
	text->GetString(cur);
	if (wmac != cur)
		text->SetString(wmac);
}

/* 0x81030ab4 */
static void onFocusTimerCb(SceInt32 eventId, ui::Handler *handler,
			   ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	(void)userData;
	ui::Widget *w = (ui::Widget *)handler;
	w->SetFocus((ui::Widget::SetFocusInfo *)NULL);
	if (w != Framework::Instance()->GetEnvironmentInstance()->m_focus_widget)
		w->SetTimerListener(0x01000000, 16.0f,
				    new ui::EventCBListener(onFocusTimerCb, NULL));
}

/* 0x81030b1e */
static void onMcLayoutCb(SceInt32 eventId, ui::Handler *handler,
			 ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	(void)userData;
	ui::Text *text = (ui::Text *)handler;
	uint32_t lineCount = 0;
	text->GetLineCount(lineCount);
	float deltaY = (float)((int32_t)lineCount - 2) * 26.0f;
	if (lineCount != 2) {
		ui::Widget *mcItem = text->m_parent->FindChild(IDParam("id_memory_card"), 0);
		ui::Widget *line2 = mcItem->FindChild(IDParam("mc_line2"), 0);
		math::v4 pos = line2->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		math::v4 offset(0.0f, deltaY, 0.0f, 0.0f);
		line2->SetPos(pos - offset, NULL, 0x10000, 0, 0.0f, NULL, NULL);

		mcItem = text->m_parent->FindChild(IDParam("id_memory_card"), 0);
		ui::Widget *plane = mcItem->FindChild(IDParam("", 0x56C51469u), 0);
		math::v4 size = *plane->GetSize(0);
		plane->SetSize(size + offset, NULL, 0x10004, 0, 0.0f, NULL, NULL);

		char heightBuf[8];
		sce_paf_snprintf(heightBuf, sizeof(heightBuf), "%d",
				 (int)plane->GetSize(0)->extract_y());
		Element *elem = SceSystemSettingsCore_15E54A2D("id_memory_card");
		SceAppSettings_5FD4997E(elem, "height", heightBuf);
	}
}

/* 0x8102f574 */
SceInt32 aboutSystemPostCreate(const char *elementId, ui::Widget *widget)
{
	Plugin *plugin = Plugin::Find("console_info_plugin");

	if (sce_paf_strcmp(elementId, "id_memory_card") == 0) {
		ui::Widget *titleWidget = widget->FindChild(IDParam("", 0x2FBCDEAEu), 0);

		ui::Text *mcManage = (ui::Text *)plugin->CreateWidget(
			titleWidget, ui::Text::TypeName(),
			IDParam("mc_manage_content"), IDParam("", 0x22CE9D54u));
		mcManage->SetString(wstring(plugin->GetString(IDParam("", 0xF9149E84u))));
		mcManage->SetAlign(1, 6, 0, NULL);
		mcManage->SetAnchor(1, 7, 4, NULL);
		mcManage->SetPos(math::v4(390.0f, 18.0f, 0.0f, 0.0f), NULL, 0x10000, 0,
				 0.0f, NULL, NULL);
		mcManage->SetAdjust(mcManage->m_adjust_x, 2, mcManage->m_adjust_z);
		mcManage->SetSize(math::v4(292.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10004, 0,
				  0.0f, NULL, NULL);
		mcManage->AddEventListener(0x00100004,
					   new ui::EventCBListener(onMcLayoutCb, NULL), true);

		wstring mcTitleStr(plugin->GetString(IDParam("", 0xEA65CDF5u)));
		mcTitleStr.append(L"\n");
		mcTitleStr.append(plugin->GetString(IDParam("", 0x30DB2375u)));

		ui::Text *mcTitle = (ui::Text *)plugin->CreateWidget(
			mcManage, ui::Text::TypeName(),
			IDParam("mc_title"), IDParam("", 0x22CE9D54u));
		mcTitle->SetString(mcTitleStr);
		mcTitle->SetAnchor(1, 1, 4, NULL);
		mcTitle->SetAlign(1, 6, 0, NULL);
		mcTitle->SetAnchor(mcTitle->m_anchor_x, 6, mcTitle->m_anchor_z, NULL);
		mcTitle->SetPos(math::v4(0.0f, -50.0f, 0.0f, 0.0f), NULL, 0x10000, 0,
				0.0f, NULL, NULL);
		mcTitle->SetLayoutAttribute(graph::TextLayoutAttribute_LinePitch, 30.0f);
		mcTitle->SetAdjust(2, 2, 0);

		SceUInt64 maxSize = 0;
		SceUInt64 freeSize = 0;
		wstring mcValueStr;
		if (vshGetVolumeSize("ux0:", &maxSize, &freeSize) != 0) {
			mcValueStr = L"-";
		} else {
			wstring capStr;
			shellSizeTextKb(&capStr, (SceUInt32)(maxSize >> 10));
			mcValueStr = capStr;
		}
		mcValueStr.append(L"\n");
		{
			SceUInt64 maxSize2 = 0;
			SceUInt64 freeSize2 = 0;
			wstring freeStr;
			if (vshGetVolumeSize("ux0:", &maxSize2, &freeSize2) != 0) {
				freeStr = L"-";
			} else {
				wstring tmp;
				shellSizeTextKb(&tmp, (SceUInt32)(freeSize2 >> 10));
				freeStr = tmp;
			}
			mcValueStr.append(freeStr.c_str(), freeStr.size());
		}

		ui::Text *mcValue = (ui::Text *)plugin->CreateWidget(
			mcTitle, ui::Text::TypeName(),
			IDParam("mc_value"), IDParam("", 0x22CE9D54u));
		mcValue->SetString(mcValueStr);
		mcValue->SetAnchor(2, 2, 4, NULL);
		mcValue->SetAlign(1, 2, 0, NULL);
		mcValue->SetPos(math::v4(26.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10000, 0,
				0.0f, NULL, NULL);
		mcValue->SetLayoutAttribute(graph::TextLayoutAttribute_LinePitch, 30.0f);
		mcValue->SetAdjust(2, 2, 0);

		ui::AppIconSimple *icon = new ui::AppIconSimple(titleWidget, NULL);
		icon->SetAnchor(1, 7, 4, NULL);
		icon->SetPos(math::v4(724.0f, 12.0f, 0.0f, 0.0f), NULL, 0x10000, 0,
			     0.0f, NULL, NULL);
		intrusive_ptr<graph::Surface> tex = plugin->GetTexture(IDParam("", 0x5D38829Eu));
		icon->SetSize(math::v4((float)tex->GetWidth(), (float)tex->GetHeight(), 0.0f, 0.0f),
			      NULL, 0x10004, 0, 0.0f, NULL, NULL);
		icon->SetTexture(plugin->GetTexture(IDParam("", 0x5D38829Eu)), 0, 0);
		icon->AddEventListener(0x10000001,
				       new ui::EventCBListener(onManageContentPress, NULL), true);
		icon->EnableTap(true);
		icon->SetTimerListener(0x01000000, 16.0f,
				       new ui::EventCBListener(onFocusTimerCb, icon));

		ui::FocusShape shape;
		shape.m_shape = 4;
		ui::ResolutionData *resData = new ui::ResolutionData();
		resData->m_id = 0;
		resData->m_value[0] = 80.0f;
		resData->m_value[1] = 80.0f;
		resData->m_value[2] = 0.0f;
		shape.m_size_array.clear();
		shape.m_size_array.push_back(*resData);
		ScePafWidget_13B246E0(icon, &shape);

		tex = plugin->GetTexture(IDParam("", 0x5B04453Fu));
		uint32_t marginBottom = tex->GetMarginBottom();
		uint32_t marginTop = tex->GetMarginTop();

		ui::Plane *line1 = (ui::Plane *)plugin->CreateWidget(
			titleWidget, ui::Plane::TypeName(),
			IDParam("mc_line1"), IDParam("", 0));
		line1->SetAnchor(1, 7, 4, NULL);
		line1->SetAlign(1, line1->m_align_y, line1->m_align_z, NULL);
		line1->SetPos(math::v4(0.0f, 54.0f, 0.0f, 0.0f), NULL, 0x10000, 0,
			      0.0f, NULL, NULL);
		line1->SetSize(math::v4(760.0f,
					(float)(SceUInt32)(tex->GetHeight() - marginTop - marginBottom),
					0.0f, 0.0f),
			       NULL, 0x10004, 0, 0.0f, NULL, NULL);
		line1->SetTexture(tex, 0, 0);

		ui::Plane *line2 = (ui::Plane *)plugin->CreateWidget(
			titleWidget, ui::Plane::TypeName(),
			IDParam("mc_line2"), IDParam("", 0));
		line2->SetAnchor(1, 7, 4, NULL);
		line2->SetAlign(1, line2->m_align_y, line2->m_align_z, NULL);
		line2->SetPos(math::v4(0.0f, -108.0f, 0.0f, 0.0f), NULL, 0x10000, 0,
			      0.0f, NULL, NULL);
		line2->SetSize(math::v4(760.0f,
					(float)(SceUInt32)(tex->GetHeight() - marginTop - marginBottom),
					0.0f, 0.0f),
			       NULL, 0x10004, 0, 0.0f, NULL, NULL);
		line2->SetTexture(tex, 0, 0);
	}

	if (sce_paf_strcmp(elementId, "id_mac_address_usb") == 0) {
		ui::Widget *val = widget->FindChild(IDParam("", 0x4C5DFE96u), 0);
		if (val != NULL)
			val->SetTimerListener(0x02000000, 1000.0f,
					      new ui::EventCBListener(onMacAddrUpdateCb, NULL));
	}

	if (ScePafMisc_C51EF81D() == 0 && sce_paf_strcmp(elementId, "id_iccid") == 0) {
		ui::Text *valText = (widget->FindChild(IDParam("", 0x4C5DFE96u), 0) != NULL &&
				     widget->FindChild(IDParam("", 0x4C5DFE96u), 0)->IsInherit(ui::Text::TypeName()))
			? (ui::Text *)widget->FindChild(IDParam("", 0x4C5DFE96u), 0)
			: NULL;
		if (valText != NULL) {
			valText->SetLayoutAttribute((graph::TextLayoutAttribute)13, 0);
			valText->SetAdjust(2, valText->m_adjust_y, valText->m_adjust_z);
			valText->SetSize(math::v4(0.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10004, 0,
					 0.0f, NULL, NULL);
		}
	}

	if (sce_paf_strcmp(elementId, "id_version_details") == 0) {
		IndexDatEntry entries[INDEX_DAT_MAX_ENTRIES];
		SceInt32 ret = ReadIndexDat(entries);
		if (ret != 0) {
			sce_paf_printf_dummy();
			return ret;
		}
		for (int i = 0; i < INDEX_DAT_MAX_ENTRIES; ++i) {
			if (entries[i].key == "")
				break;
			LabelElement *elem = new LabelElement(true);
			SceAppSettings_5FD4997E(elem, "id", entries[i].key.c_str());
			SceAppSettings_5FD4997E(elem, "title", entries[i].key.c_str());
			SceAppSettings_736A13B1(elem, entries[i].value.c_str());
			UIManager::addElement(NULL, elem);
		}
	}

	return 0;
}
