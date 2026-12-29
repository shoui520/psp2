/*
 * host_select_plugin.cpp: Lifecycle, interface registration, controller, and
 * job queue for SceContentManager host_select_plugin.
 * 3.650.011-TOOL: 0x8101e9ec..0x8101ed4c, 0x8102e040..0x8102e126
 */
#include "host_select_plugin.h"

#include <plugin.h>
#include <allocator/allocator.h>
#include <system/system.h>
#include <std/string.h>

extern "C" {
int sceRegMgrSrvGetRegion(int key, int *outRegion);
paf::memory::HeapAllocator *GetGlobalHeapAllocator(void);
}

HostSelectController *g_hsController = NULL;
HostSelectContext *g_hsContext = NULL;
HostConnectionInfo *g_hsConnInfo = NULL;
HostRegisteredList *g_hsRegisteredList = NULL;
HostUnregisteredList *g_hsUnregisteredList = NULL;
HostDeleteList *g_hsDeleteList = NULL;
HostSelectedDevice *g_hsSelectedDevice = NULL;

HostSelectedDevice::~HostSelectedDevice()
{
}
MtpClient *g_hsMtpClient = NULL;
paf::memory::HeapAllocator *g_hsHeap = NULL;
paf::graph::SurfacePool *g_hsSurfacePool = NULL;
paf::job::JobQueue *g_hsJobQueue = NULL;
int g_hsTransitionAnim = 1;


/* 0x8101e9ec */
static void host_select_plugin_cancel_entry(void)
{
	HostSelectController::Cancel();
}

/* 0x8101e9f4 */
void host_select_plugin_set_param(paf::Plugin::InitParam2 *param)
{
	(void)param;
}

/* 0x8101ea28 */
HostSelectController::HostSelectController(paf::Plugin *plugin)
	: m_plugin(plugin),
	  m_parentPlugin(NULL),
	  m_mode(-1),
	  m_region(-1),
	  m_stateMachine(NULL),
	  m_mutex("SceHostSelect", 0)
{
	m_parentPlugin = paf::Plugin::Find(plugin->m_caller_name.c_str());

	bool found = false;
	paf::Plugin::Argument modeArg = plugin->GetArg("mode", &found);
	m_mode = found ? static_cast<int>(modeArg) : -1;

	int region = 0;
	int ret = sceRegMgrSrvGetRegion(-1, &region);
	(void)ret;
	if (region <= 0 || region > 13)
		region = -1;
	m_region = region;
}

/* 0x8101ed0a */
HostSelectController::~HostSelectController()
{
}

class HsControllerCallback : public HostSelectCallback {
public:
	typedef void (HostSelectController::*Method)(int, int);

	HsControllerCallback(HostSelectController *controller, Method method)
		: m_controller(controller), m_method(method), m_param(0)
	{
	}

	virtual void Invoke(int result)
	{
		if (m_controller != NULL && m_method != NULL)
			(m_controller->*m_method)(result, m_param);
	}

	HostSelectController *m_controller;
	Method m_method;
	int m_param;
};

/* 0x8101eba2 */
void HostSelectController::OnStateMachineFinished(int result, int)
{
	if (m_stateMachine != NULL) {
		delete static_cast<HostSelectStateMachine *>(m_stateMachine);
		m_stateMachine = NULL;
	}
	m_plugin->Notify(result);
	m_mutex.Unlock();
}

/* 0x8101ebcc */
void HostSelectController::Start()
{
	m_mutex.Lock();
	HostSelectStateMachine *sm = new HostSelectStateMachine();
	m_stateMachine = sm;
	if (sm != NULL) {
		sm->Start(new HsControllerCallback(this, &HostSelectController::OnStateMachineFinished));
	} else {
		m_plugin->Notify(-3);
		m_mutex.Unlock();
	}
}

/* 0x8101ec5a */
void HostSelectController::Cancel()
{
	if (g_hsController == NULL || g_hsController->m_stateMachine == NULL)
		return;
	static_cast<HostSelectStateMachine *>(g_hsController->m_stateMachine)->Cancel();
}

/* 0x8101ead4 */
void host_select_plugin_create(paf::Plugin *plugin)
{
	g_hsController = new HostSelectController(plugin);
	bool found = false;
	paf::Plugin::Argument clientArg = plugin->GetArg("client", &found);
	int clientPtr = found ? static_cast<int>(clientArg) : 0;
	hsJobQueueInit(reinterpret_cast<MtpClient *>(clientPtr));
}

/* 0x8101eb5c */
void host_select_plugin_destroy(void)
{
	if (g_hsController != NULL) {
		g_hsController->m_mutex.Lock();
		g_hsController->m_mutex.Unlock();
	}
	hsJobQueueFini();
	if (g_hsController != NULL) {
		delete g_hsController;
		g_hsController = NULL;
	}
}

/* 0x8101e9f6 */
void host_select_plugin_init(paf::Plugin *plugin)
{
	static void (*s_hsInterface)(void) = host_select_plugin_cancel_entry;
	plugin->SetInterface(1, &s_hsInterface);
	host_select_plugin_create(plugin);
}

static void hsStartController()
{
	if (g_hsController != NULL)
		g_hsController->Start();
}

/* 0x8101ea10 */
void host_select_plugin_start(paf::Plugin *plugin)
{
	(void)plugin;
	hsStartController();
}

/* 0x8101ea18 */
void host_select_plugin_stop(paf::Plugin *plugin)
{
	(void)plugin;
	HostSelectController::Cancel();
}

/* 0x8101ea20 */
void host_select_plugin_exit(paf::Plugin *plugin)
{
	(void)plugin;
	host_select_plugin_destroy();
}

/* 0x8101ec72 */
bool hsIsDefaultMode()
{
	int mode = (g_hsController != NULL) ? g_hsController->m_mode : -1;
	return mode == HS_MODE_DEFAULT;
}

/* 0x8101ec8c */
bool hsIsConnectMode()
{
	int mode = (g_hsController != NULL) ? g_hsController->m_mode : -1;
	return mode == HS_MODE_NET_ONLY || mode == HS_MODE_CONNECT;
}

/* 0x8101ecac */
bool hsIsHostConnectMode()
{
	int mode = (g_hsController != NULL) ? g_hsController->m_mode : -1;
	return mode == HS_MODE_CONNECT;
}

/* 0x8101ecc8 */
bool hsIsJapanRegion()
{
	return (g_hsController != NULL && g_hsController->m_region == 1);
}

/* 0x8101ece0 */
bool hsIsKoreaRegion()
{
	return (g_hsController != NULL && g_hsController->m_region == 13);
}

/* 0x8101ecf8 */
extern "C" int imposeIsDolce(void)
{
	return paf::system::Model::GetType() == paf::system::Model::Type_Dolce;
}

/* 0x81021d40 */
void hsSetTransitionAnim(int anim)
{
	g_hsTransitionAnim = anim;
}

/* 0x8102bbd2 */
const wchar_t *hsGetString(const paf::IDParam &id)
{
	paf::Plugin *plugin = (g_hsController != NULL) ? g_hsController->m_plugin : NULL;
	const wchar_t *str = plugin->GetString(id);
	if (str == NULL && g_hsController != NULL && g_hsController->m_parentPlugin != NULL)
		str = g_hsController->m_parentPlugin->GetString(id);
	return str;
}

/* 0x8102bc0c */
paf::intrusive_ptr<paf::graph::Surface> hsGetTexture(const paf::IDParam &id)
{
	paf::Plugin *plugin = (g_hsController != NULL) ? g_hsController->m_plugin : NULL;
	paf::intrusive_ptr<paf::graph::Surface> tex = plugin->GetTexture(id);
	if (tex.get() == NULL && g_hsController != NULL && g_hsController->m_parentPlugin != NULL)
		tex = g_hsController->m_parentPlugin->GetTexture(id);
	return tex;
}

/* 0x8102bc8e */
paf::ui::Scene *hsPageOpen(const paf::IDParam &id, int priority)
{
	paf::Plugin *plugin = (g_hsController != NULL) ? g_hsController->m_plugin : NULL;
	paf::Plugin::PageOpenParam param;
	param.overwrite_draw_priority = priority;
	return plugin->PageOpen(id, param);
}

/* 0x8102bd10 */
void hsPageClose(const paf::IDParam &id)
{
	paf::Plugin *plugin = (g_hsController != NULL) ? g_hsController->m_plugin : NULL;
	paf::Plugin::PageCloseParam param;
	plugin->PageClose(id, param);
}

/* 0x8102bd64 */
void hsPageCloseAll()
{
	paf::Plugin *plugin = (g_hsController != NULL) ? g_hsController->m_plugin : NULL;
	plugin->PageCloseAll();
}

/* 0x8102bd7c */
int hsTemplateOpen(paf::ui::Widget *parent, const paf::IDParam &id,
		   const paf::Plugin::TemplateOpenParam &param)
{
	paf::Plugin *plugin = (g_hsController != NULL) ? g_hsController->m_plugin : NULL;
	return plugin->TemplateOpen(parent, id, param);
}

/* 0x8102dd44 */
HostSelectJobListener::HostSelectJobListener(HostSelectCallback *callback)
	: m_callback(callback)
{
}

/* 0x8102dd56 */
HostSelectJobListener::~HostSelectJobListener()
{
	if (m_callback != NULL) {
		delete m_callback;
		m_callback = NULL;
	}
}

/* 0x8102de0e */
HostSelectMtpJob::HostSelectMtpJob(paf::job::JobQueue *queue,
				   HostSelectCallback *callback, const char *name)
	: HostSelectJobListener(callback),
	  paf::job::JobItem(name, NULL),
	  m_queue(queue)
{
}

/* 0x8102de48 */
HostSelectMtpJob::~HostSelectMtpJob()
{
}

/* 0x8102e040 */
int hsJobQueueInit(MtpClient *client)
{
	paf::Plugin *plugin = (g_hsController != NULL) ? g_hsController->m_plugin : NULL;
	g_hsHeap = plugin->m_private_heap;
	if (g_hsHeap == NULL)
		g_hsHeap = GetGlobalHeapAllocator();
	plugin = (g_hsController != NULL) ? g_hsController->m_plugin : NULL;
	g_hsSurfacePool = plugin->m_surface_pool;
	g_hsJobQueue = new paf::job::JobQueue("SceHostSelectJobQueue", NULL);
	return hsMtpInit(client);
}

/* 0x8102e0be */
void hsJobQueueFini()
{
	hsMtpTerm();
	if (g_hsJobQueue != NULL) {
		if (g_hsJobQueue->NumItems() != 0) {
			g_hsJobQueue->CancelAllItems();
			g_hsJobQueue->WaitEmpty();
		}
		delete g_hsJobQueue;
		g_hsJobQueue = NULL;
	}
	g_hsSurfacePool = NULL;
	g_hsHeap = NULL;
}

/* 0x8102e126 */
paf::job::JobQueue *hsGetJobQueue()
{
	return g_hsJobQueue;
}
