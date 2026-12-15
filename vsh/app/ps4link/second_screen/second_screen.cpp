#include "second_screen.h"
#include <std/new>
#include <std/string.h>
#include <kernel/modulemgr.h>
#include <kernel/sysmodule.h>
#include <common/main_thread_call_list.h>
#include <module/module.h>
#include <plugin.h>
#include <graphics/graphmem/graphmem.h>
#include <graphics/surface/surface_pool.h>

using paf::Plugin;
using paf::graph::SurfacePool;

extern "C" {
void SceWebUIPlugin_93C92A4A(Plugin::InitParam2 *param);
void SceWebUIPlugin_07F112B1(Plugin *plugin);
void SceWebUIPlugin_9CD848A2(Plugin *plugin);
void SceWebUIPlugin_D480614B(Plugin *plugin);
void SceWebUIPlugin_12EDFFFD(Plugin *plugin);
}

SecondScreen *g_secondScreen;

SecondScreen::SecondScreen()
	: m_state(Idle), m_companionModule(0), m_eventManager(NULL),
	  m_abortRequested(false)
{
	m_peer.address[0] = 0;
	m_peer.address[1] = 0;
	m_peer.address[2] = 0;
	m_peer.address[3] = 0;
	m_peer.port = 0;
	m_peer.reserved = 0;
}

void SecondScreen::LoadPlugin()
{
	sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_INI_FILE_PROCESSOR);

	paf::Module *webModule = new paf::Module("vs0:sys/external/web_ui_plugin.suprx", NULL, 0, NULL);

	Plugin::InitParam webParam;
	webParam.name = "web_ui_plugin";
	webParam.resource_file = "vs0:data/external/cdlg/web_ui_plugin.rco";
	webParam.private_heap_size = 0;
	webParam.caller_name = "__main__";
	webParam.draw_priority = 160;
	webParam.set_param_func = SceWebUIPlugin_93C92A4A;
	webParam.init_func = SceWebUIPlugin_07F112B1;
	webParam.start_func = SceWebUIPlugin_9CD848A2;
	webParam.stop_func = SceWebUIPlugin_D480614B;
	webParam.exit_func = SceWebUIPlugin_12EDFFFD;
	webParam.unload_callback = SecondScreen::OnWebUIUnload;
	webParam.param = webModule;
	Plugin::LoadAsync(webParam, NULL, Plugin::LoadUnloadOption_DontLockInputDevice);

	SurfacePool *pool = m_surfacePool.Initialize();

	Plugin::InitParam ssParam;
	ssParam.name = "second_screen";
	ssParam.resource_file = "vs0:app/NPXS10013/second_screen.rco";
	ssParam.caller_name = "__main__";
	ssParam.init_func = SecondScreen::OnInit;
	ssParam.start_func = SecondScreen::OnStart;
	ssParam.surface_pool = pool;
	ssParam.stop_func = SecondScreen::OnStop;
	ssParam.exit_func = SecondScreen::OnExit;
	ssParam.unload_callback = SecondScreen::OnUnload;
	ssParam.param = this;
	Plugin::LoadAsync(ssParam, NULL, Plugin::LoadUnloadOption_Default);
}

int SecondScreen::Initialize()
{
	m_state = Initializing;
	if (g_eventManager == NULL)
		g_eventManager = new SecondScreenEventManager();
	m_eventManager = g_eventManager;

	if (g_pluginManager == NULL)
		g_pluginManager = new SecondScreenPluginManager(NULL);

	if (g_pageManager == NULL)
		g_pageManager = new SecondScreenPageManager(NULL);

	if (m_companionModule <= 0) {
		int status;
		m_companionModule = sceKernelLoadStartModule(
			"vs0:sys/external/libSceCompanionUtil.suprx",
			0, NULL, 0, NULL, &status);
	}

	paf::common::MainThreadCallList::Register(SecondScreen::OnMainThreadCall, NULL);
	return 0;
}

void SecondScreen::SetAddress(const unsigned char *address, unsigned short port)
{
	if (address != NULL) {
		sce_paf_memcpy(m_peer.address, address, sizeof(m_peer.address));
		m_peer.port = port;
	} else {
		sce_paf_memset(m_peer.address, 0, sizeof(m_peer.address));
		m_peer.port = 0;
	}
}

int SecondScreen::Create(const unsigned char *address, unsigned short port)
{
	if ((address == NULL && port != 0) || (address != NULL && port == 0))
		return -1;

	if (g_secondScreen == NULL)
		g_secondScreen = new SecondScreen();

	g_secondScreen->SetAddress(address, port);
	g_secondScreen->Initialize();
	g_secondScreen->LoadPlugin();
	return 0;
}

extern "C" int sceSecondScreenInit(void)
{
	return SecondScreen::Create(NULL, 0);
}

extern "C" int sceSecondScreenGetStatus(void)
{
	if (g_secondScreen == NULL)
		return 0;
	switch (g_secondScreen->m_state) {
	case SecondScreen::Idle:
	case SecondScreen::Initializing:
	case SecondScreen::Loading:
	case SecondScreen::Active:
	case SecondScreen::Closing:
	case SecondScreen::Unloading:
		return 1;
	case SecondScreen::Finished:
		return 2;
	default:
		return 1;
	}
}

extern "C" int sceSecondScreenTerm(void)
{
	if (g_secondScreen == NULL)
		return -1;
	delete g_secondScreen;
	g_secondScreen = NULL;
	return 0;
}

void SecondScreen::OpenTopPage(Plugin *plugin)
{
	m_state = Active;
	Plugin::PageOpenParam openParam;
	openParam.overwrite_draw_priority = 120;
	paf::IDParam pageId("", 0x0F245D14u);
	g_pageManager->OpenPage(plugin, pageId, openParam);
}

__attribute__((noinline))
void SecondScreen::Update()
{
	switch (m_state) {
	case Idle:
	case Initializing:
	case Loading:
	case Active:
	case Unloading:
	case Finished:
		break;
	case Closing: {
		Plugin *plugin = Plugin::Find("second_screen");
		if (plugin != NULL) {
			plugin->PageCloseAll();
			Plugin::UnloadAsync(plugin, NULL, Plugin::LoadUnloadOption_Default);
			m_state = Unloading;
		}
		break;
	}
	}
	g_pageManager->Update();
}

void SecondScreen::OnMainThreadCall(void *)
{
	if (g_secondScreen != NULL)
		g_secondScreen->Update();
}

SurfacePool *SecondScreen::GetSurfacePool() const
{
	return m_surfacePool.GetSurfacePool();
}

SecondScreen::~SecondScreen()
{
	if (m_companionModule > 0) {
		int status;
		sceKernelStopUnloadModule(m_companionModule, 0, NULL, 0, NULL, &status);
		m_companionModule = 0;
	}
	paf::common::MainThreadCallList::Unregister(SecondScreen::OnMainThreadCall, NULL);
	if (g_eventManager != NULL) {
		delete g_eventManager;
		g_eventManager = NULL;
	}
	if (g_pageManager != NULL) {
		delete g_pageManager;
		g_pageManager = NULL;
	}
	if (g_pluginManager != NULL) {
		g_pluginManager->Terminate();
		if (g_pluginManager != NULL)
			delete g_pluginManager;
		g_pluginManager = NULL;
	}
}

bool SecondScreen::IsAbortRequested() const
{
	return m_abortRequested;
}

__attribute__((noinline))
SecondScreenSurfacePool::SecondScreenSurfacePool()
{
	m_pool = NULL;
	m_memory = NULL;
}

__attribute__((noinline))
SecondScreenSurfacePool::~SecondScreenSurfacePool()
{
}

__attribute__((noinline))
SurfacePool *SecondScreenSurfacePool::Initialize()
{
	const int poolSize = 3 * 1024 * 1024;

	m_memory = paf::GraphMem::AllocOSMemory(paf::GraphMem::DeviceType_SystemMemory,
					       poolSize, "SceSecondScreenSurfacePoolMemory", NULL);
	if (m_memory == NULL)
		return NULL;

	paf::memory::HeapAllocator::Option option;
	option.entry_max = 0;
	option.warning_size = 0;
	option.disable_dbgprint = false;
	option.disable_assert_on_alloc_failure = true;
	option.memblk_type = paf::memory::AllocationBlockType_User;
	option.alignment = 1024 * 1024;
	m_pool = new SurfacePool(m_memory, poolSize, "SceSecondScreenSurfacePool", &option);
	if (m_pool == NULL)
		return NULL;
	return m_pool;
}

void SecondScreenSurfacePool::Terminate()
{
	delete m_pool;
	m_pool = NULL;
	paf::GraphMem::FreeOSMemory(paf::GraphMem::DeviceType_SystemMemory, m_memory);
	m_memory = NULL;
}

__attribute__((noinline))
SurfacePool *SecondScreenSurfacePool::GetSurfacePool() const
{
	return m_pool;
}
