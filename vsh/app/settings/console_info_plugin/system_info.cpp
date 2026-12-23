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
#include <common/shared_ptr.h>
#include <file/localfile.h>
#include <framework.h>
#include <inputdevice/inputlistener.h>
#include <inputdevice/pad.h>
#include <plugin.h>
#include <widget/w_check_box.h>
#include <widget/w_list_item.h>
#include <widget/w_list_view.h>
#include <widget/w_text.h>
#include <element_types.h>
#include <ui_manager/ui_manager.h>
#include <telephony_internal.h>
#include <vsh/app/settings/telephony_settings_plugin/src/common/tel_settings_ipc_ext.h>
#include <index_dat.h>
#include "../common/white_list_info.h"
#include "console_info_plugin.h"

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
uint64_t sceKernelGetProcessTimeWide(void);
int32_t sceShellUtilLock(uint32_t type);
int32_t sceShellUtilUnlock(uint32_t type);
int32_t SceShellUtil_F75C684D(bool enable);
int32_t ScePafMisc_B7CFFF5C(void *arg);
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
	if (ScePafMisc_B7CFFF5C(NULL) != 0)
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
		*visible = (ScePafMisc_B7CFFF5C(NULL) != 0);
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

/* 0x8102f1a8 */
SceInt32 aboutSystemPreCreate(const char *elementId, Element *element)
{
	Plugin *plugin = Plugin::Find("console_info_plugin");

	if (sce_paf_strcmp(elementId, "id_system_software") == 0) {
		SceKernelSystemSwVersion fwInfo;
		fwInfo.size = sizeof(fwInfo);
		string verStr;
		if (sceKernelGetSystemSwVersion(&fwInfo) != 0)
			verStr = "-";
		else
			verStr = fwInfo.versionString;
		SceAppSettings_736A13B1(element, verStr.c_str());
	}

	if (sce_paf_strcmp(elementId, "id_mac_address") == 0) {
		if (ScePafMisc_B7CFFF5C(NULL) != 0) {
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
