/*
 * gamedata_plugin.cpp: SceGameDataPlugin entry points and PAF plugin lifecycle
 * (0x81000000..0x81001f64).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/new>
#include <std/string>
#include <math/using_vectormath/v4.h>
#include <graphics/drawobj/draw_obj.h>
#include <module/module.h>
#include <plugin.h>
#include <framework.h>
#include <job/job.h>
#include <thread/thread.h>
#include <versatileparam/idparam.h>
#include <widget/core/environment.h>
#include <widget/core/event.h>
#include <widget/w_scene.h>
#include <widget/core/widget.h>
#include <widget/w_corner_button.h>
#include <widget/w_file_list.h>
#include <src/livespace_db/lsdb_keys.h>

#include "gamedata_plugin.h"

using namespace paf;
using namespace paf::ui;

namespace {

enum {
	PAGE_HASH_HOST          = 0x0BC6169Bu,
	PAGE_HASH_DELETE        = 0x94830ABEu,
	PAGE_HASH_DEFAULT       = 0x5FCD170Eu,
	PAGE_HASH_HEADER        = 0x5FC861D1u,

	WIDGET_HASH_FOCUS_ROOT  = 0xB590A21Fu,
	WIDGET_HASH_BG_PLANE    = 0x7E6E89D4u,
	WIDGET_HASH_BG_IMAGE    = 0xE40DB49Du,
	WIDGET_HASH_OPTION_BTN  = 0xEE666AA0u,
	WIDGET_HASH_BACK_BTN    = 0xA5E6544Eu,
	WIDGET_HASH_FOOTER      = 0x028C8B3Bu,
	WIDGET_HASH_TITLE_SLOT  = 0xCA13A060u,

	TEMPLATE_HASH_HOST_BG   = 0x5BC86A61u,
	TEMPLATE_HASH_PLUS_BG   = 0xE82F957Cu,

	TEX_HASH_PLUS_UPLOAD    = 0x02C09D98u,
	TEX_HASH_PLUS_DOWNLOAD  = 0xD7B661E7u,

	MSG_HASH_DEFAULT_TITLE  = 0xF9149E84u,

	EVENT_PAGE_CLOSE_DONE   = 0x00100002,
	EVENT_BUTTON_DECIDE     = 0x10000008,
	EVENT_PLUGIN_NOTIFY     = 0x10000003,
};

struct PluginEventInterface {
	void (*onEvent)(const int32_t *event);
};

} /* namespace */

paf::Plugin *g_plugin = NULL;
GameDataControllerBase *g_controller = NULL;
paf::job::JobQueue *g_jobQueue = NULL;
paf::Module *g_mtpClientModule = NULL;
bool g_unloading = false;
int32_t g_mode = 0;
int32_t g_mcMgrType = 0;
bool g_isRunning = false;
paf::thread::RMutex g_runningMutex("SceGameDataPluginRunningFlag", 0);

static void onPageCloseComplete(int32_t type, Handler *handler, Event *event, void *userData);
static void onBackButton(int32_t type, Handler *handler, Event *event, void *userData);
static void onFurlPop(FurlStack *stack, void *userData);
static void onPluginInterfaceEvent(const int32_t *event);
static void pluginSetParam(Plugin::InitParam2 *param);
static void pluginInit(Plugin *plugin);
static void pluginStart(Plugin *plugin);
static void pluginStop(Plugin *plugin);
static void pluginExit(Plugin *plugin);
static __attribute__((noinline)) void setModuleInterface(Module *module);

static PluginEventInterface s_pluginInterface = {
	onPluginInterfaceEvent
};

static Plugin::ModuleInterface s_moduleInterface = {
	pluginSetParam,
	pluginInit,
	pluginStart,
	pluginStop,
	pluginExit
};

PAF_VECTOR_NOINLINE_COPY(paf::ui::ResolutionData)

namespace paf {

template<>
int vector<ui::FocusShape, allocator<ui::FocusShape> >::push_back(const ui::FocusShape &val)
{
	int result;

	if (count + 1 <= limit || (result = reserve(limit + 10)) != 0) {
		PAF_PLACEMENT_NEW_COPY(&ptr[count], ui::FocusShape, val);
		result = ++count;
	}
	return result;
}

} /* namespace paf */

extern "C" {
extern void *__dso_handle;
void *__dso_handle;
extern void (*__start__Zpreinit_array[])(void);
extern void (*__stop__Zpreinit_array[])(void);
extern void (*__start__Zinit_array[])(void);
extern void (*__stop__Zinit_array[])(void);
void __cxa_finalize(void *dso);
}

__attribute__((noinline)) void gamedataRunInitArray(void)
{
	void (**init)(void);

	__dso_handle = &__dso_handle;
	for (init = __start__Zpreinit_array; init < __stop__Zpreinit_array; ++init) {
		if (*init != NULL)
			(*init)();
	}
	for (init = __start__Zinit_array; init < __stop__Zinit_array; ++init) {
		if (*init != NULL)
			(*init)();
	}
}

__attribute__((noinline)) void gamedataRunFiniArray(void)
{
	__cxa_finalize(&__dso_handle);
}

/* 0x81000000 */
extern "C" int module_start(SceSize arglen, const void *argp)
{
	(void)arglen;
	gamedataRunInitArray();
	setModuleInterface(*static_cast<Module *const *>(argp));
	return 0;
}

/* 0x81000012 */
extern "C" int module_stop(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	gamedataRunFiniArray();
	return 0;
}

/* 0x8100001C */
void gamedataClosePluginPages(void)
{
	IDParam pageId;

	if (g_mode == GAMEDATA_MODE_HOST_EXPORT ||
	    g_mode == GAMEDATA_MODE_HOST_IMPORT ||
	    g_mode == GAMEDATA_MODE_PLUS_UPLOAD ||
	    g_mode == GAMEDATA_MODE_PLUS_DOWNLOAD ||
	    g_mode == GAMEDATA_MODE_PLUS_AUTO ||
	    g_mode == GAMEDATA_MODE_BACKUP_RESTORE) {
		pageId.SetIDHash(PAGE_HASH_HOST);
	} else if (g_mode == GAMEDATA_MODE_DELETE) {
		pageId.SetIDHash(PAGE_HASH_DELETE);
	} else {
		pageId.SetIDHash(PAGE_HASH_DEFAULT);
	}

	Scene *page = g_plugin->PageRoot(pageId);
	if (page != NULL) {
		g_furlMgr->page = NULL;
		page->AddEventListener(EVENT_PAGE_CLOSE_DONE,
			new EventCBListener(onPageCloseComplete, NULL), false);
		Plugin::PageCloseParam closeParam;
		closeParam.fade = true;
		g_plugin->PageClose(pageId, closeParam);
	}

	Plugin::PageCloseParam headerCloseParam;
	headerCloseParam.fade = true;
	g_plugin->PageClose(IDParam(PAGE_HASH_HEADER), headerCloseParam);
}

/* 0x810001EA */
static void onBackButton(int32_t type, Handler *handler, Event *event, void *userData)
{
	(void)type;
	(void)handler;
	(void)event;
	(void)userData;

	gamedataReleaseHeaderFocus();
	if (g_furlMgr != NULL) {
		SceSize depth = g_furlMgr->stack.GetCount();
		if (depth > 2) {
			gamedataFurlPop(g_furlMgr);
		} else if (depth == 2) {
			if (g_mode != GAMEDATA_MODE_DEFAULT && g_mode != GAMEDATA_MODE_ADDCONT) {
				gamedataFurlPop(g_furlMgr);
			} else {
				gamedataNotifySystemSettings(true);
				gamedataClosePluginPages();
			}
		} else if (depth == 1) {
			gamedataClosePluginPages();
		}
	}
}

/* 0x81000244 */
static void onFurlPop(FurlStack *stack, void *userData)
{
	(void)userData;
	if (stack != NULL) {
		if (stack->GetCount() == 3) {
			if (g_mode == GAMEDATA_MODE_DEFAULT || g_mode == GAMEDATA_MODE_ADDCONT) {
				gamedataSetOptionButton(false, NULL, NULL);
				gamedataNotifySystemSettings(true);
			}
		}
	}
}

class DefaultCategoryController {
public:
	void ReloadList(void);
};

/* 0x81000272 */
static void onPluginInterfaceEvent(const int32_t *event)
{
	if (*event == EVENT_PLUGIN_NOTIFY) {
		if (g_controller != NULL)
			reinterpret_cast<DefaultCategoryController *>(g_controller)->ReloadList();
		if (g_mode == GAMEDATA_MODE_PLUS_UPLOAD ||
		    g_mode == GAMEDATA_MODE_PLUS_DOWNLOAD ||
		    g_mode == GAMEDATA_MODE_PLUS_AUTO ||
		    g_mode == GAMEDATA_MODE_HOST_IMPORT ||
		    g_mode == GAMEDATA_MODE_HOST_EXPORT ||
		    g_mode == GAMEDATA_MODE_BACKUP_RESTORE) {
			gamedataNotifyExternalEvent();
		}
	}
}

/* 0x810002B8 */
static void pluginSetParam(Plugin::InitParam2 *param)
{
	if (param != NULL)
		param->graphics_flag = 6;
}

/* 0x810002C0 */
static void pluginInit(Plugin *plugin)
{
	g_plugin = plugin;
	g_controller = NULL;
	g_mtpClientModule = NULL;

	job::JobQueue::Option option;
	option.numThreads = 1;
	option.priority = 0x100000FB;
	option.stackSize = 0x5000;
	g_jobQueue = new job::JobQueue("SceGameDataJobQueue", &option);

	bool exist = false;
	g_mode = plugin->GetArg("mode", &exist);
	if (exist) {
		if (g_mode == GAMEDATA_MODE_BACKUP_RESTORE) {
			bool mcExist = false;
			int32_t mcType = plugin->GetArg("mcmgrtype", &mcExist);
			if (mcExist)
				g_mcMgrType = mcType;
		}
	} else {
		g_mode = GAMEDATA_MODE_DEFAULT;
	}

	string rootPath("ux0:");
	filelist::Manager::InitParam flParam(rootPath);
	filelist::Manager::Initialize(flParam);

	plugin->SetInterface(1, &s_pluginInterface);

	if (g_mode == GAMEDATA_MODE_HOST_EXPORT || g_mode == GAMEDATA_MODE_HOST_IMPORT) {
		g_mtpClientModule = new Module("vs0:vsh/common/mtp_client.suprx", NULL, 0, NULL);
		gamedataHostInit();
		gamedataPreloadModeTextures(g_mode);
	} else if (g_mode == GAMEDATA_MODE_BACKUP_RESTORE) {
		gamedataInitBackupRestore();
		gamedataPreloadModeTextures(g_mode);
	} else if (g_mode == GAMEDATA_MODE_PLUS_UPLOAD ||
	           g_mode == GAMEDATA_MODE_PLUS_DOWNLOAD ||
	           g_mode == GAMEDATA_MODE_PLUS_AUTO) {
		gamedataPreloadModeTextures(g_mode);
	}

	gamedataMountWorkDir();
}

/* 0x810004F8 */
static void pluginStart(Plugin *plugin)
{
	g_runningMutex.Lock();
	g_isRunning = true;
	g_runningMutex.Unlock();

	if (g_mode == GAMEDATA_MODE_HOST_EXPORT || g_mode == GAMEDATA_MODE_HOST_IMPORT) {
		Plugin::PageOpenParam openParam;
		openParam.fade = true;
		Scene *page = plugin->PageOpen(IDParam(PAGE_HASH_HOST), openParam);

		Widget *focusRoot = page->FindChild(IDParam(WIDGET_HASH_FOCUS_ROOT), 0);
		if (focusRoot != NULL)
			focusRoot->SetClipChildren(true);

		Widget *bgPlane = page->FindChild(IDParam(WIDGET_HASH_BG_PLANE), 0);
		if (bgPlane != NULL) {
			Plugin::TemplateOpenParam tplParam;
			plugin->TemplateOpen(bgPlane, IDParam(TEMPLATE_HASH_HOST_BG), tplParam);
		}

		gamedataSetupPageBg(page);
		gamedataFurlCreate(plugin, page);
		if (g_furlMgr != NULL)
			gamedataFurlSetCallback(g_furlMgr, onFurlPop, NULL);

		openParam.fade = true;
		openParam.overwrite_draw_priority = 99;
		Scene *headerPage = plugin->PageOpen(IDParam(PAGE_HASH_HEADER), openParam);

		Widget *optBtn = headerPage->FindChild(IDParam(WIDGET_HASH_OPTION_BTN), 0);
		if (optBtn != NULL)
			optBtn->Hide(0.0f, 0.0f);

		Widget *footer = page->FindChild(IDParam(WIDGET_HASH_FOOTER), 0);
		if (footer != NULL)
			gamedataShowHostStatusBar(footer);

		Widget *backBtn = headerPage->FindChild(IDParam(WIDGET_HASH_BACK_BTN), 0);
		if (backBtn != NULL) {
			backBtn->AddEventListener(EVENT_BUTTON_DECIDE,
				new EventCBListener(onBackButton, NULL), false);
		}

		if (g_mode == GAMEDATA_MODE_HOST_EXPORT)
			gamedataStartHostExport();
		else
			gamedataStartHostImport();
	} else if (g_mode == GAMEDATA_MODE_BACKUP_RESTORE) {
		Plugin::PageOpenParam openParam;
		openParam.fade = true;
		Scene *page = plugin->PageOpen(IDParam(PAGE_HASH_HOST), openParam);

		Widget *focusRoot = page->FindChild(IDParam(WIDGET_HASH_FOCUS_ROOT), 0);
		if (focusRoot != NULL)
			focusRoot->SetClipChildren(true);

		Widget *bgPlane = page->FindChild(IDParam(WIDGET_HASH_BG_PLANE), 0);
		if (bgPlane != NULL) {
			Plugin::TemplateOpenParam tplParam;
			if (plugin->TemplateOpen(bgPlane, IDParam(TEMPLATE_HASH_PLUS_BG), tplParam) == 0) {
				Widget *bgImg = page->FindChild(IDParam(WIDGET_HASH_BG_IMAGE), 0);
				if (bgImg != NULL) {
					intrusive_ptr<graph::Surface> tex =
						plugin->GetTexture(IDParam(TEX_HASH_PLUS_UPLOAD));
					bgImg->SetTexture(tex);
				}
			}
		}

		gamedataSetupPageBg(page);
		gamedataFurlCreate(plugin, page);
		if (g_furlMgr != NULL)
			gamedataFurlSetCallback(g_furlMgr, onFurlPop, NULL);

		openParam.fade = true;
		openParam.overwrite_draw_priority = 99;
		Scene *headerPage = plugin->PageOpen(IDParam(PAGE_HASH_HEADER), openParam);

		if (headerPage != NULL) {
			Widget *optBtn = headerPage->FindChild(IDParam(WIDGET_HASH_OPTION_BTN), 0);
			if (optBtn != NULL)
				optBtn->Hide(0.0f, 0.0f);

			CornerButton *backBtn = NULL;
			if (headerPage->FindChild(IDParam(WIDGET_HASH_BACK_BTN), 0) != NULL) {
				Widget *w = headerPage->FindChild(IDParam(WIDGET_HASH_BACK_BTN), 0);
				if (w->IsInherit(CornerButton::TypeName()))
					backBtn = static_cast<CornerButton *>(
						headerPage->FindChild(IDParam(WIDGET_HASH_BACK_BTN), 0));
			}
			if (backBtn != NULL) {
				backBtn->Hide(0.0f, 0.0f);
				backBtn->AddEventListener(EVENT_BUTTON_DECIDE,
					new EventCBListener(onBackButton, NULL), false);
			}
		}

		Widget *footer = page->FindChild(IDParam(WIDGET_HASH_FOOTER), 0);
		if (footer != NULL)
			gamedataShowHostStatusBar(footer);

		gamedataStartBackupRestore(g_mcMgrType);
	} else if (g_mode == GAMEDATA_MODE_PLUS_UPLOAD ||
	           g_mode == GAMEDATA_MODE_PLUS_DOWNLOAD ||
	           g_mode == GAMEDATA_MODE_PLUS_AUTO) {
		plusLoadTelephonyUtil();

		Plugin::PageOpenParam openParam;
		openParam.fade = true;
		Scene *page = plugin->PageOpen(IDParam(PAGE_HASH_HOST), openParam);

		Widget *focusRoot = page->FindChild(IDParam(WIDGET_HASH_FOCUS_ROOT), 0);
		if (focusRoot != NULL)
			focusRoot->SetClipChildren(true);

		Widget *bgPlane = page->FindChild(IDParam(WIDGET_HASH_BG_PLANE), 0);
		if (bgPlane != NULL) {
			Plugin::TemplateOpenParam tplParam;
			if (plugin->TemplateOpen(bgPlane, IDParam(TEMPLATE_HASH_PLUS_BG), tplParam) == 0) {
				Widget *bgImg = page->FindChild(IDParam(WIDGET_HASH_BG_IMAGE), 0);
				if (bgImg != NULL) {
					IDParam texId(g_mode == GAMEDATA_MODE_PLUS_UPLOAD
						? TEX_HASH_PLUS_UPLOAD
						: TEX_HASH_PLUS_DOWNLOAD);
					intrusive_ptr<graph::Surface> tex = plugin->GetTexture(texId);
					bgImg->SetTexture(tex);
				}
			}
		}

		gamedataSetupPageBg(page);
		gamedataFurlCreate(plugin, page);
		if (g_furlMgr != NULL)
			gamedataFurlSetCallback(g_furlMgr, onFurlPop, NULL);

		openParam.fade = true;
		openParam.overwrite_draw_priority = 99;
		Scene *headerPage = plugin->PageOpen(IDParam(PAGE_HASH_HEADER), openParam);

		Widget *optBtn = headerPage->FindChild(IDParam(WIDGET_HASH_OPTION_BTN), 0);
		if (optBtn != NULL) {
			if (g_mode == GAMEDATA_MODE_PLUS_UPLOAD) {
				graph::DrawObj *drawObj = optBtn->GetDrawObj(0);
				if (drawObj != NULL)
					drawObj->SetColor(math::v4(0.0f, 55.0f / 255.0f, 145.0f / 255.0f, 0.95f));
			}
			optBtn->Hide(0.0f, 0.0f);
		}

		Widget *backBtn = headerPage->FindChild(IDParam(WIDGET_HASH_BACK_BTN), 0);
		if (backBtn != NULL) {
			if (g_mode == GAMEDATA_MODE_PLUS_UPLOAD) {
				graph::DrawObj *drawObj = backBtn->GetDrawObj(0);
				if (drawObj != NULL)
					drawObj->SetColor(math::v4(0.0f, 55.0f / 255.0f, 145.0f / 255.0f, 0.95f));
			}
			backBtn->Hide(0.0f, 0.0f);
		}

		Widget *footer = page->FindChild(IDParam(WIDGET_HASH_FOOTER), 0);
		if (footer != NULL)
			gamedataShowHostStatusBar(footer);

		Widget *backBtn2 = headerPage->FindChild(IDParam(WIDGET_HASH_BACK_BTN), 0);
		if (backBtn2 != NULL) {
			backBtn2->AddEventListener(EVENT_BUTTON_DECIDE,
				new EventCBListener(onBackButton, NULL), false);
		}

		if (g_mode == GAMEDATA_MODE_PLUS_UPLOAD)
			gamedataStartPlusUpload();
		else if (g_mode == GAMEDATA_MODE_PLUS_DOWNLOAD)
			gamedataStartPlusDownload();
		else
			gamedataStartPlusAuto();
	} else if (g_mode == GAMEDATA_MODE_DELETE) {
		Plugin::PageOpenParam openParam;
		openParam.fade = true;
		Scene *page = plugin->PageOpen(IDParam(PAGE_HASH_DELETE), openParam);

		gamedataFurlCreate(plugin, page);
		if (g_furlMgr != NULL)
			gamedataFurlSetCallback(g_furlMgr, onFurlPop, NULL);

		openParam.fade = true;
		openParam.overwrite_draw_priority = 99;
		Scene *headerPage = plugin->PageOpen(IDParam(PAGE_HASH_HEADER), openParam);

		Widget *optBtn = headerPage->FindChild(IDParam(WIDGET_HASH_OPTION_BTN), 0);
		if (optBtn != NULL)
			optBtn->Hide(0xFF, NULL, NULL, 0.0f);

		Widget *backBtn = headerPage->FindChild(IDParam(WIDGET_HASH_BACK_BTN), 0);
		if (backBtn != NULL)
			backBtn->Show(0xFF, NULL, NULL, 0.0f);

		Widget *footer = page->FindChild(IDParam(WIDGET_HASH_FOOTER), 0);
		if (footer != NULL)
			gamedataShowHostStatusBar(footer);

		gamedataStartDeleteMode();
	} else {
		Environment *env = Framework::Instance()->GetEnvironmentInstance();
		if (env != NULL) {
			EntryRange range;
			range.m_first = 99;
			range.m_last = 150;
			ScePafWidget_094DF388(env, &range);
		}

		Plugin::PageOpenParam openParam;
		openParam.fade = true;
		Scene *page = plugin->PageOpen(IDParam(PAGE_HASH_DEFAULT), openParam);

		Widget *focusRoot = page->FindChild(IDParam(WIDGET_HASH_FOCUS_ROOT), 0);
		if (focusRoot != NULL)
			focusRoot->SetClipChildren(true);

		gamedataFurlCreate(plugin, page);
		GameDataFurlManager *furlMgr = g_furlMgr;
		if (furlMgr != NULL)
			gamedataFurlSetCallback(furlMgr, onFurlPop, NULL);

		Widget *titleSlot = page->FindChild(IDParam(WIDGET_HASH_TITLE_SLOT), 0);
		if (titleSlot != NULL)
			gamedataFurlSetTitleWidget(furlMgr, titleSlot);

		openParam.fade = true;
		openParam.overwrite_draw_priority = 99;
		Scene *headerPage = plugin->PageOpen(IDParam(PAGE_HASH_HEADER), openParam);

		Widget *optBtn = headerPage->FindChild(IDParam(WIDGET_HASH_OPTION_BTN), 0);
		if (optBtn != NULL)
			optBtn->Hide(0xFF, NULL, NULL, 0.0f);

		Widget *backBtn = headerPage->FindChild(IDParam(WIDGET_HASH_BACK_BTN), 0);
		if (backBtn != NULL) {
			backBtn->AddEventListener(EVENT_BUTTON_DECIDE,
				new EventCBListener(onBackButton, NULL), false);
			bool isMini = false;
			g_plugin->GetArg("isMiniSettingsMode", &isMini);
			if (!isMini) {
				graph::DrawObj *drawObj = backBtn->GetDrawObj(0);
				drawObj->SetColor(math::v4(0.0f, 209.0f / 255.0f, 30.0f / 255.0f, 0.93f));
			}
		}

		if (g_mode == GAMEDATA_MODE_ADDCONT) {
			wstring title(L"Add-On Data (PS Vita)");
			gamedataSetHeaderTitle(title);
			gamedataStartAddcontMode();
		} else {
			wstring title(plugin->GetString(IDParam(MSG_HASH_DEFAULT_TITLE)));
			gamedataSetHeaderTitle(title);
			gamedataStartDefaultMode();
		}
	}
}

/* 0x81001D5A */
static void pluginStop(Plugin *plugin)
{
	g_runningMutex.Lock();
	g_isRunning = false;
	g_runningMutex.Unlock();

	gamedataSetDebugBackButtonCallback(NULL, NULL);

	if (g_jobQueue != NULL)
		g_jobQueue->CancelAllItems();

	if (g_mode == GAMEDATA_MODE_PLUS_UPLOAD ||
	    g_mode == GAMEDATA_MODE_PLUS_DOWNLOAD ||
	    g_mode == GAMEDATA_MODE_PLUS_AUTO) {
		gamedataStopPlusMode();
	} else if (g_mode == GAMEDATA_MODE_HOST_EXPORT ||
	           g_mode == GAMEDATA_MODE_HOST_IMPORT) {
		gamedataStopHostMode();
	} else if (g_mode == GAMEDATA_MODE_BACKUP_RESTORE) {
		gamedataStopBackupRestore();
	}

	if (plugin != NULL)
		plugin->PageCloseAll();

	gamedataFurlDestroy();
}

/* 0x81001DD8 */
static void pluginExit(Plugin *plugin)
{
	(void)plugin;

	if (g_mode == GAMEDATA_MODE_PLUS_UPLOAD ||
	    g_mode == GAMEDATA_MODE_PLUS_DOWNLOAD ||
	    g_mode == GAMEDATA_MODE_PLUS_AUTO) {
		gamedataExitPlusMode();
		plusUnloadTelephonyUtil();
	} else if (g_mode == GAMEDATA_MODE_DELETE) {
		gamedataExitDeleteMode();
	} else if (g_mode == GAMEDATA_MODE_BACKUP_RESTORE) {
		gamedataExitBackupRestore();
	}

	gamedataUmountWorkDir();

	if (g_controller != NULL)
		delete g_controller;

	filelist::Manager::Finalize();

	if (g_jobQueue != NULL) {
		g_jobQueue->WaitEmpty();
		delete g_jobQueue;
		g_jobQueue = NULL;
	}

	if (g_mode == GAMEDATA_MODE_HOST_EXPORT || g_mode == GAMEDATA_MODE_HOST_IMPORT) {
		gamedataExitHostMode();
		if (g_mtpClientModule != NULL)
			delete g_mtpClientModule;
	}
}

/* 0x81001E86 */
static __attribute__((noinline)) void setModuleInterface(Module *module)
{
	module->SetInterface(1, &s_moduleInterface);
}

/* 0x81001E98 */
static void onPageCloseComplete(int32_t type, Handler *handler, Event *event, void *userData)
{
	(void)type;
	(void)handler;
	(void)event;
	(void)userData;

	if (!g_unloading) {
		Plugin::UnloadAsync("gamedata_plugin", NULL, 0);
		g_unloading = true;
	}
}
