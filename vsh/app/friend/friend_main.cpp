/*
 * SceFriend (vs0:app/NPXS10006/eboot.bin): application entry point,
 * PAF Framework setup, AppMgr relaunch event handling, and friend_plugin
 * lifecycle orchestration.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <appmgr.h>
#include <np.h>
#include <kernel/sysmodule_ids.h>
#include <common/main_thread_call_list.h>
#include <common/shared_ptr.h>
#include <framework.h>
#include <plugin.h>
#include <std/new>
#include <std/string>
#include <std/string.h>
#include "app_common_net.h"
#include "friend_internal.h"

extern "C" {
int sceSysmoduleLoadModule(uint16_t id);
int sceSysmoduleUnloadModule(uint16_t id);
int sceAppMgrGetAppParam(char *param);

const char sceProcessName[] = "SceFriend";
const char sceUserMainThreadName[] = "SceFriend";
const int sceUserMainThreadPriority = 0x100000F3;
}

using namespace paf;

// The startup object is only default-constructed and destroyed in this app.
class FriendMainResource;

#define FRIEND_PLUGIN_NAME       "friend_plugin"
#define FRIEND_PLUGIN_RCO        "vs0:app/NPXS10006/friend_plugin.rco"
#define FRIEND_CALLER_NAME       "__main__"
#define FRIEND_SURFACE_POOL_SIZE 0x600000
#define FRIEND_SSL_MEM_SIZE      0x4B000
#define FRIEND_HTTP_MEM_SIZE     0x1E000
#define FRIEND_APP_PARAM_SIZE    0x400
#define FRIEND_APP_EVENT_LAUNCH  0x20000004
#define FRIEND_ERR_NOT_READY     ((int32_t)0x80AF0025)

namespace {

class FriendMain {
public:
	FriendMain();
	virtual ~FriendMain();

	void LoadPlugin();
	void PollEvents();
	void ParseParam(const string &param, const char *key, string &out);
	void ApplyPendingLaunch();

	int32_t m_mode;
	string m_jid;
	bool m_pendingNotify;
	bool m_pluginLoaded;
};

static void InitMainResources() {}
static void TermMainResources() {}
static void OnPluginRestart() {}

static FriendMain *s_main = NULL;
static common::SharedPtr<FriendMainResource> s_mainResource;

static void OnMainThreadCall(void *userdata);
static void OnPluginLoaded(Plugin *plugin);
static void OnPluginUnload(void *userdata);
static void OnPluginNotify(int32_t status, void *userdata);

FriendMain::FriendMain()
	: m_mode(kFriendLaunchModeDefault),
	  m_jid(),
	  m_pendingNotify(false),
	  m_pluginLoaded(false)
{
	AppCommonNetInitParam net;
	sce_paf_memset(&net, 0, sizeof(net));
	net.httpMemSize = FRIEND_HTTP_MEM_SIZE;
	net.sslMemSize = FRIEND_SSL_MEM_SIZE;
	appCommonNetSetParam(&net);
	appCommonNpInit();
	sceSysmoduleLoadModule(SCE_SYSMODULE_NP_UTILITY);

	Framework::InitParam param;
	param.surface_pool_size = FRIEND_SURFACE_POOL_SIZE;
	param.mode = Framework::Mode_Application;
	Framework *framework = new Framework(param);
	common::MainThreadCallList::Register(OnMainThreadCall, this);
	InitMainResources();
	framework->LoadCommonResourceAsync(NULL);
}

FriendMain::~FriendMain()
{
	TermMainResources();
	common::MainThreadCallList::Unregister(OnMainThreadCall, this);
	if (Framework::Instance() != NULL)
		delete Framework::Instance();
	sceSysmoduleUnloadModule(SCE_SYSMODULE_NP_UTILITY);
	appCommonNpTerm();
}

void FriendMain::LoadPlugin()
{
	Plugin::InitParam init;
	init.name.assign(FRIEND_PLUGIN_NAME);
	init.resource_file.assign(FRIEND_PLUGIN_RCO);
	init.caller_name.assign(FRIEND_CALLER_NAME);
	init.set_param_func = FriendPluginSetParam;
	init.init_func = FriendPluginInit;
	init.start_func = FriendPluginStart;
	init.stop_func = FriendPluginStop;
	init.exit_func = FriendPluginExit;
	init.notify_callback = OnPluginNotify;
	init.unload_callback = OnPluginUnload;
	init.param = this;

	Plugin::Argument modeArg(m_mode);
	init.arguments[string("mode")] = modeArg;
	if (m_mode == kFriendLaunchModeProfile) {
		Plugin::Argument jidArg(m_jid.c_str());
		init.arguments[string("jid")] = jidArg;
	}

	m_mode = kFriendLaunchModeDefault;
	m_jid.assign(NULL, 0);
	m_pendingNotify = false;
	m_pluginLoaded = true;
	Plugin::LoadAsync(init, OnPluginLoaded, 0);
}

void FriendMain::ParseParam(const string &param, const char *key, string &out)
{
	size_t keyPos = param.find(key);
	if (keyPos == string::npos)
		return;
	size_t eqPos = param.find("=", keyPos);
	if (eqPos == string::npos)
		return;
	size_t valStart = eqPos + 1;
	size_t ampPos = param.find("&", valStart);
	if (ampPos == string::npos)
		out = param.substr(valStart, string::npos);
	else
		out = param.substr(valStart, ampPos - valStart);
}

void FriendMain::ApplyPendingLaunch()
{
	Plugin *plugin = Plugin::Find(FRIEND_PLUGIN_NAME);
	if (plugin == NULL)
		return;
	FriendPluginInterface *iface =
		static_cast<FriendPluginInterface *>(plugin->GetInterface(1));
	if (iface == NULL)
		return;
	iface->setMode(m_mode, m_jid.c_str());
	m_mode = kFriendLaunchModeDefault;
	m_jid.assign(NULL, 0);
	m_pendingNotify = false;
}

void FriendMain::PollEvents()
{
	int count = 0;
	if (sceAppMgrReceiveEventNum(&count) < 0)
		return;

	bool launched = false;
	for (int i = 0; i < count; ++i) {
		SceAppMgrAppEvent event;
		if (sceAppMgrReceiveEvent(&event) < 0)
			break;
		if (event.eventId == FRIEND_APP_EVENT_LAUNCH)
			launched = true;
	}
	if (!launched)
		return;

	string mode;
	string jid;
	char param[FRIEND_APP_PARAM_SIZE];
	while (sceAppMgrGetAppParam(param) >= 0) {
		string raw(param);
		string parsedMode;
		string parsedJid;
		ParseParam(string(param), "mode", parsedMode);
		ParseParam(string(param), "jid", parsedJid);
		if (parsedMode.size() == 0)
			break;
		mode = parsedMode;
		jid = parsedJid;
	}

	if (mode == string("friend_req")) {
		m_mode = kFriendLaunchModeFriendReq;
		m_jid.assign(NULL, 0);
	} else if (mode == string("profile")) {
		m_mode = kFriendLaunchModeProfile;
		m_jid = jid;
	} else {
		m_mode = kFriendLaunchModeDefault;
		m_jid.assign(NULL, 0);
	}

	if (m_pluginLoaded) {
		int32_t err = 0;
		Plugin *plugin = Plugin::Find(FRIEND_PLUGIN_NAME);
		if (plugin != NULL) {
			FriendPluginInterface *iface =
				static_cast<FriendPluginInterface *>(plugin->GetInterface(1));
			if (iface != NULL) {
				iface->setMode(m_mode, m_jid.c_str());
				m_mode = kFriendLaunchModeDefault;
				m_jid.assign(NULL, 0);
				m_pendingNotify = false;
			} else {
				err = FRIEND_ERR_NOT_READY;
			}
		} else {
			err = FRIEND_ERR_NOT_READY;
		}
		if (err < 0)
			m_pendingNotify = true;
	} else {
		LoadPlugin();
	}
}

static void OnMainThreadCall(void *userdata)
{
	(void)userdata;
	sceNpCheckCallback();
	if (s_main != NULL)
		s_main->PollEvents();
}

static void OnPluginLoaded(Plugin *plugin)
{
	FriendMain *self = static_cast<FriendMain *>(plugin->m_param);
	if (self->m_pendingNotify)
		self->ApplyPendingLaunch();
}

static void OnPluginUnload(void *userdata)
{
	(void)userdata;
	Plugin::UnloadAsync(FRIEND_PLUGIN_NAME, NULL, 0);
}

static void OnPluginNotify(int32_t status, void *userdata)
{
	(void)status;
	FriendMain *self = static_cast<FriendMain *>(userdata);
	OnPluginRestart();
	self->LoadPlugin();
}

static void FriendMainInit()
{
	if (s_main == NULL)
		s_main = new FriendMain();
}

static void FriendMainRun()
{
	if (s_main != NULL && Framework::Instance() != NULL)
		Framework::Instance()->Run();
}

static void FriendMainTerm()
{
	if (s_main != NULL) {
		delete s_main;
		s_main = NULL;
	}
}

} // namespace

int main(void)
{
	FriendMainInit();
	FriendMainRun();
	FriendMainTerm();
	return 0;
}
