/*
 * SceNetCheckDialogPlugin (vs0:sys/external/libcdlg_netcheck.suprx):
 * plugin entry points, CommonDialogMain work-memory bridge, NP environment
 * checks, SceNetCheckDialogCtrl, CommonGuiDialog wrappers, background plane,
 * app/patch-cache helpers, and 59-country parental control HTML dialog
 * (0x81000000..0x810026A9).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <sceerror.h>
#include <libkernel/libkernel.h>
#include <common_dialog.h>
#include <netcheck_dialog.h>
#include <std/string.h>
#include <std/stdio.h>
#include <std/ctype.h>
#include <math/ngp/v4.h>
#include <framework.h>
#include <plugin.h>
#include <module/module.h>
#include <timer/timer.h>
#include <common/main_thread_call_list.h>
#include <graphics/drawobj/plane_obj.h>
#include <rtc.h>
#include <widget/core/widget.h>
#include <widget/w_scene.h>
#include <widget/w_rich_text.h>
#include <widget/w_busyindicator.h>
#include <common_gui_dialog/common_gui_dialog.h>
#include <patch_chk_plugin.h>
#include "nc_common.h"

extern "C" {
#include "../../../paf/src/std/stdc++/atexit.h"

void *__dso_handle;
extern void (*__start__Zpreinit_array[])(void);
extern void (*__stop__Zpreinit_array[])(void);
extern void (*__start__Zinit_array[])(void);
extern void (*__stop__Zinit_array[])(void);
}

using namespace paf;

#define SCE_SYSMODULE_INTERNAL_NP_FRIEND_PRIVACY_LEVEL 0x8000001BU
#define SCE_SYSMODULE_INTERNAL_NP_ACTIVITY_NET         0x80000007U

/* 24 hours in microseconds (0x141DD76000) */
#define NC_PATCH_CACHE_TTL_US 86400000000ULL

namespace nc_dlg {

SceNetCheckDialogCtrl *g_ctrl = NULL;
paf::Plugin *g_plugin = NULL;
int g_bgState = 0;

static paf::ui::BusyIndicator *s_parentalBusy = NULL;
static bool s_npEnvLoaded = false;
static bool s_friendPrivacyInited = false;
static bool s_activityNetInited = false;

static const char s_npEnvTable1[5][17] = {
	"rc", "sp-int", "np", "prod-qa", "e1-np"
};

static const char s_npEnvTable2[4][17] = {
	"sp-int", "np", "prod-qa", "e1-np"
};

static const char *const s_appCatGame[3] = { "gd", "gdc", "gdd" };
static const char *const s_appCatPatch[3] = { "gp", "gpc", "gpd" };

struct CountryEntry {
	char code[3];
	char name[65];
};

static const CountryEntry s_countryTable[59] = {
	{ "ae", "UAE" },
	{ "ar", "Argentina" },
	{ "at", "Austria" },
	{ "au", "Australia" },
	{ "be", "Belgium" },
	{ "bg", "Bulgaria" },
	{ "bh", "Bahrain" },
	{ "br", "Brazil" },
	{ "ca", "Canada" },
	{ "ch", "Switzerland" },
	{ "cl", "Chile" },
	{ "co", "Colombia" },
	{ "cy", "Cyprus" },
	{ "cz", "Czech Republic" },
	{ "de", "Germany" },
	{ "dk", "Denmark" },
	{ "es", "Spain" },
	{ "fi", "Finland" },
	{ "fr", "France" },
	{ "gb", "UK" },
	{ "gr", "Greece" },
	{ "hk", "Hong Kong" },
	{ "hr", "Croatia" },
	{ "hu", "Hungary" },
	{ "id", "Indonesia" },
	{ "ie", "Ireland" },
	{ "il", "Israel" },
	{ "in", "India" },
	{ "is", "Iceland" },
	{ "it", "Italy" },
	{ "jp", "Japan" },
	{ "kr", "Korea" },
	{ "kw", "Kuwait" },
	{ "lb", "Lebanon" },
	{ "lu", "Luxembourg" },
	{ "mt", "Malta" },
	{ "mx", "Mexico" },
	{ "my", "Malaysia" },
	{ "nl", "Netherlands" },
	{ "no", "Norway" },
	{ "nz", "New Zealand" },
	{ "om", "Oman" },
	{ "pe", "Peru" },
	{ "pl", "Poland" },
	{ "pt", "Portugal" },
	{ "qa", "Qatar" },
	{ "ro", "Romania" },
	{ "ru", "Russia" },
	{ "sa", "Saudi Arabia" },
	{ "se", "Sweden" },
	{ "sg", "Singapore" },
	{ "si", "Slovenia" },
	{ "sk", "Slovakia" },
	{ "th", "Thailand" },
	{ "tr", "Turkey" },
	{ "tw", "Taiwan" },
	{ "ua", "Ukraine" },
	{ "us", "United States" },
	{ "za", "South Africa" }
};

/* Defined in nc_imps_nchk.cpp */
extern int GetNetCtlLastPatchTick(SceUInt64 *outTick);

/* =========================================================================
 * NP environment check (0x81000366)
 * ========================================================================= */
static bool isSupportedNpEnv(int tableId)
{
	char env[20];
	sce_paf_memset(env, 0, 17);
	sceNpCommonGetNpEnviroment(env);
	if (tableId == 2) {
		for (int i = 0; i < 4; ++i) {
			if (sce_paf_strcmp(env, s_npEnvTable2[i]) == 0)
				return true;
		}
	} else if (tableId == 1) {
		for (int i = 0; i < 5; ++i) {
			if (sce_paf_strcmp(env, s_npEnvTable1[i]) == 0)
				return true;
		}
	}
	return false;
}

/* =========================================================================
 * Background & GUI wrappers (0x81000E04..0x810017F3)
 * ========================================================================= */

void GuiInit(paf::Plugin *plugin)
{
	g_plugin = plugin;
	g_bgState = 0;
	s_parentalBusy = NULL;
}

void GuiTerm()
{
	g_plugin = NULL;
	if (s_parentalBusy != NULL) {
		s_parentalBusy->Stop();
		s_parentalBusy = NULL;
	}
}

void GuiCloseDialog(int dialogId)
{
	SceCommonGuiDialog_BC311DC0(dialogId);
}

void GuiRequestBgOpen()
{
	if (g_bgState == 0)
		g_bgState = 1;
}

bool GuiIsBgPending()
{
	return g_bgState == 1;
}

static int guiOpenLayoutDialog(const paf::wstring &text,
			       const CommonGuiDialogLayout *layout,
			       CommonGuiDialogHandler *handler)
{
	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = g_plugin;
	param.text = text;
	param.layout = *layout;
	param.priority = 45;
	param.handler = handler;
	return SceCommonGuiDialog_CCFCD9A6(&param);
}

int GuiOpenOkDialog(const paf::IDParam &msgId, CommonGuiDialogFunction fn, void *arg)
{
	const wchar_t *str = g_plugin->GetString(msgId);
	paf::wstring text(str ? str : L"");
	paf::wstring empty;
	return SceCommonGuiDialog_6CE14F66(g_plugin, empty, text,
					   &SceCommonGuiDialog_AF75CA6D, fn, arg);
}

int GuiOpenYesNoDialog(const paf::IDParam &msgId, CommonGuiDialogFunction fn, void *arg)
{
	const wchar_t *str = g_plugin->GetString(msgId);
	paf::wstring text(str ? str : L"");
	paf::wstring empty;
	return SceCommonGuiDialog_6CE14F66(g_plugin, empty, text,
					   &SceCommonGuiDialog_6CD802FC, fn, arg);
}

int GuiOpenCancelWaitDialog(const paf::IDParam &msgId, CommonGuiDialogFunction fn,
			    int style, void *arg)
{
	(void)style;
	const wchar_t *str = g_plugin->GetString(msgId);
	paf::wstring text(str ? str : L"");
	paf::wstring empty;
	return SceCommonGuiDialog_6CE14F66(g_plugin, empty, text,
					   &SceCommonGuiDialog_F8B2D7E1, fn, arg);
}

int GuiOpenWaitDialog(const paf::IDParam &msgId, CommonGuiDialogFunction fn,
		      int style, void *arg)
{
	(void)style;
	const wchar_t *str = g_plugin->GetString(msgId);
	paf::wstring text(str ? str : L"");
	paf::wstring empty;
	return SceCommonGuiDialog_6CE14F66(g_plugin, empty, text,
					   &SceCommonGuiDialog_EF7F04DD, fn, arg);
}

static paf::IDParam getSpecialErrorTitleId(int errorCode, bool *outHasSpecial)
{
	paf::IDParam id("", 0);
	if (errorCode == -2141907692) { /* 0x80551514 */
		*outHasSpecial = true;
		id.SetIDHash(0xDB2420F4U);
	} else {
		*outHasSpecial = false;
	}
	return id;
}

int GuiOpenErrorDialog(const paf::IDParam &titleId, int errorCode,
		       CommonGuiDialogHandler *handler, int flags)
{
	CommonGuiMessageDialogParam param(errorCode);
	if (errorCode == 0)
		param.defaultButton = 0;

	SceUInt32 hash = titleId.GetIDHash();
	if (hash == 0xC51AA4A4U) {
		bool hasSpecial = false;
		paf::IDParam special = getSpecialErrorTitleId(errorCode, &hasSpecial);
		param.messageId = hasSpecial ? special.GetIDHash() : 0;
	} else {
		param.messageId = hash;
	}
	return SceCommonGuiDialog_A6422883(g_plugin, &param, handler,
					   (CommonGuiMessageDialogOpenHandler *)(uintptr_t)flags);
}

int GuiOpenTwoButtonDialog(const paf::IDParam &msgId, const paf::IDParam &btn1Id,
			   const paf::IDParam &btn2Id, CommonGuiDialogFunction fn, void *arg)
{
	CommonGuiDialogButton buttons[3] = {
		{ 12, btn1Id.GetIDHash(), 2, 0xC17D7980U },
		{ 13, btn2Id.GetIDHash(), 1, 0 },
		{ 0, 0, 0, 0 }
	};
	CommonGuiDialogLayout layout;
	layout.page = SceCommonGuiDialog_6CD802FC.page;
	layout.parts = SceCommonGuiDialog_6CD802FC.parts;
	layout.buttons = buttons;

	const wchar_t *str = g_plugin->GetString(msgId);
	paf::wstring text(str ? str : L"");
	paf::wstring empty;
	return SceCommonGuiDialog_6CE14F66(g_plugin, empty, text, &layout, fn, arg);
}

void GuiOpenBackground(const paf::math::v4 &color, bool usePsnBg)
{
	Plugin::PageOpenParam openParam;
	openParam.overwrite_draw_priority = 80;
	IDParam pageId("", usePsnBg ? 0xCB845FEEU : 0x3E16962CU);
	IDParam rootId("", usePsnBg ? 0xE54C4FC7U : 0xCB7CA879U);

	if (g_plugin == NULL)
		return;
	if (g_plugin->PageRoot(rootId) != NULL)
		return;

	ui::Scene *page = g_plugin->PageOpen(pageId, openParam);
	if (page != NULL) {
		if (!usePsnBg) {
			ui::Widget *child = page->FindChild(rootId, 0);
			if (child != NULL) {
				graph::DrawObj *drawObj = child->GetDrawObj(0);
				if (drawObj != NULL &&
				    drawObj->IsInherit(graph::PlaneObj::DrawObjType())) {
					drawObj->SetColor(color);
				}
			}
		}
		g_bgState = 2;
	}
}

void GuiCloseBackground(bool usePsnBg)
{
	IDParam pageId("", usePsnBg ? 0xCB845FEEU : 0x3E16962CU);
	IDParam rootId("", usePsnBg ? 0xE54C4FC7U : 0xCB7CA879U);

	Plugin *plugin = Plugin::Find("netcheck_plugin");
	if (plugin != NULL && plugin->PageRoot(rootId) != NULL) {
		Plugin::PageCloseParam closeParam;
		plugin->PageClose(pageId, closeParam);
		g_bgState = 3;
	}
}

static void applyDialogBackground(const CommonDialogNetCheckParam *work, bool useAgeRestriction)
{
	SceCommonDialogMain_C62B845D();
	SceCommonDialogMain_877BB562();

	math::v4 color(0.0f, 0.0f, 0.0f, 1.0f);
	bool usePsnBg = false;
	SceNetCheckDialogMode mode = work->param.mode;
	if (mode == SCE_NETCHECK_DIALOG_MODE_PSN || mode == SCE_NETCHECK_DIALOG_MODE_PSN_ONLINE) {
		if (Framework::Instance()->GetMode() == 5 || useAgeRestriction) {
			/* PSN blue background RGBA: (0.0, 0.215686, 0.568627, 1.0) */
			color = math::v4(0.0f, 55.0f / 255.0f, 145.0f / 255.0f, 1.0f);
		} else {
			usePsnBg = true;
		}
	} else {
		if (work->param.commonParam.bgColor != NULL) {
			const SceCommonDialogColor *c = work->param.commonParam.bgColor;
			color = math::v4((float)c->r / 255.0f, (float)c->g / 255.0f,
					 (float)c->b / 255.0f, (float)c->a / 255.0f);
		} else {
			/* Default gray background: (74/255, 73/255, 86/255, 1.0) */
			color = math::v4(0.2901961f, 0.28627452f, 0.3372549f, 1.0f);
		}
	}
	GuiOpenBackground(color, usePsnBg);
}

/* =========================================================================
 * App version, category, patch-cache, SDK, and Adhoc helpers
 * (0x810017F4..0x81001C89)
 * ========================================================================= */

struct AppStatusBuffer {
	SceUInt32 header[3];
	char titleId[116];
};

struct SystemSwVersionInfo {
	SceSize size;
	char versionString[28];
	SceUInt32 version;
	SceUInt32 versionExtra;
};

extern "C" int sceKernelGetSystemSwVersion(void *info);

int FillPatchCheckAppParam(void *patchChkStartParam)
{
	PatchChkStartParam *p = (PatchChkStartParam *)patchChkStartParam;
	AppStatusBuffer appStatus;
	sce_paf_memset(&appStatus, 0, sizeof(appStatus));
	int ret = sceAppMgrGetStatusByName(NULL, &appStatus);
	if (ret != 0)
		return ret;

	sce_paf_strncpy(p->titleId, appStatus.titleId, 12);

	SystemSwVersionInfo swInfo;
	swInfo.size = sizeof(swInfo);
	ret = sceKernelGetSystemSwVersion(&swInfo);
	if (ret < 0)
		return ret;
	p->currentPsp2SysVer = swInfo.version;

	int appVerInt = 0;
	char contentId[48];
	sce_paf_memset(contentId, 0, sizeof(contentId));
	ret = sceAppMgrAppParamGetInt(0, 3, &appVerInt);
	if (ret != 0)
		return ret;

	if (appVerInt < 0 || appVerInt >= 10000) {
		sce_paf_memcpy(p->currentAppVer, "00.00", 6);
	} else if (appVerInt < 100) {
		sce_paf_snprintf(p->currentAppVer, 6, "00.%02d", appVerInt);
	} else {
		sce_paf_snprintf(p->currentAppVer, 6, "%02d.%02d", appVerInt / 100, appVerInt % 100);
	}

	ret = sceAppMgrAppParamGetString(0, 6, contentId, sizeof(contentId));
	if (ret != 0)
		return ret;
	sce_paf_strncpy(p->contentId, contentId, 47);
	return 0;
}

bool IsPatchCacheValid(SceUInt64 cachedTick)
{
	SceRtcTick nowTick;
	nowTick.tick = 0;
	if (sceRtcGetCurrentNetworkTick(&nowTick) >= 0 && nowTick.tick != 0)
		return (nowTick.tick - cachedTick) <= NC_PATCH_CACHE_TTL_US;
	return false;
}

bool IsAppPatchCheckSupported()
{
	char cat[8];
	sce_paf_memset(cat, 0, 5);
	if (sceAppMgrAppParamGetString(0, 8, cat, 4) != 0)
		return false;

	for (int i = 0; i < 3; ++i) {
		if (sce_paf_strcmp(s_appCatGame[i], cat) == 0)
			return true;
	}
	for (int i = 0; i < 3; ++i) {
		if (sce_paf_strcmp(s_appCatPatch[i], cat) == 0)
			return true;
	}
	return false;
}

bool ShouldRunPatchCheck()
{
	PatchChkStartParam startParam;
	FillPatchCheckAppParam(&startParam);
	if (!IsAppPatchCheckSupported())
		return false;

	SceUInt64 lastTick = 0;
	if (GetNetCtlLastPatchTick(&lastTick) < 0 || lastTick == 0)
		return true;

	SceRtcTick nowTick;
	nowTick.tick = 0;
	if (sceRtcGetCurrentNetworkTick(&nowTick) < 0 || nowTick.tick == 0)
		return true;
	return (nowTick.tick - lastTick) > NC_PATCH_CACHE_TTL_US;
}

bool IsPatchStatusUpdateNeeded(const int *resultData)
{
	int status = resultData[1];
	if ((status == 2 || status == 5 || status == 0) && (resultData[0] & 2) != 0)
		return true;
	return false;
}

int CheckPatchResultCacheUpdate(const int *resultData)
{
	if (resultData[1] == 1 && (resultData[0] & 2) == 0)
		RequestGameCacheInfoRefresh();
	return 0;
}

bool IsSdkAfter209()
{
	return SceLibKernel_9F793F84() > 0x02099999U;
}

bool IsSdkAtLeast355()
{
	return SceLibKernel_9F793F84() >= 0x03550000U;
}

bool IsSdkAfter249()
{
	return SceLibKernel_9F793F84() > 0x02499999U;
}

int ValidateAdhocGroupName(const char *name)
{
	if (name == NULL)
		return 0;
	for (int i = 0; i < 8 && name[i] != '\0'; ++i) {
		if ((sce_paf_look_ctype_table((unsigned char)name[i]) & 7) == 0)
			return NC_ERR_INVALID_GROUP_NAME;
	}
	return 0;
}

void SendModeNotification(int mode)
{
	int isGame = sceAppMgrIsGameProgram();
	if ((sceAppMgrIsNonGameProgram() | isGame) == 0)
		return;

	const char *modeName = NULL;
	switch (mode) {
	case 1: modeName = "AdhocMode"; break;
	case 2: modeName = "PSNMode"; break;
	case 3: modeName = "PSNOnlineMode"; break;
	case 4: modeName = "PS3ConnMode"; break;
	case 5: modeName = "PSPNETAdhocMode"; break;
	case 6: modeName = "PSPNETAdhocCreateMode"; break;
	case 7: modeName = "PSPNETAdhocJoinMode"; break;
	default: return;
	}

	struct {
		SceUInt32 header;
		char message[60];
	} notif;
	sce_paf_memset(&notif, 0, sizeof(notif));
	sce_paf_snprintf(notif.message, sizeof(notif.message), "NetCheckDialog:\nMODE_%s", modeName);
	sceAppMgrSendNotificationRequest(&notif, 1);
}

int ValidateAgeRestrictionParam(SceInt8 defaultAge,
				const SceNetCheckDialogAgeRestriction *list,
				SceInt32 count)
{
	if (defaultAge == -1) {
		if (list != NULL || count > 0)
			return NC_ERR_PARAM;
	} else {
		if ((count <= 0 && list != NULL) || (count > 0 && list == NULL))
			return NC_ERR_PARAM;
	}
	return 0;
}

/* =========================================================================
 * Parental Control HTML Builder & RichText Dialog (0x81001C8A..0x810026A9)
 * ========================================================================= */

class ParentalDialogHandler : public CommonGuiDialogHandler {
public:
	ParentalDialogHandler(CommonGuiDialogFunction fn, void *arg)
		: m_fn(fn), m_arg(arg) {}
	virtual ~ParentalDialogHandler() {}
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		if (m_fn != NULL)
			m_fn(value, button, m_arg);
	}
private:
	CommonGuiDialogFunction m_fn;
	void *m_arg;
};

static void onParentalRichTextReady(int32_t eventId, ui::Handler *handler,
				    ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	(void)userData;
	ui::Widget *widget = (ui::Widget *)handler;
	if (widget == NULL)
		return;

	Timer *timer = new Timer();
	if (timer != NULL)
		timer->InitTimer(200.0f, 0, NULL, -1, 0);
	widget->Show(0xFF, timer, NULL, 0.0f);
	if (s_parentalBusy != NULL)
		s_parentalBusy->Stop();
}

static const CommonGuiDialogPage s_parentalDialogPage = {
	{ 0x3A918C2CU, 0, 0 }
};

static int openParentalRichTextDialog(const char *html, CommonGuiDialogFunction fn, void *arg)
{
	CommonGuiDialogLayout layout;
	layout.page = &s_parentalDialogPage;
	layout.parts = SceCommonGuiDialog_AF75CA6D.parts;
	layout.buttons = SceCommonGuiDialog_AF75CA6D.buttons;

	paf::wstring empty;
	ParentalDialogHandler *handler = new ParentalDialogHandler(fn, arg);
	int dialogId = guiOpenLayoutDialog(empty, &layout, handler);
	if (dialogId < 0)
		return dialogId;

	ui::Widget *root = SceCommonGuiDialog_8947FC23(dialogId, 4);
	if (root != NULL) {
		IDParam bgChildId("", 0x019BC95DU);
		ui::Widget *bgParent = root->FindChild(bgChildId, 0);
		if (bgParent != NULL) {
			math::v4 zeroColor(0.0f, 0.0f, 0.0f, 0.0f);
			bgParent->SetColor(zeroColor, NULL, 0x10001);
		}

		IDParam richId("", 0xD0791765U);
		ui::RichText *richText = (ui::RichText *)root->FindChild(richId, 0);
		if (richText != NULL) {
			math::v4 zeroColor(0.0f, 0.0f, 0.0f, 0.0f);
			richText->SetColor(zeroColor, NULL, 0x10001);
			richText->Hide(0xFF, NULL, NULL, 0.0f);
			math::v4 zeroMargin(0.0f, 0.0f, 0.0f, 0.0f);
			richText->SetVerticalBarMargin(zeroMargin);
			richText->SetColor(zeroColor, NULL, 0x10001);
			richText->SetCText(html, sce_paf_strlen(html));

			ui::EventCBListener *cb = new ui::EventCBListener(onParentalRichTextReady, arg);
			richText->AddEventListener(0x10000008, cb, NULL);
		}

		IDParam busyId("", 0x531E99E7U);
		ui::Widget *busyWidget = root->FindChild(busyId, 0);
		if (busyWidget != NULL && busyWidget->IsInherit(ui::BusyIndicator::TypeName())) {
			s_parentalBusy = (ui::BusyIndicator *)busyWidget;
			s_parentalBusy->Start();
		} else {
			s_parentalBusy = NULL;
		}
	}
	return dialogId;
}

static SceSize buildParentalControlHtml(SceInt8 defaultAge,
					const SceNetCheckDialogAgeRestriction *list,
					SceInt32 count, char *outBuf)
{
	static const char kHeader[] =
		"Network Check Dialog - PlayStation(R)Network Parental Control Settings<br><br>";
	static const char kMissing[] =
		"ERROR: PlayStation(R)Network Parental Control setting is missing.  Make sure to specify it when calling Network Check Dialog.<br>";
	static const char kDefaultHdr[] = "[Default Age Setting]<br>";
	static const char kCountryHdr[] = "[Country Code based Age Settings]<br>";
	static const char kNone[] = "None<br>";

	SceSize pos = 0;
	SceSize len = sce_paf_strlen(kHeader);
	sce_paf_strncpy(outBuf + pos, kHeader, len);
	pos += len;

	if (defaultAge == -1 && list == NULL) {
		len = sce_paf_strlen(kMissing);
		sce_paf_strncpy(outBuf + pos, kMissing, len);
		return pos + len;
	}

	len = sce_paf_strlen(kDefaultHdr);
	sce_paf_strncpy(outBuf + pos, kDefaultHdr, len);
	pos += len;

	char line[80];
	sce_paf_memset(line, 0, sizeof(line));
	sce_paf_snprintf(line, sizeof(line), "%d<br><br>", (int)defaultAge);
	len = sce_paf_strlen(line);
	sce_paf_strncpy(outBuf + pos, line, len);
	pos += len;

	len = sce_paf_strlen(kCountryHdr);
	sce_paf_strncpy(outBuf + pos, kCountryHdr, len);
	pos += len;

	if (list == NULL) {
		len = sce_paf_strlen(kNone);
		sce_paf_strncpy(outBuf + pos, kNone, len);
		return pos + len;
	}

	int signedIn = CheckNpStatus();
	char acctCountry[4];
	sce_paf_memset(acctCountry, 0, sizeof(acctCountry));
	char *acctLine = NULL;
	SceSize acctLineLen = 0;

	if (signedIn == 1) {
		char regionCode[4];
		int langCode = 0;
		sce_paf_memset(regionCode, 0, sizeof(regionCode));
		if (sceNpManagerGetAccountRegion(regionCode, &langCode) == 0) {
			acctCountry[0] = (char)sce_paf_tolower((unsigned char)regionCode[0]);
			acctCountry[1] = (char)sce_paf_tolower((unsigned char)regionCode[1]);
			acctLine = new char[80];
			sce_paf_memset(acctLine, 0, 80);
		}
	}

	char *knownBuf = new char[4720];
	char *unknownBuf = new char[11280];
	sce_paf_memset(knownBuf, 0, 4720);
	sce_paf_memset(unknownBuf, 0, 11280);
	SceSize knownLen = 0;
	SceSize unknownLen = 0;

	for (SceInt32 i = 0; i < count; ++i) {
		char codeLower[4];
		sce_paf_memset(codeLower, 0, sizeof(codeLower));
		codeLower[0] = (char)sce_paf_tolower((unsigned char)list[i].countryCode[0]);
		codeLower[1] = (char)sce_paf_tolower((unsigned char)list[i].countryCode[1]);

		const char *countryName = "?";
		bool isKnown = false;
		for (int c = 0; c < 59; ++c) {
			if (sce_paf_strcmp(codeLower, s_countryTable[c].code) == 0) {
				countryName = s_countryTable[c].name;
				isKnown = true;
				break;
			}
		}

		bool isCurrent = (acctLine != NULL && sce_paf_strcmp(codeLower, acctCountry) == 0);
		sce_paf_memset(line, 0, sizeof(line));
		sce_paf_snprintf(line, sizeof(line),
				 isCurrent ? "* %s (%s): %d" : "&nbsp; %s (%s): %d",
				 codeLower, countryName, (int)list[i].age);
		SceSize curLen = sce_paf_strlen(line);
		sce_paf_strncpy(line + curLen, "<br>", 4);
		curLen += 4;

		if (isCurrent) {
			sce_paf_strncpy(acctLine, line, curLen);
			acctLineLen = curLen;
		} else if (isKnown) {
			sce_paf_strncpy(knownBuf + knownLen, line, curLen);
			knownLen += curLen;
		} else {
			sce_paf_strncpy(unknownBuf + unknownLen, line, curLen);
			unknownLen += curLen;
		}
	}

	if (acctLine != NULL && acctLineLen > 0) {
		sce_paf_strncpy(outBuf + pos, acctLine, acctLineLen);
		pos += acctLineLen;
	}
	if (knownLen > 0) {
		sce_paf_strncpy(outBuf + pos, knownBuf, knownLen);
		pos += knownLen;
	}
	if (unknownLen > 0) {
		sce_paf_strncpy(outBuf + pos, unknownBuf, unknownLen);
		pos += unknownLen;
	}

	delete[] acctLine;
	delete[] knownBuf;
	delete[] unknownBuf;
	return pos;
}

int GuiShowParentalControlInfo(SceInt8 defaultAge,
			       const SceNetCheckDialogAgeRestriction *list,
			       SceInt32 count, CommonGuiDialogFunction fn, void *arg)
{
	int err = ValidateAgeRestrictionParam(defaultAge, list, count);
	if (err != 0)
		return err;

	char *htmlBuf = new char[16384];
	if (htmlBuf == NULL)
		return NC_ERR_NO_MEMORY;

	sce_paf_memset(htmlBuf, 0, 16384);
	buildParentalControlHtml(defaultAge, list, count, htmlBuf);
	int dialogId = openParentalRichTextDialog(htmlBuf, fn, arg);
	delete[] htmlBuf;
	return dialogId;
}

/* =========================================================================
 * SceNetCheckDialogCtrl (0x810009DC..0x81000D93)
 * ========================================================================= */

SceNetCheckDialogCtrl::SceNetCheckDialogCtrl()
	: m_modeRunner(NULL),
	  m_finished(false),
	  m_needNetCtlCheck(false),
	  m_needPatchCacheCheck(false),
	  m_needImpsCheck(false),
	  m_aborted(false),
	  m_npEnvSupported1(false),
	  m_npEnvSupported2(false),
	  m_waitingAgeCheck(false),
	  m_result(0),
	  m_bgColor(NULL),
	  m_ageCheckCallback(NULL),
	  m_ageCheckArg(NULL),
	  m_psnResultCode(0),
	  m_mode(0),
	  m_timeoutUs(0),
	  m_defaultAgeRestriction(-1),
	  m_ageRestrictionCount(0),
	  m_ageRestriction(NULL),
	  m_useAgeRestriction(false),
	  m_parentalDialogId(-1),
	  m_hasScheduledCb(false),
	  m_scheduledCb(NULL),
	  m_scheduledArg(NULL)
{
	sce_paf_memset(&m_initArg, 0, sizeof(m_initArg));
	sce_paf_memset(&m_ps3Param, 0, sizeof(m_ps3Param));
	sce_paf_memset(&m_ps3Info, 0, sizeof(m_ps3Info));
	sce_paf_memset(&m_npCommId, 0, sizeof(m_npCommId));
	sce_paf_memset(&m_groupName, 0, sizeof(m_groupName));
}

SceNetCheckDialogCtrl::~SceNetCheckDialogCtrl()
{
	if (m_modeRunner != NULL) {
		delete m_modeRunner;
		m_modeRunner = NULL;
	}
	m_ageCheckCallback = NULL;
}

void SceNetCheckDialogCtrl::OnModeFinished(int result)
{
	m_finished = true;
	m_result = result;
	if (m_modeRunner != NULL) {
		delete m_modeRunner;
		m_modeRunner = NULL;
	}
}

void SceNetCheckDialogCtrl::OnParentalDialogClosed(int dialogId, int button, void *arg)
{
	(void)dialogId;
	(void)button;
	SceNetCheckDialogCtrl *self = (SceNetCheckDialogCtrl *)arg;
	if (self == NULL)
		return;
	GuiCloseDialog(self->m_parentalDialogId);
	NetCheckResultCallback *cb =
		new MemberResultCallback<SceNetCheckDialogCtrl>(
			self, &SceNetCheckDialogCtrl::OnModeFinished);
	self->m_modeRunner->Start(cb);
}

int SceNetCheckDialogCtrl::StartMode(int mode)
{
	m_modeRunner = new NetCheckModeRunner();
	if (m_modeRunner == NULL) {
		m_finished = true;
		m_result = NC_ERR_NO_MEMORY;
		return NC_ERR_NO_MEMORY;
	}
	m_modeRunner->SetMode(mode);
	SendModeNotification(mode);

	if (m_useAgeRestriction) {
		int err = ValidateAgeRestrictionParam(m_defaultAgeRestriction,
						      m_ageRestriction,
						      m_ageRestrictionCount);
		if (err != 0) {
			m_result = err;
			m_finished = true;
			delete m_modeRunner;
			m_modeRunner = NULL;
			return 0;
		}
		if (IsParentalControlDebugEnabled()) {
			int dlgId = GuiShowParentalControlInfo(m_defaultAgeRestriction,
							       m_ageRestriction,
							       m_ageRestrictionCount,
							       OnParentalDialogClosed,
							       this);
			if (dlgId < 0) {
				m_result = dlgId;
				m_finished = true;
				delete m_modeRunner;
				m_modeRunner = NULL;
				return dlgId;
			}
			m_parentalDialogId = dlgId;
			return dlgId;
		}
	}

	NetCheckResultCallback *cb =
		new MemberResultCallback<SceNetCheckDialogCtrl>(
			this, &SceNetCheckDialogCtrl::OnModeFinished);
	return m_modeRunner->Start(cb);
}

void SceNetCheckDialogCtrl::RequestAbort()
{
	if (!m_aborted && m_modeRunner != NULL) {
		m_aborted = true;
		m_modeRunner->Abort();
	}
}

int SceNetCheckDialogCtrl::GetResult(int *outResult)
{
	*outResult = m_result;
	return 0;
}

void SceNetCheckDialogCtrl::DispatchAgeCheckCallback(int status)
{
	if (!m_aborted && m_ageCheckCallback != NULL)
		m_ageCheckCallback(status, m_ageCheckArg);
}

int SceNetCheckDialogCtrl::PollNpStatus()
{
	int state = 0;
	if (GetNpSigninState(&state) != 0)
		return -1;
	int status = CheckNpStatus();
	if (status == 1 && (state == 2 || state == 3))
		return 0;
	return (status == 0) ? 1 : -1;
}

void SceNetCheckDialogCtrl::SetGroupName(const SceNetAdhocctlGroupName *groupName)
{
	if (groupName != NULL)
		sce_paf_memcpy(&m_groupName, groupName, sizeof(m_groupName));
}

void SceNetCheckDialogCtrl::ScheduleCallback(void (*fn)(void *), void *arg)
{
	m_scheduledCb = fn;
	m_scheduledArg = arg;
	m_hasScheduledCb = true;
}

void SceNetCheckDialogCtrl::DispatchScheduledCallback()
{
	m_hasScheduledCb = false;
	if (!m_aborted && m_scheduledCb != NULL)
		m_scheduledCb(m_scheduledArg);
}

static void createSubsystems(Plugin *plugin)
{
	g_ctrl = new SceNetCheckDialogCtrl();
	GuiInit(plugin);
	NetCtlMgrCreate();
	NetCtlMgrInit();
	NpMgrCreate();
	JobMgrCreate();
}

static void stopSubsystems()
{
	if (g_ctrl != NULL && g_ctrl->m_modeRunner != NULL)
		g_ctrl->m_modeRunner->Stop();
}

static void destroySubsystems()
{
	if (g_ctrl != NULL) {
		delete g_ctrl;
		g_ctrl = NULL;
	}
	JobMgrDestroy();
	NetCtlMgrDestroy();
	GuiTerm();
}

/* =========================================================================
 * Plugin lifecycle & MainThread update loop (0x81000000..0x8100096B)
 * ========================================================================= */

static void netCheckOnUpdate(void *userArg)
{
	(void)userArg;
	if (SceCommonDialogMain_B9D0E5A8(COMMON_DIALOG_TYPE_NETCHECK) != 0)
		return;

	CommonDialogNetCheckParam *work = (CommonDialogNetCheckParam *)
		SceCommonDialogMain_DD2CAC30(COMMON_DIALOG_TYPE_NETCHECK);
	if (work == NULL) {
		SceCommonDialogMain_5739BC42(COMMON_DIALOG_TYPE_NETCHECK);
		return;
	}

	sce_paf_strncpy(work->apiName, "OnUpdate", sizeof(work->apiName));
	work->apiName[sizeof(work->apiName) - 1] = '\0';
	sce_paf_memset(&work->result, 0, sizeof(work->result));

	if (SceCommonDialogMain_75F10F83(COMMON_DIALOG_TYPE_NETCHECK))
		g_ctrl->RequestAbort();

	if (GuiIsBgPending())
		applyDialogBackground(work, work->initArg.useAgeRestriction != 0);

	if (g_ctrl->m_needNetCtlCheck)
		NetCtlCheckCallback();
	if (g_ctrl->m_needPatchCacheCheck)
		PatchCacheCheckTick();
	if (g_ctrl->m_hasScheduledCb)
		g_ctrl->DispatchScheduledCallback();
	if (g_ctrl->m_needImpsCheck)
		ImpsPollTick();

	if (g_ctrl->m_waitingAgeCheck) {
		int status = g_ctrl->PollNpStatus();
		if (status == 0 || status == 1) {
			g_ctrl->m_waitingAgeCheck = false;
			g_ctrl->DispatchAgeCheckCallback(status);
		}
	}

	if (g_ctrl->m_finished) {
		work->ps3ConnectInfo = g_ctrl->m_ps3Info;
		int resCode = 0;
		g_ctrl->GetResult(&resCode);
		work->result.result = resCode;
		work->result.psnModeSucceeded = (SceBool)g_ctrl->m_psnResultCode;
		common::MainThreadCallList::Unregister(netCheckOnUpdate, NULL);
		SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_NETCHECK);
	}

	if (sce_paf_strncmp(work->apiName, "OnUpdate", sizeof(work->apiName)) == 0) {
		sce_paf_memset(work->apiName, 0, sizeof(work->apiName));
		SceCommonDialogMain_5739BC42(COMMON_DIALOG_TYPE_NETCHECK);
	}
}

static void netCheckPluginSetParam(Plugin::InitParam2 *param)
{
	param->graphics_flag = 6;
}

static void netCheckPluginInit(Plugin *plugin)
{
	CommonDialogNetCheckParam *work = (CommonDialogNetCheckParam *)
		SceCommonDialogMain_DD2CAC30(COMMON_DIALOG_TYPE_NETCHECK);
	if (work != NULL) {
		SceNetCheckDialogMode mode = work->param.mode;
		if (mode != SCE_NETCHECK_DIALOG_MODE_ADHOC_CONN &&
		    mode != SCE_NETCHECK_DIALOG_MODE_PS3_CONNECT &&
		    mode != SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_CONN &&
		    mode != SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_CREATE &&
		    mode != SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_JOIN) {
			s_npEnvLoaded = isSupportedNpEnv(1);
			if (s_npEnvLoaded) {
				if (Framework::Instance()->GetMode() == 5) {
					sceSysmoduleLoadModuleInternalWithArg(
						SCE_SYSMODULE_INTERNAL_NP_FRIEND_PRIVACY_LEVEL,
						0, NULL, 16, NULL);
					sceSysmoduleLoadModuleInternalWithArg(
						SCE_SYSMODULE_INTERNAL_NP_ACTIVITY_NET,
						0, NULL, 16, NULL);
				} else {
					sceSysmoduleLoadModuleInternal(
						SCE_SYSMODULE_INTERNAL_NP_FRIEND_PRIVACY_LEVEL);
					sceSysmoduleLoadModuleInternal(
						SCE_SYSMODULE_INTERNAL_NP_ACTIVITY_NET);
				}
				int inited = 0;
				SceNpFriendPrivacyLevel_CAE56596(&inited);
				if (inited == 0) {
					struct {
						void *(*allocFn)(SceSize);
						void (*freeFn)(void *);
					} allocs = { sce_paf_malloc, sce_paf_free };
					if (SceNpFriendPrivacyLevel_9AB5E611(&allocs) >= 0)
						s_friendPrivacyInited = true;
				}
				SceNpActivityNet_26B9D4A3(&inited);
				if (inited == 0 &&
				    SceNpActivityNet_348268A0(sce_paf_malloc, sce_paf_free) >= 0) {
					s_activityNetInited = true;
				}
			}
		}
	}
	createSubsystems(plugin);
}

static void netCheckPluginStart(Plugin *plugin)
{
	(void)plugin;
	if (SceCommonDialogMain_B9D0E5A8(COMMON_DIALOG_TYPE_NETCHECK) != 0)
		return;

	CommonDialogNetCheckParam *work = (CommonDialogNetCheckParam *)
		SceCommonDialogMain_DD2CAC30(COMMON_DIALOG_TYPE_NETCHECK);
	if (work == NULL) {
		SceCommonDialogMain_5739BC42(COMMON_DIALOG_TYPE_NETCHECK);
		return;
	}

	sce_paf_strncpy(work->apiName, "Start", sizeof(work->apiName));
	work->apiName[sizeof(work->apiName) - 1] = '\0';
	common::MainThreadCallList::Register(netCheckOnUpdate, NULL);

	g_ctrl->m_initArg = work->initArg;
	g_ctrl->m_bgColor = work->param.commonParam.bgColor;
	g_ctrl->m_mode = work->param.mode;

	SceNetCheckDialogMode mode = work->param.mode;
	if (mode != SCE_NETCHECK_DIALOG_MODE_ADHOC_CONN &&
	    mode != SCE_NETCHECK_DIALOG_MODE_PS3_CONNECT &&
	    mode != SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_CONN &&
	    mode != SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_CREATE &&
	    mode != SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_JOIN) {
		g_ctrl->m_npEnvSupported1 = s_npEnvLoaded;
		g_ctrl->m_npEnvSupported2 = isSupportedNpEnv(2);
		g_ctrl->m_defaultAgeRestriction = work->param.defaultAgeRestriction;
		g_ctrl->m_ageRestrictionCount = work->param.ageRestrictionCount;
		g_ctrl->m_ageRestriction = work->param.ageRestriction;
		g_ctrl->m_useAgeRestriction = (work->initArg.useAgeRestriction != 0);
	}

	switch (mode) {
	case SCE_NETCHECK_DIALOG_MODE_ADHOC_CONN:
		g_ctrl->m_npCommId = work->param.npCommunicationId;
		break;
	case SCE_NETCHECK_DIALOG_MODE_PS3_CONNECT:
		g_ctrl->m_ps3Param = work->ps3ConnectParam;
		break;
	case SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_CONN:
	case SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_CREATE:
	case SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_JOIN:
		g_ctrl->m_npCommId = work->param.npCommunicationId;
		g_ctrl->SetGroupName(&work->groupName);
		if (mode == SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_JOIN)
			g_ctrl->m_timeoutUs = work->param.timeoutUs;
		break;
	default:
		break;
	}

	g_ctrl->StartMode(mode);

	if (sce_paf_strncmp(work->apiName, "Start", sizeof(work->apiName)) == 0) {
		sce_paf_memset(work->apiName, 0, sizeof(work->apiName));
		SceCommonDialogMain_5739BC42(COMMON_DIALOG_TYPE_NETCHECK);
	}
}

static void netCheckPluginStop(Plugin *plugin)
{
	(void)plugin;
	stopSubsystems();
}

static void netCheckPluginExit(Plugin *plugin)
{
	(void)plugin;
	destroySubsystems();
	SceCommonDialogMain_FDED47DB();

	if (SceCommonDialogMain_B9D0E5A8(COMMON_DIALOG_TYPE_NETCHECK) != 0)
		return;

	CommonDialogNetCheckParam *work = (CommonDialogNetCheckParam *)
		SceCommonDialogMain_DD2CAC30(COMMON_DIALOG_TYPE_NETCHECK);
	if (work == NULL) {
		SceCommonDialogMain_5739BC42(COMMON_DIALOG_TYPE_NETCHECK);
		return;
	}

	sce_paf_strncpy(work->apiName, "Exit", sizeof(work->apiName));
	work->apiName[sizeof(work->apiName) - 1] = '\0';

	SceNetCheckDialogMode mode = work->param.mode;
	bool isPsnMode = (mode == SCE_NETCHECK_DIALOG_MODE_PSN ||
			  mode == SCE_NETCHECK_DIALOG_MODE_PSN_ONLINE);
	GuiCloseBackground(isPsnMode);

	if (mode != SCE_NETCHECK_DIALOG_MODE_ADHOC_CONN &&
	    mode != SCE_NETCHECK_DIALOG_MODE_PS3_CONNECT &&
	    mode != SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_CONN &&
	    mode != SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_CREATE &&
	    mode != SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_JOIN) {
		if (s_npEnvLoaded) {
			if (s_friendPrivacyInited) {
				SceNpFriendPrivacyLevel_4FCC8C4F();
				s_friendPrivacyInited = false;
			}
			if (s_activityNetInited) {
				SceNpActivityNet_2351D75A();
				s_activityNetInited = false;
			}
			if (Framework::Instance()->GetMode() == 5) {
				sceSysmoduleUnloadModuleInternalWithArg(
					SCE_SYSMODULE_INTERNAL_NP_FRIEND_PRIVACY_LEVEL,
					0, NULL, 0, NULL);
				sceSysmoduleUnloadModuleInternalWithArg(
					SCE_SYSMODULE_INTERNAL_NP_ACTIVITY_NET,
					0, NULL, 0, NULL);
			} else {
				sceSysmoduleUnloadModuleInternal(
					SCE_SYSMODULE_INTERNAL_NP_FRIEND_PRIVACY_LEVEL);
				sceSysmoduleUnloadModuleInternal(
					SCE_SYSMODULE_INTERNAL_NP_ACTIVITY_NET);
			}
		}
	}

	if (sce_paf_strncmp(work->apiName, "Exit", sizeof(work->apiName)) == 0) {
		sce_paf_memset(work->apiName, 0, sizeof(work->apiName));
		SceCommonDialogMain_5739BC42(COMMON_DIALOG_TYPE_NETCHECK);
	}
}

static Plugin::ModuleInterface s_moduleInterface = {
	netCheckPluginSetParam,
	netCheckPluginInit,
	netCheckPluginStart,
	netCheckPluginStop,
	netCheckPluginExit
};

} /* namespace nc_dlg */

__attribute__((noinline))
static void netCheckModuleInit(SceSize arglen, const void *argp)
{
	(void)arglen;
	__dso_handle = &__dso_handle;
	for (void (**ctor)(void) = __start__Zinit_array; ctor < __stop__Zinit_array; ++ctor) {
		if (*ctor != NULL)
			(*ctor)();
	}
	Module *module = *(Module *const *)argp;
	module->SetInterface(0, &nc_dlg::s_moduleInterface);
}

__attribute__((noinline))
static void netCheckModuleTerm(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	__cxa_finalize(&__dso_handle);
}

extern "C" int module_start(SceSize arglen, const void *argp)
{
	netCheckModuleInit(arglen, argp);
	return 0;
}

extern "C" int module_stop(SceSize arglen, const void *argp)
{
	netCheckModuleTerm(arglen, argp);
	return 0;
}
