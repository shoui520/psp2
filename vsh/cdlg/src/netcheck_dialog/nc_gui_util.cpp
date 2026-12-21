/*
 * nc_gui_util.cpp: CommonGuiDialog wrappers, background plane, app/patch-cache
 * helpers, SDK version checks, and 59-country parental control HTML dialog
 * (0x81000E04..0x8100271B).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <sceerror.h>
#include <std/string.h>
#include <std/stdio.h>
#include <std/ctype.h>
#include <math/using_vectormath/v4.h>
#include <plugin.h>
#include <timer/timer.h>
#include <graphics/drawobj/plane_obj.h>
#include <rtc.h>
#include <widget/core/widget.h>
#include <widget/w_scene.h>
#include <widget/w_rich_text.h>
#include <widget/w_busyindicator.h>
#include <libkernel/libkernel.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <patch_chk_plugin.h>
#include "src/livespace_db/lsdb_keys.h"

PAF_VECTOR_NOINLINE_DTOR_TYPE(CommonGuiMessageDialogItem)
PAF_VECTOR_INLINE_DTOR(SceUInt32)
#include "nc_common.h"

using namespace paf;

/* 24 hours in microseconds (0x141DD76000) */
#define NC_PATCH_CACHE_TTL_US 86400000000ULL

namespace nc_dlg {

paf::Plugin *g_plugin = NULL;
int g_bgState = 0;

static paf::ui::BusyIndicator *s_parentalBusy = NULL;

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

paf::ui::Widget *GuiGetDialogPart(int dialogId, int partId)
{
	return SceCommonGuiDialog_8947FC23(dialogId, partId);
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

void GuiCloseDialog(int dialogId)
{
	SceCommonGuiDialog_BC311DC0(dialogId);
}

int GuiOpenYesNoDialog(const paf::IDParam &msgId, CommonGuiDialogFunction fn, void *arg)
{
	const wchar_t *str = g_plugin->GetString(msgId);
	paf::wstring text(str ? str : L"");
	paf::wstring empty;
	return SceCommonGuiDialog_6CE14F66(g_plugin, empty, text,
					   &SceCommonGuiDialog_6CD802FC, fn, arg);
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
	if (hash == NC_MSG_DEFAULT_ERROR) {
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

struct AppStatusBuffer {
	SceUInt32 header[3];
	char titleId[116];
};

int FillPatchCheckAppParam(void *patchChkStartParam)
{
	PatchChkStartParam *p = (PatchChkStartParam *)patchChkStartParam;
	AppStatusBuffer appStatus;
	sce_paf_memset(&appStatus, 0, sizeof(appStatus));
	int ret = sceAppMgrGetStatusByName(NULL, &appStatus);
	if (ret != 0)
		return ret;

	sce_paf_strncpy(p->titleId, appStatus.titleId, 12);

	SceKernelSystemSwVersion swInfo;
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

void GuiRequestBgOpen()
{
	if (g_bgState == 0)
		g_bgState = 1;
}

bool GuiIsBgPending()
{
	return g_bgState == 1;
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
		if (GetNpAccountRegion(regionCode, &langCode) == 0) {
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
	char *htmlBuf = new char[16480];
	sce_paf_memset(htmlBuf, 0, 16480);
	int ret = (int)buildParentalControlHtml(defaultAge, list, count, htmlBuf);
	if (ret == 0)
		ret = openParentalRichTextDialog(htmlBuf, fn, arg);
	if (htmlBuf != NULL)
		delete[] htmlBuf;
	return ret;
}

int CheckParentalControlAge(SceInt8 defaultAge,
			    const SceNetCheckDialogAgeRestriction *list,
			    SceInt32 count)
{
	int isRestricted = 0;
	int userAge = 0;
	int ret = GetNpContentRatingFlag(&isRestricted, &userAge);
	if (ret != 0)
		return ret;

	char acctRegion[4];
	int langCode = 0;
	ret = GetNpAccountRegion(acctRegion, &langCode);
	if (ret != 0)
		return ret;

	char acctLower[4];
	sce_paf_memset(acctLower, 0, sizeof(acctLower));
	for (int i = 0; i < 2; ++i)
		acctLower[i] = (char)sce_paf_tolower((unsigned char)acctRegion[i]);

	int requiredAge = defaultAge;
	for (SceInt32 i = 0; i < count; ++i) {
		if (list == NULL)
			return NC_ERR_PARAM;
		char entryLower[4];
		sce_paf_memset(entryLower, 0, sizeof(entryLower));
		for (int j = 0; j < 2; ++j)
			entryLower[j] = (char)sce_paf_tolower((unsigned char)list[i].countryCode[j]);
		if (sce_paf_strncmp(entryLower, acctLower, 2) == 0) {
			requiredAge = list[i].age;
			break;
		}
	}

	if (isRestricted != 0 && requiredAge > userAge)
		return NC_ERR_PSN_REQUIRED_UPDATE;
	return 0;
}

} /* namespace nc_dlg */
