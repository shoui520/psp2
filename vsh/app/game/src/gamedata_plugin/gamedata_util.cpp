/*
 * gamedata_util.cpp: Shared UI, AppMgr, filesystem, RTC, PromoterUtil, and
 * LSDB/AppDB utility helpers for SceGameDataPlugin (0x81001f64..0x81008488).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <kernel/iofilemgr_common.h>
#include <kernel/module_info.h>
#include <kernel/appmgr.h>
#include <kernel/pfsmgr.h>
#include <kernel/regmgr.h>
#include <std/new>
#include <std/string>
#include <std/vector>
#include <std/map>
#include <math/using_vectormath/v4.h>
#include <common/shared_ptr.h>
#include <common/char_encoding.h>
#include <common/string_util.h>
#include <datetime/datetime.h>
#include <rtc/rtc.h>
#include <dir/dir.h>
#include <file/localfile.h>
#include <graphics/surface/surface.h>
#include <graphics/drawobj/draw_obj.h>
#include <graphics/drawobj/text_obj.h>
#include <graphics/text/text_layout.h>
#include <plugin.h>
#include <framework.h>
#include <timer/timer.h>
#include <job/job.h>
#include <versatileparam/idparam.h>
#include <widget/core/widget.h>
#include <widget/w_scene.h>
#include <widget/w_text.h>
#include <widget/w_button.h>
#include <widget/w_plane.h>
#include <src/livespace_db/lsdb_keys.h>
#include <src/livespace_db/lsdb_value.h>
#include <src/livespace_db/appinfo_sclient_g.h>
#include "plus_local_backup.h"

#include "gamedata_plugin.h"

using namespace paf;
using namespace paf::ui;
using namespace paf::math;

#define GAMEDATA_ERR_INVALID_ARG      ((int32_t)0x80104800)
#define GAMEDATA_ERR_OUT_OF_MEMORY    ((int32_t)0x80104802)
#define GAMEDATA_ERR_NOT_FOUND        ((int32_t)0x80104807)
#define GAMEDATA_ERR_QUIT_TIMEOUT     ((int32_t)0x80104811)
#define GAMEDATA_ERR_IO_WRITE_SHORT   ((int32_t)0x80104825)
#define GAMEDATA_ERR_NO_SPACE         ((int32_t)0x80104826)

#define SCE_SYSMODULE_INTERNAL_PROMOTER_UTIL 0x80000024u

#define SCE_SHELL_UTIL_LOCK_TYPE_PS_BTN             0x00000001u
#define SCE_SHELL_UTIL_LOCK_TYPE_QUICK_MENU         0x00000002u
#define SCE_SHELL_UTIL_LOCK_TYPE_POWEROFF_MENU      0x00000004u
#define SCE_SHELL_UTIL_LOCK_TYPE_USB_CONNECTION     0x00000020u
#define SCE_SHELL_UTIL_LOCK_TYPE_MC_INSERTED        0x00000040u
#define SCE_SHELL_UTIL_LOCK_TYPE_MC_REMOVED         0x00000080u

extern "C" {
int sceSysmoduleLoadModuleInternal(uint32_t id);
int sceSysmoduleUnloadModuleInternal(uint32_t id);
int scePromoterUtilityInit(void);
int scePromoterUtilityExit(void);
int scePromoterUtilityGetSize(const char *titleId, uint64_t *size);
int ScePromoterUtil_59A6CDAE(uint32_t *count, uint32_t flags);
int ScePromoterUtil_999AD6CE(uint32_t *index, char *titleId, uint32_t bufSize);
int ScePromoterUtil_B27DA268(const char *titleId, void *info);
int ScePromoterUtil_0D76CD38(const char *titleId, void *buf, uint32_t size);
int ScePromoterUtil_5FF5CACF(const char *titleId, void *buf, uint32_t size);
int sceShellUtilLock(uint32_t type);
int sceShellUtilUnlock(uint32_t type);
int SceShellUtil_E701BA71(const char *titleId);
int sceKernelPowerLock(int32_t type);
int sceKernelPowerUnlock(int32_t type);
int SceCompatForVsh_9C107CC9(void);
int sceAppMgrGetStatusByAppId(int32_t appId, void *status);
int sceAppMgrGetStatusByName(const char *name, void *status);
int sceAppMgrGetSaveDataInfo(const char *titleId, void *info);
int sceAppMgrQuitApp(int32_t appId);
int vshAppMgrSaveDataNotifyBackupFinished(const char *titleId, int result);
int vshAppMgrSaveDataLocalBackupTargetRemoveItem(const char *titleId);
}

/* External helpers in later waves / donor TUs */
bool gamedataIsHostTransferMode(void);
bool gamedataIsHostUsbMode(void);
bool gamedataIsMiniSettingsMode(void);
int32_t gamedataGetFreeSpaceTarget(int32_t mode, int32_t mcMgrType, bool isMini);
int32_t gamedataDeletePathRecursive(const char *path);
int plusDeleteLocalBackupAllUsers(const paf::string &titleId);
bool appInfoSClientGHasTitle(AppInfoSClientG *client, const paf::string *titleId);

class ShowFreeSpaceJob : public paf::job::JobItem {
public:
	ShowFreeSpaceJob(paf::Plugin *plugin, int32_t target);
	virtual ~ShowFreeSpaceJob() {}
	virtual int32_t Run();
	virtual void Finish(int32_t result);

	uint64_t m_freeSpace;
	int32_t m_target;
	paf::Plugin *m_plugin;
};

struct PromoterUpdateInfo {
	uint32_t flags;
	uint32_t reserved;
	uint64_t size;
};

struct SystemSettingsInterface {
	SceInt32 (*loadPlugin)(const char *pluginName, const char *callerName,
			       void (*callback)(paf::Plugin *));
	void *(*openXmlFile)(const char *name);
	void *(*getCallbacks)(const char *pluginName);
	SceInt32 (*getMode)(void);
	void (*onCloseAll)(void);
	void (*openDummyPage)(const char *xml, const char *id);
	void (*closeDummyPage)(int32_t a, int32_t b);
};

namespace {

enum {
	PAGE_HASH_HOST          = 0x0BC6169Bu,
	PAGE_HASH_DEFAULT       = 0x5FCD170Eu,
	PAGE_HASH_HEADER        = 0x5FC861D1u,
	PAGE_HASH_BUSY          = 0xEF5A9EA5u,

	WIDGET_HASH_TITLE       = 0x61B40D61u,
	WIDGET_HASH_SUBTITLE    = 0xA9A56E3Cu,
	WIDGET_HASH_ICON        = 0x8EC8A520u,
	WIDGET_HASH_BG_SUB      = 0x57DADE4Du,
	WIDGET_HASH_OPTION_BTN  = 0xEE666AA0u,
	WIDGET_HASH_BACK_BTN    = 0xA5E6544Eu,
	WIDGET_HASH_BUSY_BAR    = 0x7F0A991Du,
	WIDGET_HASH_FOCUS_ROOT  = 0xB590A21Fu,
	WIDGET_HASH_STATUS_MAIN = 0x234D29A9u,
	WIDGET_HASH_STATUS_SUB  = 0xC495053Bu,
	WIDGET_HASH_STATUS_ICON = 0xE40DB49Du,

	TEX_HASH_ICON_ALT       = 0x4C7FB75Au,
	TEX_HASH_BG_HOST_MAIN   = 0xAA4DB08Du,
	TEX_HASH_BG_HOST_SUB    = 0xF855A208u,
	TEX_HASH_BG_USB         = 0x32DB6CE4u,
	TEX_HASH_BG_WIFI        = 0xE31456EEu,
	TEX_HASH_BG_PLUS        = 0x71EF487Bu,
	TEX_HASH_BG_OTHER       = 0xE9113433u,

	MSG_HASH_FREE_LABEL     = 0x30DB2375u,

	SE_HASH_OPT_SHOW        = 0x44B22ACAu,
	SE_HASH_OPT_HIDE        = 0xF1176ACCu,

	EVENT_BUTTON_DECIDE     = 0x10000008,

	GD_LSDB_KEY_TITLE_ID       = 0x10954174u,
	GD_LSDB_KEY_TITLE_DEFAULT  = 0x222641E9u,
	GD_LSDB_KEY_LOCATION       = 0x9A9B3542u,
	GD_LSDB_KEY_PARENT_TITLE   = 0xC1C050C4u,
	GD_LSDB_KEY_ATTR           = 0x19FAFFCFu,
};

static bool s_busyBarShrunk = false;
static uint32_t s_delCounter = 0;
static ScePfsRndDriveId s_workMountPoint;

} /* namespace */

/* 0x81001f64 */
void gamedataSetHeaderTitle(const paf::wstring &title)
{
	Plugin *dbgPlugin = Plugin::Find("debug_settings_plugin");
	if (dbgPlugin == NULL)
		return;
	Scene *page = dbgPlugin->PageRoot(IDParam("data_management"));
	if (page == NULL)
		return;
	Widget *titleWidget = page->FindChild(IDParam("main_page_title_text"), 0);
	if (titleWidget == NULL)
		return;
	Widget *titleCheck = page->FindChild(IDParam("main_page_title_text"), 0);
	if (titleCheck->IsInherit(Text::TypeName())) {
		Widget *titleTarget = page->FindChild(IDParam("main_page_title_text"), 0);
		if (titleTarget != NULL)
			titleTarget->SetString(title);
	}
}

/* 0x810021c4 */
void gamedataSlideHeaderTitle(const paf::wstring &title, bool reverse)
{
	Widget *inWidget = NULL;
	Widget *outWidget = NULL;

	if (!reverse) {
		Plugin *dbgPlugin = Plugin::Find("debug_settings_plugin");
		if (dbgPlugin != NULL) {
			Scene *dbgPage = dbgPlugin->PageRoot(IDParam("data_management"));
			if (dbgPage != NULL)
				inWidget = dbgPage->FindChild(IDParam("main_page_title_text"), 0);
		}
		Scene *page = g_plugin->PageRoot(IDParam(PAGE_HASH_DEFAULT));
		if (page != NULL)
			outWidget = page->FindChild(IDParam(WIDGET_HASH_TITLE), 0);
	} else {
		Plugin *dbgPlugin = Plugin::Find("debug_settings_plugin");
		if (dbgPlugin != NULL) {
			Scene *dbgPage = dbgPlugin->PageRoot(IDParam("data_management"));
			if (dbgPage != NULL)
				outWidget = dbgPage->FindChild(IDParam("main_page_title_text"), 0);
		}
		Scene *page = g_plugin->PageRoot(IDParam(PAGE_HASH_DEFAULT));
		if (page != NULL)
			inWidget = page->FindChild(IDParam(WIDGET_HASH_TITLE), 0);
	}

	if (inWidget == NULL || outWidget == NULL)
		return;

	if (reverse) {
		outWidget->SetMetaAlpha(0.0f, new Timer(200.0f, Timer::FUNC_LINEAR, 0, -1, 0),
					0x10003, 0, 0, NULL, NULL);
		v4 pos = outWidget->GetPos(0, NULL, v4(0.0f, 0.0f, 0.0f, 0.0f));
		pos.set_x(outWidget->GetPos(0, NULL, v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_x() - 400.0f);
		outWidget->SetPos(pos, new Timer(200.0f, Timer::FUNC_LINEAR, 0, -1, 0),
				  0x10000, 0, 0, NULL, NULL);

		inWidget->SetString(title);
		inWidget->SetMetaAlpha(0.0f, NULL, 0x10003, 0, 0, NULL, NULL);
		v4 inPos = inWidget->GetPos(0, NULL, v4(0.0f, 0.0f, 0.0f, 0.0f));
		inPos.set_x(400.0f);
		inWidget->SetPos(inPos, NULL, 0x10000, 0, 0, NULL, NULL);

		inWidget->SetMetaAlpha(1.0f, new Timer(200.0f, Timer::FUNC_LINEAR, 0, -1, 0),
				       0x10003, 0, 0, NULL, NULL);
		inPos = inWidget->GetPos(0, NULL, v4(0.0f, 0.0f, 0.0f, 0.0f));
		inPos.set_x(0.0f);
		inWidget->SetPos(inPos, new Timer(200.0f, Timer::FUNC_LINEAR, 0, -1, 0),
				 0x10000, 0, 0, NULL, NULL);
	} else {
		outWidget->SetMetaAlpha(0.0f, new Timer(200.0f, Timer::FUNC_LINEAR, 0, -1, 0),
					0x10003, 0, 0, NULL, NULL);
		v4 pos = outWidget->GetPos(0, NULL, v4(0.0f, 0.0f, 0.0f, 0.0f));
		pos.set_x(outWidget->GetPos(0, NULL, v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_x() + 400.0f);
		outWidget->SetPos(pos, new Timer(200.0f, Timer::FUNC_LINEAR, 0, -1, 0),
				  0x10000, 0, 0, NULL, NULL);

		inWidget->SetString(title);
		inWidget->SetMetaAlpha(0.0f, NULL, 0x10003, 0, 0, NULL, NULL);
		v4 inPos = inWidget->GetPos(0, NULL, v4(0.0f, 0.0f, 0.0f, 0.0f));
		inPos.set_x(-400.0f);
		inWidget->SetPos(inPos, NULL, 0x10000, 0, 0, NULL, NULL);

		inWidget->SetMetaAlpha(1.0f, new Timer(200.0f, Timer::FUNC_LINEAR, 0, -1, 0),
				       0x10003, 0, 0, NULL, NULL);
		inPos = inWidget->GetPos(0, NULL, v4(0.0f, 0.0f, 0.0f, 0.0f));
		inPos.set_x(0.0f);
		inWidget->SetPos(inPos, new Timer(200.0f, Timer::FUNC_LINEAR, 0, -1, 0),
				 0x10000, 0, 0, NULL, NULL);
	}
}

/* 0x81002be2 */
void gamedataSlideSubTitle(const paf::wstring &title, bool reverse)
{
	Scene *page = g_plugin->PageRoot(IDParam(PAGE_HASH_DEFAULT));
	if (page == NULL)
		return;

	Widget *inWidget;
	Widget *outWidget;
	if (!reverse) {
		inWidget = page->FindChild(IDParam(WIDGET_HASH_TITLE), 0);
		outWidget = page->FindChild(IDParam(WIDGET_HASH_SUBTITLE), 0);
	} else {
		outWidget = page->FindChild(IDParam(WIDGET_HASH_TITLE), 0);
		inWidget = page->FindChild(IDParam(WIDGET_HASH_SUBTITLE), 0);
	}

	if (inWidget == NULL || outWidget == NULL)
		return;

	if (reverse) {
		outWidget->SetMetaAlpha(0.0f, new Timer(200.0f, Timer::FUNC_LINEAR, 0, -1, 0),
					0x10003, 0, 0, NULL, NULL);
		v4 pos = outWidget->GetPos(0, NULL, v4(0.0f, 0.0f, 0.0f, 0.0f));
		pos.set_x(outWidget->GetPos(0, NULL, v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_x() - 400.0f);
		outWidget->SetPos(pos, new Timer(200.0f, Timer::FUNC_LINEAR, 0, -1, 0),
				  0x10000, 0, 0, NULL, NULL);

		inWidget->SetString(title);
		inWidget->SetMetaAlpha(0.0f, NULL, 0x10003, 0, 0, NULL, NULL);
		v4 inPos = inWidget->GetPos(0, NULL, v4(0.0f, 0.0f, 0.0f, 0.0f));
		inPos.set_x(400.0f);
		inWidget->SetPos(inPos, NULL, 0x10000, 0, 0, NULL, NULL);

		inWidget->SetMetaAlpha(1.0f, new Timer(200.0f, Timer::FUNC_LINEAR, 0, -1, 0),
				       0x10003, 0, 0, NULL, NULL);
		inPos = inWidget->GetPos(0, NULL, v4(0.0f, 0.0f, 0.0f, 0.0f));
		inPos.set_x(0.0f);
		inWidget->SetPos(inPos, new Timer(200.0f, Timer::FUNC_LINEAR, 0, -1, 0),
				 0x10000, 0, 0, NULL, NULL);
	} else {
		outWidget->SetMetaAlpha(0.0f, new Timer(200.0f, Timer::FUNC_LINEAR, 0, -1, 0),
					0x10003, 0, 0, NULL, NULL);
		v4 pos = outWidget->GetPos(0, NULL, v4(0.0f, 0.0f, 0.0f, 0.0f));
		pos.set_x(outWidget->GetPos(0, NULL, v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_x() + 400.0f);
		outWidget->SetPos(pos, new Timer(200.0f, Timer::FUNC_LINEAR, 0, -1, 0),
				  0x10000, 0, 0, NULL, NULL);

		inWidget->SetString(title);
		inWidget->SetMetaAlpha(0.0f, NULL, 0x10003, 0, 0, NULL, NULL);
		v4 inPos = inWidget->GetPos(0, NULL, v4(0.0f, 0.0f, 0.0f, 0.0f));
		inPos.set_x(-400.0f);
		inWidget->SetPos(inPos, NULL, 0x10000, 0, 0, NULL, NULL);

		inWidget->SetMetaAlpha(1.0f, new Timer(200.0f, Timer::FUNC_LINEAR, 0, -1, 0),
				       0x10003, 0, 0, NULL, NULL);
		inPos = inWidget->GetPos(0, NULL, v4(0.0f, 0.0f, 0.0f, 0.0f));
		inPos.set_x(0.0f);
		inWidget->SetPos(inPos, new Timer(200.0f, Timer::FUNC_LINEAR, 0, -1, 0),
				 0x10000, 0, 0, NULL, NULL);
	}
}

/* 0x810033a4 */
void gamedataSetPageText(const paf::wstring &text, const paf::IDParam &widgetId)
{
	Scene *page = g_plugin->PageRoot(IDParam(PAGE_HASH_DEFAULT));
	if (page == NULL)
		return;
	Widget *w = page->FindChild(widgetId, 0);
	if (w != NULL)
		w->SetString(text);
}

/* 0x81003488 */
void gamedataMeasureTextWidth(const paf::wstring &text, paf::ui::Widget *widget,
			      float *outWidth, float fontSize)
{
	if (widget == NULL)
		return;
	if (!widget->IsInherit(Text::TypeName()))
		return;

	graph::TextLayout *layout = new graph::TextLayout(NULL, 0);
	if (layout == NULL)
		return;

	graph::TextStyle style;
	((Text *)widget)->GetStyle(0, style);
	layout->SetString(text);
	layout->SetStyle(0, 0, style);
	if (fontSize > 0.0f)
		layout->SetStyleAttribute(graph::TextStyleAttribute_Point, 0, 0, fontSize);
	layout->Update(0, 0, 0);
	v2 bounds;
	layout->GetBounds(bounds);
	if (outWidth != NULL)
		*outWidth = bounds.extract_x();
}

/* 0x8100355e */
void gamedataSetPageHeader(const paf::wstring &title, paf::ui::Widget *page)
{
	if (page == NULL)
		return;

	Widget *icon = page->FindChild(IDParam(WIDGET_HASH_ICON), 0);
	if (icon != NULL) {
		if (g_mode == GAMEDATA_MODE_HOST_IMPORT || g_mode == GAMEDATA_MODE_PLUS_DOWNLOAD ||
		    g_mode == GAMEDATA_MODE_PLUS_AUTO || g_mode == GAMEDATA_MODE_BACKUP_RESTORE) {
			intrusive_ptr<graph::Surface> tex = g_plugin->GetTexture(IDParam(TEX_HASH_ICON_ALT));
			icon->SetTexture(tex);
		}
	}

	Widget *titleWidget = page->FindChild(IDParam(WIDGET_HASH_TITLE), 0);
	if (titleWidget == NULL)
		return;

	float iconMargin = 0.0f;
	titleWidget->Hide(0.0f, 0.0f);

	Widget *statusIcon = page->FindChild(IDParam(WIDGET_HASH_STATUS_ICON), 0);
	if (statusIcon != NULL)
		iconMargin = statusIcon->GetSize(0)->extract_x() + 4.0f;

	float labelWidth = 0.0f;
	Widget *statusSub = page->FindChild(IDParam(WIDGET_HASH_STATUS_SUB), 0);
	wstring freeLabel;
	if (g_plugin != NULL)
		freeLabel = g_plugin->GetString(IDParam(MSG_HASH_FREE_LABEL));

	gamedataMeasureTextWidth(freeLabel, statusSub, &labelWidth, 0.0f);
	float titleWidth = 0.0f;
	labelWidth += 24.0f;
	gamedataMeasureTextWidth(title, titleWidget, &titleWidth, 32.0f);

	float maxWidth = (480.0f - (iconMargin + labelWidth)) * 2.0f;
	v4 newSize(maxWidth, 64.0f, 0.0f, 0.0f);
	titleWidget->SetSize(newSize, NULL, 0x10004, 0, 0.0f, NULL, NULL);

	if (titleWidget->GetDrawObj(0) != NULL) {
		graph::DrawObj *drawObj = titleWidget->GetDrawObj(0);
		if (drawObj->IsInherit(graph::TextObj::DrawObjType())) {
			graph::TextObj *textObj = (graph::TextObj *)titleWidget->GetDrawObj(0);
			if (textObj != NULL) {
				float fontSize = (titleWidth <= maxWidth) ? 32.0f : 22.0f;
				textObj->SetStyleAttribute(graph::TextStyleAttribute_Point, 0, 0, fontSize);
			}
		}
	}

	titleWidget->SetString(title);
	titleWidget->Show(0xFF, NULL, NULL, 0.0f);
}

/* 0x81003a32 */
void gamedataSetHostPageHeader(const paf::wstring &title)
{
	Scene *page = g_plugin->PageRoot(IDParam(PAGE_HASH_HOST));
	if (page != NULL)
		gamedataSetPageHeader(title, page);
}

/* 0x81003ac2 */
void gamedataSetDebugBackButtonCallback(paf::ui::HandlerCB cb, void *userData)
{
	Plugin *dbgPlugin = Plugin::Find("debug_settings_plugin");
	if (dbgPlugin == NULL)
		return;
	Scene *page = dbgPlugin->PageRoot(IDParam("data_management"));
	if (page == NULL)
		return;
	Widget *btn = page->FindChild(IDParam("main_page_button_back"), 0);
	if (btn == NULL)
		return;
	Widget *btn2 = page->FindChild(IDParam("main_page_button_back"), 0);
	if (btn2->IsInherit(Button::TypeName())) {
		Widget *btn3 = page->FindChild(IDParam("main_page_button_back"), 0);
		if (btn3 != NULL) {
			btn3->DeleteEventCallback(EVENT_BUTTON_DECIDE, NULL, NULL);
			if (cb != NULL)
				btn3->AddEventCallback(EVENT_BUTTON_DECIDE, cb, userData);
		}
	}
}

/* 0x81003d74 */
void gamedataSetupPageBg(paf::ui::Widget *bgWidget)
{
	Widget *subBg = bgWidget->FindChild(IDParam(WIDGET_HASH_BG_SUB), 0);

	if (g_mode == GAMEDATA_MODE_DEFAULT || g_mode == GAMEDATA_MODE_ADDCONT) {
		Plugin *sysSettings = Plugin::Find("system_settings_main");
		if (sysSettings != NULL) {
			intrusive_ptr<graph::Surface> tex =
				sysSettings->GetTexture(IDParam("tex_settings_bg"));
			bgWidget->SetTexture(tex);
		}
	} else if (g_mode == GAMEDATA_MODE_HOST_EXPORT) {
		if (gamedataIsHostTransferMode()) {
			intrusive_ptr<graph::Surface> tex =
				g_plugin->GetTexture(IDParam(TEX_HASH_BG_HOST_MAIN));
			bgWidget->SetTexture(tex);
			if (subBg != NULL) {
				intrusive_ptr<graph::Surface> subTex =
					g_plugin->GetTexture(IDParam(TEX_HASH_BG_HOST_SUB));
				subBg->SetTexture(subTex);
			}
		} else if (gamedataIsHostUsbMode()) {
			intrusive_ptr<graph::Surface> tex =
				g_plugin->GetTexture(IDParam(TEX_HASH_BG_USB));
			bgWidget->SetTexture(tex);
			if (subBg != NULL)
				subBg->Hide(0.0f, 0.0f);
		} else {
			intrusive_ptr<graph::Surface> tex =
				g_plugin->GetTexture(IDParam(TEX_HASH_BG_WIFI));
			bgWidget->SetTexture(tex);
			if (subBg != NULL)
				subBg->Hide(0.0f, 0.0f);
		}
	} else if (g_mode == GAMEDATA_MODE_PLUS_UPLOAD) {
		intrusive_ptr<graph::Surface> tex = g_plugin->GetTexture(IDParam(TEX_HASH_BG_PLUS));
		bgWidget->SetTexture(tex);
		if (subBg != NULL)
			subBg->Hide(0.0f, 0.0f);
	} else {
		intrusive_ptr<graph::Surface> tex = g_plugin->GetTexture(IDParam(TEX_HASH_BG_OTHER));
		bgWidget->SetTexture(tex);
		if (subBg != NULL)
			subBg->Hide(0.0f, 0.0f);
	}
}

/* 0x810042f2 */
void gamedataPreloadModeTextures(int32_t mode)
{
	if (mode == GAMEDATA_MODE_PLUS_UPLOAD) {
		g_plugin->GetTexture(IDParam(TEX_HASH_BG_PLUS));
	} else if (gamedataIsHostTransferMode()) {
		g_plugin->GetTexture(IDParam(TEX_HASH_BG_HOST_MAIN));
	} else if (gamedataIsHostUsbMode()) {
		g_plugin->GetTexture(IDParam(TEX_HASH_BG_USB));
	} else {
		g_plugin->GetTexture(IDParam(TEX_HASH_BG_WIFI));
	}
}

/* 0x8100456a */
void gamedataSetOptionButton(bool show, paf::ui::HandlerCB cb, void *userData)
{
	Scene *headerPage = g_plugin->PageRoot(IDParam(PAGE_HASH_HEADER));
	if (headerPage == NULL)
		return;

	Widget *optBtn = headerPage->FindChild(IDParam(WIDGET_HASH_OPTION_BTN), 0);
	if (optBtn == NULL)
		return;

	if (show) {
		ScePafWidget_44B22ACA(optBtn, (common::transition::Type)255, 0.0f, NULL, NULL);
		optBtn->AddEventCallback(EVENT_BUTTON_DECIDE, cb, userData);
		bool isMini = false;
		g_plugin->GetArg("isMiniSettingsMode", &isMini);
		if (!isMini) {
			v4 color(0.0f, 209.0f / 255.0f, 30.0f / 255.0f, 0.93f);
			optBtn->GetDrawObj(0)->SetColor(color);
		}
	} else {
		ScePafWidget_F1176ACC(optBtn, (common::transition::Type)255, 0.0f, NULL, NULL);
		optBtn->DeleteEventCallback(EVENT_BUTTON_DECIDE, NULL, NULL);
	}
}

/* 0x8100476c */
void gamedataShowBackButton(int32_t unused, bool show)
{
	(void)unused;
	Scene *headerPage = g_plugin->PageRoot(IDParam(PAGE_HASH_HEADER));
	if (headerPage == NULL)
		return;
	Widget *backBtn = headerPage->FindChild(IDParam(WIDGET_HASH_BACK_BTN), 0);
	if (backBtn == NULL)
		return;
	if (show)
		backBtn->Show(0xFF, NULL, NULL, 0.0f);
	else
		backBtn->Hide(0.0f, 0.0f);
}

/* 0x81004886 */
void gamedataSetFocusBackButton(void)
{
	Scene *headerPage = g_plugin->PageRoot(IDParam(PAGE_HASH_HEADER));
	if (headerPage == NULL)
		return;
	Widget *backBtn = headerPage->FindChild(IDParam(WIDGET_HASH_BACK_BTN), 0);
	if (backBtn != NULL)
		backBtn->SetFocus(NULL);
}

/* 0x81004982 */
void gamedataReleaseHeaderFocus(void)
{
	Scene *headerPage = g_plugin->PageRoot(IDParam(PAGE_HASH_HEADER));
	if (headerPage == NULL)
		return;
	Widget *backBtn = headerPage->FindChild(IDParam(WIDGET_HASH_BACK_BTN), 0);
	if (backBtn != NULL)
		backBtn->ReleaseFocus();
	Widget *optBtn = headerPage->FindChild(IDParam(WIDGET_HASH_OPTION_BTN), 0);
	if (optBtn != NULL)
		optBtn->ReleaseFocus();
}

/* 0x81004ae6 */
void gamedataSetBackButtonRightFocus(paf::ui::Widget *widget)
{
	Scene *headerPage = g_plugin->PageRoot(IDParam(PAGE_HASH_HEADER));
	if (headerPage == NULL)
		return;
	Widget *backBtn = headerPage->FindChild(IDParam(WIDGET_HASH_BACK_BTN), 0);
	if (backBtn != NULL)
		backBtn->SetFocusDirectionWidget(3, widget);
}

/* 0x81004c5c */
void gamedataSetOptionButtonLeftFocus(paf::ui::Widget *widget)
{
	Scene *headerPage = g_plugin->PageRoot(IDParam(PAGE_HASH_HEADER));
	if (headerPage == NULL)
		return;
	Widget *optBtn = headerPage->FindChild(IDParam(WIDGET_HASH_OPTION_BTN), 0);
	if (optBtn != NULL)
		optBtn->SetFocusDirectionWidget(2, widget);
}

/* 0x81004dd2 */
void gamedataSetFocusWidget(paf::ui::Widget *widget)
{
	Scene *headerPage = g_plugin->PageRoot(IDParam(PAGE_HASH_HEADER));
	if (headerPage == NULL)
		return;
	Widget *backBtn = headerPage->FindChild(IDParam(WIDGET_HASH_BACK_BTN), 0);
	if (backBtn != NULL) {
		widget->SetFocusDirectionWidget(2, backBtn);
		widget->SetFocusDirectionWidget(1, widget);
		if (!widget->m_focused)
			widget->m_cursor_hidden = false;
		widget->SetFocus(NULL);
	}
}

/* 0x81004f04 */
void gamedataShowBusyPage(bool show)
{
	Scene *busyPage = g_plugin->PageRoot(IDParam(PAGE_HASH_BUSY));
	if (busyPage == NULL)
		return;
	float alpha = busyPage->m_show_a_sum;
	if (show) {
		if (alpha < 0.02f)
			ScePafWidget_44B22ACA(busyPage, (common::transition::Type)255, 0.0f, NULL, NULL);
	} else if (alpha >= 0.02f) {
		ScePafWidget_F1176ACC(busyPage, (common::transition::Type)255, 0.0f, NULL, NULL);
	}
}

/* 0x81004fd8 */
int32_t gamedataGetAppInfo(const char *titleId, LsdbAppInfoPtr &outInfo)
{
	AppInfoSClientG *client = new AppInfoSClientG();
	if (client == NULL)
		return GAMEDATA_ERR_OUT_OF_MEMORY;

	int32_t ret = client->Initialize();
	if (ret < 0) {
		delete client;
		return ret;
	}

	paf::string key(titleId != NULL ? titleId : "");
	ret = client->GetAppInfo(&key, &outInfo);
	delete client;
	if (ret < 0)
		return ret;
	return 0;
}

/* 0x810050a8 */
bool gamedataIsForegroundAppPspGame(void)
{
	SceAppMgrAppStatus status;
	sceClibMemset(&status, 0, sizeof(status));
	if (sceAppMgrGetStatusByAppId(-3, &status) < 0)
		return false;

	LsdbAppInfoPtr info(new LsdbAppInfo());
	if (info.get() == NULL)
		return false;

	if (gamedataGetAppInfo(status.appName, info) < 0)
		return false;

	LsdbValue &val = (*info)[GD_LSDB_KEY_LOCATION];
	const char *loc = (val.type == LSDB_VALUE_TEXT && val.text != NULL)
		? val.text->c_str() : "";
	return sce_paf_strncmp(loc, "ux0:pspemu/PSP/GAME", 19) == 0;
}

/* 0x810052fa */
bool gamedataIsAppRunning(const char *titleId)
{
	SceAppMgrAppStatus status;
	return sceAppMgrGetStatusByName(titleId, &status) == 0;
}

/* 0x8100532c */
bool gamedataIsParentAppRunning(const char *titleId)
{
	LsdbAppInfoPtr info(new LsdbAppInfo());
	if (info.get() == NULL)
		return false;

	if (gamedataGetAppInfo(titleId, info) < 0)
		return false;

	LsdbValue &val = (*info)[GD_LSDB_KEY_PARENT_TITLE];
	const char *parentId = (val.type == LSDB_VALUE_TEXT && val.text != NULL)
		? val.text->c_str() : "";
	return gamedataIsAppRunning(parentId);
}

/* 0x81005506 */
int32_t gamedataCheckSaveDataWritable(const char *titleId, bool *outWritable)
{
	if (outWritable != NULL)
		*outWritable = false;

	LsdbAppInfoPtr info(new LsdbAppInfo());
	if (info.get() == NULL)
		return -1;

	int32_t ret = gamedataGetAppInfo(titleId, info);
	if (ret < 0)
		return ret;

	LsdbAppInfo::iterator locIt = info->find(GD_LSDB_KEY_LOCATION);
	if (locIt != info->end()) {
		const char *loc = (locIt->second.type == LSDB_VALUE_TEXT && locIt->second.text != NULL)
			? locIt->second.text->c_str() : "";
		if (sce_paf_strncmp(loc, "gro0:", 5) == 0) {
			LsdbAppInfo::iterator attrIt = info->find(GD_LSDB_KEY_ATTR);
			if (attrIt != info->end() && (attrIt->second.integer & 1) != 0) {
				if (outWritable != NULL)
					*outWritable = true;
				return 0;
			}
		}
	}

	uint8_t sdInfo[64];
	sceClibMemset(sdInfo, 0, sizeof(sdInfo));
	ret = sceAppMgrGetSaveDataInfo(titleId, sdInfo);
	if (ret >= 0) {
		if (outWritable != NULL)
			*outWritable = true;
		return 0;
	}
	return ret;
}

/* 0x8100579c */
int32_t gamedataWaitAppQuit(const char *titleId)
{
	int32_t ret = SceShellUtil_E701BA71(titleId);
	if (ret < 0)
		return ret;

	if (ret == 0) {
		int32_t tries = 0;
		for (;;) {
			SceAppMgrAppStatus status;
			sce_paf_memset(&status, 0, sizeof(status));
			if (sceAppMgrGetStatusByName(titleId, &status) != 0)
				break;
			thread::Sleep(100);
			if (++tries > 600)
				return GAMEDATA_ERR_QUIT_TIMEOUT;
		}
	}

	LsdbAppInfoPtr info(new LsdbAppInfo());
	ret = gamedataGetAppInfo(titleId, info);
	if (ret >= 0) {
		LsdbValue &val = (*info)[GD_LSDB_KEY_PARENT_TITLE];
		const char *parentId = (val.type == LSDB_VALUE_TEXT && val.text != NULL)
			? val.text->c_str() : "";
		if (parentId != NULL && parentId[0] != '\0') {
			int32_t tries = 0;
			for (;;) {
				SceAppMgrAppStatus status;
				sce_paf_memset(&status, 0, sizeof(status));
				if (sceAppMgrGetStatusByName(parentId, &status) != 0)
					break;
				thread::Sleep(100);
				if (++tries > 600)
					return GAMEDATA_ERR_QUIT_TIMEOUT;
			}
		}
	}
	return 0;
}

/* 0x81005a2e */
void gamedataShowHostStatusBar(paf::ui::Widget *page)
{
	if (page == NULL)
		page = g_plugin->PageRoot(IDParam(PAGE_HASH_HOST));
	if (page == NULL)
		return;

	Widget *mainText = page->FindChild(IDParam(WIDGET_HASH_STATUS_MAIN), 0);
	if (mainText != NULL) {
		mainText->SetString(wstring(L""));
		mainText->Show(0xFF, NULL, NULL, 0.0f);
	}

	Widget *subText = page->FindChild(IDParam(WIDGET_HASH_STATUS_SUB), 0);
	if (subText != NULL) {
		subText->SetString(wstring(L""));
		subText->Show(0xFF, NULL, NULL, 0.0f);
	}

	Widget *icon = page->FindChild(IDParam(WIDGET_HASH_STATUS_ICON), 0);
	if (icon != NULL)
		icon->Show(0xFF, NULL, NULL, 0.0f);
}

/* 0x81005d54 */
void gamedataHideHostStatusBar(paf::ui::Widget *page)
{
	if (page == NULL)
		page = g_plugin->PageRoot(IDParam(PAGE_HASH_HOST));
	if (page == NULL)
		return;

	Widget *mainText = page->FindChild(IDParam(WIDGET_HASH_STATUS_MAIN), 0);
	if (mainText != NULL) {
		mainText->SetString(wstring(L""));
		mainText->Hide(0.0f, 0.0f);
	}

	Widget *subText = page->FindChild(IDParam(WIDGET_HASH_STATUS_SUB), 0);
	if (subText != NULL) {
		subText->SetString(wstring(L""));
		subText->Hide(0.0f, 0.0f);
	}

	Widget *icon = page->FindChild(IDParam(WIDGET_HASH_STATUS_ICON), 0);
	if (icon != NULL)
		icon->Hide(0.0f, 0.0f);
}

/* 0x81006076 */
void gamedataEnqueueShowFreeSpaceJob(void)
{
	int32_t target = gamedataGetFreeSpaceTarget(g_mode, g_mcMgrType, gamedataIsMiniSettingsMode());
	if (target == 0 || g_jobQueue == NULL)
		return;

	common::SharedPtr<job::JobItem> job(new ShowFreeSpaceJob(g_plugin, target));
	if (job.get() != NULL)
		g_jobQueue->Enqueue(job);
}

/* 0x8100615e */
int32_t gamedataQuitAppAndWait(const char *titleId)
{
	SceAppMgrAppStatus status;
	sceClibMemset(&status, 0, sizeof(status));
	int32_t ret = sceAppMgrGetStatusByName(titleId, &status);
	if (ret < 0)
		return 0;

	ret = sceAppMgrQuitApp(status.appId);
	if (ret < 0)
		return ret;

	return gamedataWaitAppQuit(titleId);
}

/* 0x81006212 */
__attribute__((noinline))
int32_t gamedataRenameAndDelete(const char *path)
{
	char tmpPath[256];
	sce_paf_snprintf(tmpPath, sizeof(tmpPath), "%s_DEL_%04u", path, s_delCounter++);
	int32_t ret = LocalFile::RenameFile(path, tmpPath);
	if (ret >= 0)
		return gamedataDeletePathRecursive(tmpPath);
	return gamedataDeletePathRecursive(path);
}

/* 0x810062e6 */
void gamedataPlayCommonSE(int32_t type)
{
	int32_t seId;
	if (type == 0)
		seId = 1;
	else if (type == 1)
		seId = 2;
	else if (type == 2)
		seId = 3;
	else
		return;

	Framework *fw = Framework::Instance();
	if (fw != NULL)
		fw->PlayCommonSE(seId, 1.0f, false);
}

/* 0x8100631c */
void gamedataNotifySystemSettings(bool close)
{
	Plugin *sysSettings = Plugin::Find("system_settings_main");
	if (sysSettings == NULL)
		return;
	SystemSettingsInterface *iface = (SystemSettingsInterface *)sysSettings->GetInterface(1);
	if (iface == NULL)
		return;
	if (close)
		iface->closeDummyPage(0, 0);
	else
		iface->openDummyPage("debug_settings.xml", "data_management_dummy");
}

/* 0x8100635e */
int32_t gamedataGetAccountId(uint64_t *outAccountId)
{
	*outAccountId = 0;
	uint8_t buf[8];
	int32_t ret = sceRegMgrGetKeyBin("/CONFIG/NP", "account_id", buf, sizeof(buf));
	if (ret >= 0) {
		sce_paf_memcpy(outAccountId, buf, 8);
		return 0;
	}
	return ret;
}

/* 0x810063b4 */
bool gamedataIsParentalRestricted(int32_t level)
{
	int32_t control = 11;
	if (sceRegMgrGetKeyInt("/CONFIG/SECURITY/PARENTAL", "content_start_control", &control) < 0)
		return false;
	return (control > 0 && level > control);
}

/* 0x81006406 */
int32_t gamedataCopyFile(const char *srcPath, const char *dstPath)
{
	void *buf = sce_paf_malloc(0x10000);
	if (buf == NULL)
		return GAMEDATA_ERR_OUT_OF_MEMORY;

	int32_t err = 0;
	common::SharedPtr<File> src = LocalFile::Open(srcPath, 1, 0, &err);
	if (src.get() == NULL) {
		sce_paf_free(buf);
		return err;
	}

	common::SharedPtr<File> dst = LocalFile::Open(dstPath, 0x602, 0666, &err);
	if (dst.get() == NULL) {
		sce_paf_free(buf);
		return err;
	}

	int32_t ret = 0;
	for (;;) {
		int32_t readBytes = src->Read(buf, 0x10000);
		if (readBytes < 0) {
			ret = readBytes;
			break;
		}
		if (readBytes == 0)
			break;

		int32_t written = dst->Write(buf, (size_t)readBytes);
		if (written < 0) {
			ret = written;
			break;
		}
		if (written != readBytes) {
			ret = GAMEDATA_ERR_IO_WRITE_SHORT;
			break;
		}
	}

	sce_paf_free(buf);
	return ret;
}

/* 0x8100667e */
int32_t gamedataWriteBufferToFile(const char *path, const void *buf, SceSize size)
{
	int32_t err = 0;
	common::SharedPtr<File> file = LocalFile::Open(path, 0x602, 0666, &err);
	if (file.get() == NULL)
		return err;

	int32_t written = file->Write(buf, size);
	if (written < 0)
		return written;
	if ((SceSize)written != size)
		return GAMEDATA_ERR_IO_WRITE_SHORT;
	return 0;
}

/* 0x810067c6 */
int32_t gamedataRecreateDir(const char *path)
{
	LocalFileStat st;
	if (LocalFile::Getstat(path, &st) >= 0) {
		int32_t ret = gamedataRenameAndDelete(path);
		if (ret < 0)
			return ret;
	}
	return Dir::CreateRecursive(path, 6);
}

/* 0x8100688e */
int32_t gamedataDeleteIfExists(const char *path)
{
	LocalFileStat st;
	int32_t ret = LocalFile::Getstat(path, &st);
	if (ret == (int32_t)0x80AF5022)
		return 0;
	if (ret < 0)
		return ret;
	return gamedataRenameAndDelete(path);
}

/* 0x8100693a */
int32_t gamedataFormatUtcTick(const paf::rtc::Tick *utcTick, paf::string *out)
{
	rtc::Tick localTick;
	int32_t ret = rtc::ConvertUtcToLocalTime(utcTick, &localTick);
	if (ret < 0)
		return ret;

	rtc::DateTime rtcDt;
	ret = rtc::ConvertTickToDateTime(&localTick, &rtcDt, NULL);
	if (ret < 0)
		return ret;

	wchar_t buf[64] = { 0 };
	datetime::DateTime dt(rtcDt.year, rtcDt.month, rtcDt.day,
			      rtcDt.hour, rtcDt.minute, rtcDt.second, rtcDt.microsecond);
	dt.Format(buf, 128, L"%c", false);
	wstring wbuf(buf);
	paf::string utf8Text;
	common::Utf16ToUtf8(wbuf, &utf8Text);
	*out = utf8Text;
	return 0;
}

/* 0x81006a46 */
paf::string gamedataFormatDateTime(const paf::datetime::DateTime &dt)
{
	paf::datetime::DateTime localDt = dt;
	rtc::Tick tick = datetime::DateTime::ConvertDateTimeToRtcTick(localDt);
	paf::string out;
	gamedataFormatUtcTick(&tick, &out);
	return out;
}

/* 0x81006a8a */
void gamedataLockShellAndPower(void)
{
	sceShellUtilLock(SCE_SHELL_UTIL_LOCK_TYPE_PS_BTN | SCE_SHELL_UTIL_LOCK_TYPE_QUICK_MENU);
	sceKernelPowerLock(0);
}

/* 0x81006a9a */
void gamedataUnlockShellAndPower(void)
{
	sceKernelPowerUnlock(0);
	sceShellUtilUnlock(SCE_SHELL_UTIL_LOCK_TYPE_PS_BTN | SCE_SHELL_UTIL_LOCK_TYPE_QUICK_MENU);
}

/* 0x81006aaa */
bool gamedataIsValidTitleId(const char *titleId)
{
	if (titleId == NULL || sce_paf_strlen(titleId) != 9)
		return false;

	if (titleId[0] != 'P' && titleId[0] != 'S')
		return false;

	for (int32_t i = 1; i < 4; ++i) {
		if (titleId[i] < 'A' || titleId[i] > 'Z')
			return false;
	}

	for (int32_t i = 4; i < 9; ++i) {
		if (titleId[i] < '0' || titleId[i] > '9')
			return false;
	}

	return true;
}

/* 0x81006b38 */
int32_t gamedataGetAppInfoByContentId(const char *contentId, LsdbAppInfoPtr &outInfo)
{
	AppInfoSClientG client;
	int32_t ret = client.Initialize();
	if (ret < 0)
		return ret;

	LsdbQueryCondition cond;
	cond.key = GD_LSDB_KEY_TITLE_ID;
	cond.op = LSDB_QUERY_OP_EQUAL;
	cond.mask = 0;
	cond.next = NULL;
	cond.values.push_back(LsdbValue(paf::string(contentId)));

	paf::vector<paf::string> titles;
	ret = client.FindTitles(&cond, &titles, 0);
	if (ret < 0)
		return ret;
	if (titles.empty())
		return GAMEDATA_ERR_NOT_FOUND;

	return client.GetAppInfo(&titles[0], &outInfo);
}

/* 0x81006dc8 */
int32_t gamedataGetAppLocationType(const char *titleId, int32_t *outType)
{
	LsdbAppInfoPtr info(new LsdbAppInfo());
	if (info.get() == NULL)
		return -1;

	int32_t ret = gamedataGetAppInfo(titleId, info);
	if (ret < 0)
		return ret;

	LsdbValue &locVal = (*info)[GD_LSDB_KEY_LOCATION];
	const char *loc = (locVal.type == LSDB_VALUE_TEXT && locVal.text != NULL)
		? locVal.text->c_str() : "";

	int32_t type = 2;
	if (sce_paf_strncmp(loc, "ux0:pspemu/PSP/GAME", 19) == 0) {
		type = 3;
	} else if (sce_paf_strncmp(loc, "gro0:", 5) == 0) {
		LsdbValue &attrVal = (*info)[GD_LSDB_KEY_ATTR];
		if ((attrVal.integer & 1) != 0)
			type = 1;
		else
			type = 0;
	}

	if (outType != NULL)
		*outType = type;
	return 0;
}

/* 0x81007012 */
paf::string gamedataGetLocalizedTitle(const char *titleId)
{
	static const uint32_t kLocaleTitleKeys[20] = {
		0x48918F2Au, 0x35F2280Du, 0x37B8E4C7u, 0x7FA8B480u,
		0x11BA6EA8u, 0x9080E403u, 0x45DF1755u, 0xE292E13Au,
		0x3C6E7630u, 0xD24A8396u, 0x733075B8u, 0xE79FA21Fu,
		0x8837C0C8u, 0x4B6D0C50u, 0x1A59A381u, 0x91970746u,
		0x1F560AFBu, 0x57B27A2Eu, 0x40A299B8u, 0xB8599F8Cu
	};

	paf::string result;
	LsdbAppInfoPtr info(new LsdbAppInfo());
	if (info.get() == NULL)
		return result;

	if (gamedataGetAppInfo(titleId, info) < 0)
		return result;

	int32_t lang = 1;
	sceRegMgrGetKeyInt("/CONFIG/SYSTEM", "language", &lang);
	if (lang >= 0 && lang < 20) {
		LsdbAppInfo::iterator it = info->find(kLocaleTitleKeys[lang]);
		if (it != info->end() && it->second.type == LSDB_VALUE_TEXT &&
		    it->second.text != NULL && !it->second.text->empty()) {
			result = *it->second.text;
			return result;
		}
	}

	LsdbAppInfo::iterator defIt = info->find(GD_LSDB_KEY_TITLE_DEFAULT);
	if (defIt != info->end() && defIt->second.type == LSDB_VALUE_TEXT &&
	    defIt->second.text != NULL) {
		result = *defIt->second.text;
	}
	return result;
}

/* 0x81007312 */
int32_t gamedataMountWorkDir(void)
{
	return sceAppMgrWorkDirMount(202, &s_workMountPoint);
}

/* 0x81007324 */
int32_t gamedataUmountWorkDir(void)
{
	return sceAppMgrUmount(s_workMountPoint.drive_id);
}

/* 0x81007334 */
int32_t gamedataFormatRtcDateTime(paf::rtc::DateTime dt, paf::string *out)
{
	rtc::Tick utcTick;
	int32_t ret = rtc::ConvertDateTimeToTick(&dt, &utcTick);
	if (ret < 0)
		return ret;
	return gamedataFormatUtcTick(&utcTick, out);
}

/* 0x810073ae */
int32_t gamedataFormatRfc3339(const paf::string &rfc, paf::string *out)
{
	rtc::Tick utcTick;
	int32_t ret = rtc::ParseRFC3339(&utcTick, rfc.c_str());
	if (ret >= 0)
		ret = gamedataFormatUtcTick(&utcTick, out);
	return ret;
}

/* 0x810073ec */
int32_t gamedataFormatSqliteDateTime(const paf::string &sqlDt, paf::string *out)
{
	rtc::Tick utcTick;
	int32_t ret = rtc::ParseSQLiteDateTime(&utcTick, sqlDt.c_str());
	if (ret >= 0)
		ret = gamedataFormatUtcTick(&utcTick, out);
	return ret;
}

/* 0x8100742a */
void gamedataReplaceNewlines(paf::string &str)
{
	if (str.empty())
		return;
	char *buf = (char *)str.c_str();
	for (size_t i = 0; buf[i] != '\0'; ++i) {
		if (buf[i] == '\n')
			buf[i] = ' ';
	}
}

/* 0x8100745c */
int32_t gamedataIsAppInDb(const char *titleId, bool *outExists)
{
	AppInfoSClientG client;
	int32_t ret = client.Initialize();
	if (ret < 0)
		return ret;

	paf::string key(titleId != NULL ? titleId : "");
	bool exists = (client.HasAppInfo(&key) != 0);
	if (outExists != NULL)
		*outExists = exists;
	return 0;
}

/* 0x810074f2 */
int32_t gamedataGetSystemSwVersion(uint32_t *outVersion)
{
	SceKernelSystemSwVersion fwInfo;
	sceClibMemset(&fwInfo, 0, sizeof(fwInfo));
	fwInfo.size = sizeof(fwInfo);
	int32_t ret = sceKernelGetSystemSwVersion(&fwInfo);
	if (ret >= 0) {
		if (outVersion != NULL) {
			outVersion[0] = fwInfo.version;
			outVersion[1] = fwInfo.versionExtra;
		}
		return 0;
	}
	return ret;
}

/* 0x8100753e */
int32_t gamedataGetPspSwVersion(int32_t *outVersion)
{
	int32_t ret = SceCompatForVsh_9C107CC9();
	if (ret >= 0) {
		if (outVersion != NULL)
			*outVersion = ret;
		return 0;
	}
	return ret;
}

/* 0x81007554 */
bool gamedataIsHostMediaType(int32_t mediaType)
{
	if (mediaType == 3 || mediaType == 11 || mediaType == 12 ||
	    mediaType == 4 || mediaType == 10)
		return true;
	return false;
}

/* 0x81007570 */
int32_t gamedataMediaTypeToHostType(int32_t mediaType)
{
	int32_t result = 4;
	switch (mediaType) {
	case 3:
		result = 11;
		break;
	case 5:
		result = 5;
		break;
	case 6:
		result = 6;
		break;
	case 7:
		result = 7;
		break;
	case 9:
		result = 8;
		break;
	case 10:
		result = 9;
		break;
	case 11:
		result = 12;
		break;
	case 13:
		result = 0;
		break;
	case 14:
		result = 1;
		break;
	default:
		break;
	}
	return result;
}

/* 0x810075b0 */
int32_t gamedataHostTypeToMediaType(int32_t hostType)
{
	int32_t result = 4;
	switch (hostType) {
	case 0:
		result = 13;
		break;
	case 1:
		result = 14;
		break;
	case 5:
		result = 5;
		break;
	case 6:
		result = 6;
		break;
	case 7:
		result = 7;
		break;
	case 8:
		result = 9;
		break;
	case 9:
		result = 10;
		break;
	case 11:
		result = 3;
		break;
	case 12:
		result = 11;
		break;
	default:
		break;
	}
	return result;
}

/* 0x810075f2 */
int32_t gamedataGetPromoterAppList(paf::vector<paf::string> &outList)
{
	int32_t ret = sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_PROMOTER_UTIL);
	if (ret == 0) {
		ret = scePromoterUtilityInit();
		uint32_t count = 0;
		if (ret == 0)
			ret = ScePromoterUtil_59A6CDAE(&count, 0);

		char titleBuf[12];
		sce_paf_memset(titleBuf, 0, sizeof(titleBuf));
		for (uint32_t i = 0; i < count; ++i) {
			ret = ScePromoterUtil_999AD6CE(&i, titleBuf, sizeof(titleBuf));
			if (ret < 0)
				break;
			outList.push_back(paf::string(titleBuf));
		}

		scePromoterUtilityExit();
		sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_PROMOTER_UTIL);
	}
	return ret;
}

/* 0x81007726 */
int32_t gamedataGetPromoterAppSize(const char *titleId, uint64_t *outSize)
{
	int32_t ret = sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_PROMOTER_UTIL);
	if (ret >= 0) {
		ret = scePromoterUtilityInit();
		if (ret >= 0) {
			ret = scePromoterUtilityGetSize(titleId, outSize);
			int32_t exitRet = scePromoterUtilityExit();
			if (exitRet < 0 && ret >= 0)
				ret = exitRet;
		}
		int32_t unloadRet = sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_PROMOTER_UTIL);
		if (unloadRet < 0 && ret >= 0)
			return unloadRet;
	}
	return ret;
}

/* 0x81007778 */
int32_t gamedataGetPromoterUpdateInfo(const char *titleId, uint32_t *outFlags, uint64_t *outSize)
{
	int32_t ret = sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_PROMOTER_UTIL);
	if (ret == 0) {
		ret = scePromoterUtilityInit();
		if (ret == 0) {
			PromoterUpdateInfo info;
			sceClibMemset(&info, 0, sizeof(info));
			ret = ScePromoterUtil_B27DA268(titleId, &info);
			if (ret >= 0 && info.flags != 0 && info.size > 0) {
				if (outFlags != NULL)
					*outFlags = info.flags;
				if (outSize != NULL)
					*outSize = info.size;
			}
		}
		int32_t exitRet = scePromoterUtilityExit();
		if (ret >= 0 && exitRet < 0)
			ret = exitRet;
		int32_t unloadRet = sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_PROMOTER_UTIL);
		if (ret >= 0 && unloadRet < 0)
			ret = unloadRet;
	}
	return ret;
}

/* 0x8100782c */
int32_t gamedataGetPromoterExtraInfo(void *appInfoBuf, const char *appTitleId,
				     void *statusBuf, const char *statusTitleId)
{
	if ((appInfoBuf == NULL || appTitleId == NULL) && (statusBuf == NULL || statusTitleId == NULL))
		return GAMEDATA_ERR_INVALID_ARG;

	int32_t ret = sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_PROMOTER_UTIL);
	if (ret == 0) {
		ret = scePromoterUtilityInit();
		if (ret == 0) {
			if (statusBuf != NULL) {
				int32_t statusRet = ScePromoterUtil_0D76CD38(statusTitleId, statusBuf, 72);
				if (statusRet < 0)
					ret = statusRet;
			}
			if (appInfoBuf != NULL) {
				int32_t infoRet = ScePromoterUtil_5FF5CACF(appTitleId, appInfoBuf, 232);
				if (infoRet < 0 && ret == 0)
					ret = infoRet;
			}
		}
		int32_t exitRet = scePromoterUtilityExit();
		if (ret >= 0 && exitRet < 0)
			ret = exitRet;
		int32_t unloadRet = sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_PROMOTER_UTIL);
		if (ret >= 0 && unloadRet < 0)
			return unloadRet;
	}
	return ret;
}

/* 0x810078b2 */
void gamedataAdjustPageHeightForBusyBar(bool shrink)
{
	if (s_busyBarShrunk == shrink)
		return;

	Scene *busyPage = g_plugin->PageRoot(IDParam(PAGE_HASH_BUSY));
	if (busyPage == NULL)
		return;

	v4 barSize(0.0f, 0.0f, 0.0f, 0.0f);
	Widget *bar = busyPage->FindChild(IDParam(WIDGET_HASH_BUSY_BAR), 0);
	if (bar != NULL)
		barSize = *bar->GetSize(0);

	Scene *page = g_plugin->PageRoot(IDParam(PAGE_HASH_HOST));
	if (page == NULL)
		page = g_plugin->PageRoot(IDParam(PAGE_HASH_DEFAULT));
	if (page == NULL)
		return;

	Widget *root = page->FindChild(IDParam(WIDGET_HASH_FOCUS_ROOT), 0);
	if (root == NULL)
		return;

	v4 sz = *root->GetSize(0);
	if (shrink)
		sz.set_y(sz.extract_y() - barSize.extract_y());
	else
		sz.set_y(sz.extract_y() + barSize.extract_y());

	root->SetSize(sz, NULL, 0x10004, 0, 0.0f, NULL, NULL);
	s_busyBarShrunk = shrink;
}

/* 0x81007b9a */
bool gamedataIsSpecialSystemApp(const paf::string &titleId)
{
	paf::vector<paf::string> list;
	list.push_back(paf::string("PCSC00025"));
	list.push_back(paf::string("PCSC80003"));
	list.push_back(paf::string("PCSC00046"));

	for (size_t i = 0; i < list.size(); ++i) {
		if (sce_paf_strcmp(titleId.c_str(), list[i].c_str()) == 0)
			return true;
	}
	return false;
}

/* 0x81007da0 */
bool gamedataIsSpecialUpdateApp(const paf::string &titleId)
{
	paf::vector<paf::string> list;
	list.push_back(paf::string("PCSC80012"));

	for (size_t i = 0; i < list.size(); ++i) {
		if (sce_paf_strcmp(titleId.c_str(), list[i].c_str()) == 0)
			return true;
	}
	return false;
}

/* 0x81007ed6 */
void gamedataSetupIconLoadOption(int32_t iconType, paf::graph::Surface::LoadOption *opt)
{
	switch (iconType) {
	case 0:
		opt->keep_aspect = true;
		opt->scale.w = 128;
		opt->scale.h = 128;
		opt->resize_type = image::ImageResizeType_NearestNeighbor;
		break;
	case 1:
		opt->keep_aspect = true;
		opt->scale.w = 144;
		opt->scale.h = 80;
		opt->resize_type = image::ImageResizeType_NearestNeighbor;
		break;
	case 2:
		opt->keep_aspect = true;
		opt->scale.w = 240;
		opt->scale.h = 240;
		opt->resize_type = image::ImageResizeType_NearestNeighbor;
		break;
	default:
		break;
	}
}

/* 0x81007f1a */
int32_t gamedataGetParentTitleId(const char *titleId, paf::string *outParentId)
{
	AppInfoSClientG client;
	int32_t ret = client.Initialize();
	if (ret < 0)
		return ret;

	LsdbAppInfoPtr info(new LsdbAppInfo());
	if (info.get() == NULL)
		return ret;

	paf::string key(titleId != NULL ? titleId : "");
	ret = client.GetAppInfo(&key, &info);
	if (ret < 0)
		return ret;

	LsdbAppInfo::iterator it = info->find(GD_LSDB_KEY_TITLE_ID);
	if (it == info->end())
		return GAMEDATA_ERR_NOT_FOUND;

	if (outParentId != NULL) {
		const char *val = (it->second.type == LSDB_VALUE_TEXT && it->second.text != NULL)
			? it->second.text->c_str() : "";
		*outParentId = val;
	}
	return 0;
}

/* 0x810081ac */
int32_t gamedataLockSaveData(const char *titleId)
{
	if (titleId == NULL)
		return GAMEDATA_ERR_INVALID_ARG;

	paf::string parentId;
	int32_t ret = gamedataGetParentTitleId(titleId, &parentId);
	if (ret < 0)
		return ret;

	char shortId[16];
	sceClibMemset(shortId, 0, sizeof(shortId));
	sceClibStrncpy(shortId, parentId.c_str(), 9);
	vshAppMgrSaveDataNotifyBackupFinished(shortId, 0);
	return 0;
}

/* 0x8100823c */
int32_t gamedataUnlockAndCleanBackup(const char *titleId, const bool *deleteAllUsers)
{
	paf::string parentId;
	int32_t ret = gamedataGetParentTitleId(titleId, &parentId);
	if (ret < 0)
		return ret;

	char shortId[16];
	sceClibMemset(shortId, 0, sizeof(shortId));
	sceClibStrncpy(shortId, parentId.c_str(), 9);
	vshAppMgrSaveDataLocalBackupTargetRemoveItem(shortId);
	if (*deleteAllUsers)
		plusDeleteLocalBackupAllUsers(parentId);
	else
		plusLocalBackupDelete(parentId);
	return 0;
}

/* 0x810082d2 */
int32_t gamedataCheckUx0TempSpace(uint64_t *outShortage)
{
	SceIoDevInfo devInfo;
	int32_t ret = sceIoDevctl("ux0:", 0x3001u, NULL, 0, &devInfo, sizeof(devInfo));
	if (ret < 0)
		return ret;

	uint64_t cluster = (uint64_t)devInfo.clusterSize;
	uint64_t freeSize = (uint64_t)devInfo.freeSize;
	uint64_t need = ((0x20000ULL + (cluster - 1)) / cluster) * cluster;
	need += ((131204ULL + (cluster - 1)) / cluster) * cluster;

	if (!Dir::IsDirectory("ux0:temp/game"))
		need += cluster;
	if (!Dir::IsDirectory("ux0:temp"))
		need += cluster;

	if (need > freeSize) {
		if (outShortage != NULL)
			*outShortage = need - freeSize;
		return GAMEDATA_ERR_NO_SPACE;
	}

	if (outShortage != NULL)
		*outShortage = 0;
	return 0;
}

/* 0x81008400..0x81008418 */
class GameDataPerfTimer {
public:
	GameDataPerfTimer();
	int32_t Reset();
	void Mark();
	void Finish();

	rtc::Tick m_tick;
};

int32_t GameDataPerfTimer::Reset()
{
	return rtc::GetCurrentTick(&m_tick);
}

GameDataPerfTimer::GameDataPerfTimer()
{
	rtc::GetCurrentTick(&m_tick);
}

void GameDataPerfTimer::Mark()
{
}

void GameDataPerfTimer::Finish()
{
}
