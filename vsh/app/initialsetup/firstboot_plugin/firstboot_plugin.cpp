/*
 * SceFirstBoot: the first-boot plugin's PAF callbacks, its parts' event handling, and the
 * asynchronous loads of initialsetup_plugin and avplayer_plugin.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <rtc.h>
#include <screenshot.h>
#include <shell_svc/shell_util.h>
#include <std/new>
#include <std/string.h>
#include <plugin.h>
#include <widget/core/handler.h>
#include <widget/w_scene.h>
#include "../initialsetup_main/initialsetup_main.h"
#include "../initialsetup_plugin/initialsetup_plugin.h"
#include "firstboot_internal.h"

using namespace paf;

extern "C" {
int SceNetCtl_719DD1DA(void);
int SceNetCtl_85C9CC02(void);
}

#ifndef SCE_SHELL_UTIL_LOCK_TYPE_PS_BTN
#define SCE_SHELL_UTIL_LOCK_TYPE_PS_BTN		0x00000001U
#endif
#ifndef SCE_SHELL_UTIL_LOCK_TYPE_QUICK_MENU
#define SCE_SHELL_UTIL_LOCK_TYPE_QUICK_MENU	0x00000002U
#endif

class FirstBootPluginLoader {
public:
	explicit FirstBootPluginLoader(int32_t mode);
	~FirstBootPluginLoader();
	void Load();
	void NotifyPlugin();

	FirstBootCallback m_callback;
	void *m_userdata;
	int32_t m_mode;
};

class FirstBootAVPlayer {
public:
	FirstBootAVPlayer();
	~FirstBootAVPlayer();
	void Load();
	void Register();
	void Unload();

	FirstBootCallback m_callback;
	void *m_userdata;
};

namespace {

int32_t s_mode = 1;
FirstBootPageTransition *s_pageTransition = NULL;
FirstBootPluginLoader *s_pluginLoader = NULL;
SceFirstBootBgm *s_bgm = NULL;
FirstBootAVPlayer *s_avPlayer = NULL;
FirstBootWave *s_wave = NULL;
SceFirstBootController *s_controller = NULL;
FirstBootSystemLanguage *s_systemLanguage = NULL;
FirstBootDisplayArea *s_displayArea = NULL;
FirstBootBackground *s_background = NULL;

ui::Scene *openFirstBootPage();
void closeFirstBootPageLater();
void onFirstBootPageTimeout(int32_t type, ui::Handler *handler, ui::Event *event, void *userdata);
void onFirstBootEventVita(int32_t event, void *userdata);
void onFirstBootEventTv(int32_t event, void *userdata);
void onFirstBootEventRtcUnset(int32_t event, void *userdata);
void onPluginInterfaceNotify(void *data);
void onInitialSetupPluginLoaded(Plugin *plugin);
void onAvPlayerEvent(int32_t event, void *data);

} /* namespace */

void firstboot_plugin_set_param(Plugin::InitParam2 *param)
{
	(void)param;
}

void firstboot_plugin_init(Plugin *plugin)
{
	(void)plugin;
	SceRtcTick tick;
	int32_t ret = sceRtcGetCurrentTick(&tick);

	if ((getInitializeFlag() & 1) != 0) {
		s_mode = (ret == SCE_RTC_ERROR_NOT_INITIALIZED) ? 2 : 0;
	} else {
		s_mode = 1;
		s_bgm = new SceFirstBootBgm();
		if (isDolceModel()) {
			s_controller = new SceFirstBootController();
			s_systemLanguage = new FirstBootSystemLanguage();
			s_displayArea = new FirstBootDisplayArea();
		} else {
			s_pageTransition = new FirstBootPageTransition();
			s_avPlayer = new FirstBootAVPlayer();
		}
	}
	s_pluginLoader = new FirstBootPluginLoader(s_mode);
	s_wave = new FirstBootWave();
	s_background = new FirstBootBackground();
}

namespace {

ui::Scene *openFirstBootPage()
{
	Plugin::PageOpenParam param;
	param.option = Plugin::PageOption_Create;
	Plugin *plugin = Plugin::Find("firstboot_plugin");
	return plugin->PageOpen(IDParam("FirstBootPage"), param);
}

void closeFirstBootPageLater()
{
	Plugin *plugin = Plugin::Find("firstboot_plugin");
	ui::Scene *page = plugin->PageRoot(IDParam("FirstBootPage"));
	page->SetTimeoutEvent(0, 100.0f, onFirstBootPageTimeout);
}

} /* namespace */

void firstboot_plugin_start(Plugin *plugin)
{
	(void)plugin;
	sceScreenShotDisable();
	SceNetCtl_719DD1DA();
	sceShellUtilLock(SCE_SHELL_UTIL_LOCK_TYPE_PS_BTN | SCE_SHELL_UTIL_LOCK_TYPE_QUICK_MENU);

	if (s_mode == 1) {
		if (!isDolceModel()) {
			ui::Scene *scene = openFirstBootPage();
			FirstBootBackground *background = s_background;
			background->m_callback = onFirstBootEventVita;
			background->m_userdata = NULL;
			background->Create(scene);
			FirstBootPageTransition *transition = s_pageTransition;
			transition->m_callback = onFirstBootEventVita;
			transition->m_userdata = NULL;
			transition->SetScene(scene);
			FirstBootPluginLoader *loader = s_pluginLoader;
			loader->m_callback = onFirstBootEventVita;
			loader->m_userdata = NULL;
			loader->Load();
			FirstBootAVPlayer *avPlayer = s_avPlayer;
			avPlayer->m_callback = onFirstBootEventVita;
			avPlayer->m_userdata = NULL;
			avPlayer->Load();
			SceFirstBootBgm *bgm = s_bgm;
			bgm->m_callback = NULL;
			bgm->m_userdata = NULL;
			s_background->SetAlpha(0.0f);
			s_wave->Init();
		} else {
			ui::Scene *scene = openFirstBootPage();
			FirstBootBackground *background = s_background;
			background->m_callback = onFirstBootEventTv;
			background->m_userdata = NULL;
			background->Create(scene);
			SceFirstBootController *controller = s_controller;
			controller->m_callback = onFirstBootEventTv;
			controller->m_userdata = NULL;
			FirstBootSystemLanguage *systemLanguage = s_systemLanguage;
			systemLanguage->m_callback = onFirstBootEventTv;
			systemLanguage->m_userdata = NULL;
			FirstBootDisplayArea *displayArea = s_displayArea;
			displayArea->m_callback = onFirstBootEventTv;
			displayArea->m_userdata = NULL;
			displayArea->Create();
			FirstBootPluginLoader *loader = s_pluginLoader;
			loader->m_callback = onFirstBootEventTv;
			loader->m_userdata = NULL;
			loader->Load();
			SceFirstBootBgm *bgm = s_bgm;
			bgm->m_callback = NULL;
			bgm->m_userdata = NULL;
			s_background->SetAlpha(1.0f);
			s_wave->Init();
		}
	} else if (s_mode == 0) {
		openFirstBootPage();
		SceShellUtil_9B0EE918();
		closeFirstBootPageLater();
	} else if (s_mode == 2) {
		ui::Scene *scene = openFirstBootPage();
		FirstBootBackground *background = s_background;
		background->m_callback = onFirstBootEventRtcUnset;
		background->m_userdata = NULL;
		background->Create(scene);
		FirstBootPluginLoader *loader = s_pluginLoader;
		loader->m_callback = onFirstBootEventRtcUnset;
		loader->m_userdata = NULL;
		loader->Load();
		s_background->SetAlpha(1.0f);
		s_wave->Init();
	} else {
		sce_paf_printf_dummy();
	}
}

void firstboot_plugin_stop(Plugin *plugin)
{
	(void)plugin;
	sceScreenShotEnable();
	SceNetCtl_85C9CC02();
	sceShellUtilUnlock(SCE_SHELL_UTIL_LOCK_TYPE_PS_BTN | SCE_SHELL_UTIL_LOCK_TYPE_QUICK_MENU);
}

void firstboot_plugin_exit(Plugin *plugin)
{
	(void)plugin;
	delete s_pageTransition;
	s_pageTransition = NULL;
	delete s_pluginLoader;
	s_pluginLoader = NULL;
	delete s_bgm;
	s_bgm = NULL;
	delete s_avPlayer;
	s_avPlayer = NULL;
	delete s_controller;
	s_controller = NULL;
	delete s_systemLanguage;
	s_systemLanguage = NULL;
	delete s_displayArea;
	s_displayArea = NULL;
	delete s_wave;
	s_wave = NULL;
	delete s_background;
	s_background = NULL;
}

namespace {

void onFirstBootPageTimeout(int32_t type, ui::Handler *handler, ui::Event *event, void *userdata)
{
	(void)type;
	(void)handler;
	(void)event;
	(void)userdata;
	Plugin::UnloadAsync("firstboot_plugin", NULL, 0);
}

void onFirstBootEventVita(int32_t event, void *userdata)
{
	(void)userdata;
	switch (event) {
	case 100:
		s_avPlayer->Unload();
		s_wave->Term();
		closeFirstBootPageLater();
		break;
	case 52:
		s_background->Show(100, 1.0f, 0.0f, 100.0f, 900.0f);
		break;
	case 32:
		s_bgm->Stop();
		s_avPlayer->Register();
		break;
	case 31:
		s_pageTransition->Run();
		break;
	case 22:
		s_pluginLoader->NotifyPlugin();
		s_bgm->Play();
		break;
	default:
		break;
	}
}

void onFirstBootEventTv(int32_t event, void *userdata)
{
	(void)userdata;
	switch (event) {
	case 31:
		s_controller->Start();
		break;
	case 81:
	case 86:
		s_background->Restore(101, 200.0f);
		break;
	case 101:
		s_systemLanguage->OpenPage();
		break;
	case 91:
		s_background->Restore(102, 200.0f);
		break;
	case 102:
		s_displayArea->Show();
		break;
	case 87:
		s_background->Restore(103, 500.0f);
		break;
	case 103:
		s_pluginLoader->NotifyPlugin();
		s_background->Show(-1, 0.0f, 0.0f, 500.0f, 0.0f);
		s_bgm->Play();
		break;
	case 32:
		SceShellUtil_9B0EE918();
		s_bgm->Stop();
		s_background->Show(100, 1.0f, 200.0f, 750.0f, 1550.0f);
		break;
	case 100:
		s_wave->Term();
		closeFirstBootPageLater();
		break;
	default:
		break;
	}
}

void onFirstBootEventRtcUnset(int32_t event, void *userdata)
{
	(void)userdata;
	switch (event) {
	case 31:
		s_pluginLoader->NotifyPlugin();
		s_background->Show(-1, 0.0f, 0.0f, 500.0f, 0.0f);
		break;
	case 32:
		SceShellUtil_9B0EE918();
		s_background->Show(100, 1.0f, 0.0f, 400.0f, 500.0f);
		break;
	case 100:
		s_wave->Term();
		closeFirstBootPageLater();
		break;
	default:
		break;
	}
}

} /* namespace */

FirstBootPluginLoader::FirstBootPluginLoader(int32_t mode)
	: m_callback(NULL), m_userdata(NULL), m_mode(mode)
{
}

FirstBootPluginLoader::~FirstBootPluginLoader()
{
}

void FirstBootPluginLoader::Load()
{
	Plugin::InitParam param;
	param.name = "initialsetup_plugin";
	param.resource_file = "vs0:vsh/initialsetup/initialsetup_plugin.rco";
	param.caller_name = "__main__";
	param.set_param_func = initialsetup_plugin_set_param;
	param.init_func = initialsetup_plugin_init;
	param.start_func = initialsetup_plugin_start;
	param.stop_func = initialsetup_plugin_stop;
	param.exit_func = initialsetup_plugin_exit;
	param.arguments["mode"] = Plugin::Argument(m_mode);
	param.param = this;
	Plugin::LoadAsync(param, onInitialSetupPluginLoaded, 0);
}

void FirstBootPluginLoader::NotifyPlugin()
{
	Plugin *plugin = Plugin::Find("initialsetup_plugin");
	if (plugin != NULL) {
		InitialSetupPluginInterface *iface =
			static_cast<InitialSetupPluginInterface *>(plugin->GetInterface(1));
		if (iface != NULL) {
			iface->setCallback(onPluginInterfaceNotify, this);
			return;
		}
	}
	sce_paf_printf_dummy();
}

namespace {

void onPluginInterfaceNotify(void *data)
{
	FirstBootPluginLoader *loader = static_cast<FirstBootPluginLoader *>(data);
	if (loader->m_callback != NULL)
		loader->m_callback(32, loader->m_userdata);
}

void onInitialSetupPluginLoaded(Plugin *plugin)
{
	FirstBootPluginLoader *loader = static_cast<FirstBootPluginLoader *>(plugin->m_param);
	if (loader->m_callback != NULL)
		loader->m_callback(31, loader->m_userdata);
}

} /* namespace */

FirstBootAVPlayer::FirstBootAVPlayer()
	: m_callback(NULL), m_userdata(NULL)
{
}

FirstBootAVPlayer::~FirstBootAVPlayer()
{
}

void FirstBootAVPlayer::Load()
{
	Plugin::InitParam param;
	param.name = "avplayer_plugin";
	param.resource_file = "";
	param.caller_name = "__main__";
	param.set_param_func = avplayer_plugin_set_param;
	param.init_func = avplayer_plugin_init;
	param.start_func = avplayer_plugin_start;
	param.stop_func = avplayer_plugin_stop;
	param.exit_func = avplayer_plugin_exit;
	param.arguments["movie"] = Plugin::Argument(0);
	Plugin::LoadAsync(param, NULL, 0);
}

namespace {

struct AVPlayerPluginInterface {
	void (*start)(void (*callback)(int32_t event, void *data), void *data);
};

} /* namespace */

void FirstBootAVPlayer::Register()
{
	Plugin *plugin = Plugin::Find("avplayer_plugin");
	AVPlayerPluginInterface *iface =
		static_cast<AVPlayerPluginInterface *>(plugin->GetInterface(1));
	iface->start(onAvPlayerEvent, this);
}

void FirstBootAVPlayer::Unload()
{
	Plugin::UnloadAsync("avplayer_plugin", NULL, 0);
}

namespace {

void onAvPlayerEvent(int32_t event, void *data)
{
	FirstBootAVPlayer *player = static_cast<FirstBootAVPlayer *>(data);
	switch (event) {
	case 0:
		if (player->m_callback != NULL)
			player->m_callback(51, player->m_userdata);
		break;
	case 1:
		if (player->m_callback != NULL)
			player->m_callback(52, player->m_userdata);
		break;
	default:
		break;
	}
}

} /* namespace */
