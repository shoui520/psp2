/*
 * SceFriend (vs0:app/NPXS10006/eboot.bin): friend_plugin lifecycle hooks,
 * FriendApp singleton, and top-level FriendFlow state machine.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <np.h>
#include <np/np_common.h>
#include <std/new>
#include <std/string>
#include <std/string.h>
#include <thread/thread.h>
#include <system/system.h>
#include <plugin.h>
#include "friend_internal.h"
#include "npp2_common.h"

extern "C" SceInt32 SceNpManager_B24FC028(SceInt32 *outVal);

using namespace paf;

namespace {

class FriendFlow;

class FriendFlowState {
public:
	FriendFlowState() : m_task(NULL) {}
	virtual ~FriendFlowState() {}

	virtual void Start(Callback1<int32_t> *callback) = 0;
	virtual FriendFlowState *Next(const int32_t *event) = 0;

	FriendTaskBase *m_task;
};

/* Forward declarations of states */
class FriendInitState;
class FriendSignInState;
class FriendUserNameState;
class FriendProfileSubState;
class FriendProfileState;
class FriendListState;
class FriendReqState;
class FriendSearchState;
class FriendBlockState;
class FriendIdleState;

class FriendIdleState : public FriendFlowState {
public:
	virtual ~FriendIdleState() {}
	virtual void Start(Callback1<int32_t> *callback);
	virtual FriendFlowState *Next(const int32_t *) { return NULL; }
};

class FriendRegGetUsernameJob : public FriendRegBaseTask {
public:
	FriendRegGetUsernameJob(char *outBuf, Callback1<int32_t> *callback)
		: FriendRegBaseTask(callback),
		  m_outBuf(outBuf) {}
	virtual ~FriendRegGetUsernameJob() {}

	virtual int32_t Run()
	{
		sce_paf_memset(m_outBuf, 0, 17);
		return sceRegMgrGetKeyStr("/CONFIG/SYSTEM", "username", m_outBuf, 17, 0);
	}

	char *m_outBuf;
};

class FriendInitTask : public FriendTaskBase {
public:
	FriendInitTask() : FriendTaskBase() {}
	virtual ~FriendInitTask() {}

	void OnUsernameLoaded(int32_t result, void *)
	{
		if (result < 0) {
			FriendShowErrorDialog(
				result,
				new MemberCallback0<FriendInitTask>(
					this, &FriendInitTask::OnErrorClosed));
		} else {
			m_result = 4;
			Cancel();
		}
	}

	void OnSelfNpIdLoaded(int32_t result, void *)
	{
		if (result >= 0)
			m_result = 0;
		else
			m_result = 3;
		Cancel();
	}

	void OnErrorClosed(void *)
	{
		m_result = 4;
		Cancel();
	}

	virtual void Start(Callback1<int32_t> *callback)
	{
		m_watchSignOut = false;
		FriendTaskBase::Start(callback);
		SceInt32 signedIn = 0;
		if (SceNpManager_B24FC028(&signedIn) < 0 || signedIn == 0) {
			Callback1<int32_t> *cb = new MemberCallback1<FriendInitTask, int32_t>(
				this, &FriendInitTask::OnUsernameLoaded);
			FriendLibStartTask(new FriendRegGetUsernameJob(g_pendingOnlineId, cb));
			return;
		}
		SceNpServiceState state = SCE_NP_SERVICE_STATE_SIGNED_OUT;
		if (sceNpGetServiceState(&state) >= 0 && state == SCE_NP_SERVICE_STATE_ONLINE) {
			Callback1<int32_t> *cb = new MemberCallback1<FriendInitTask, int32_t>(
				this, &FriendInitTask::OnSelfNpIdLoaded);
			FriendLibStartTask(new FriendLibGetSelfNpIdTask(
				reinterpret_cast<SceNpId *>(g_pendingOnlineId), cb));
			return;
		}
		FriendOpenNetCheckDialog(new FriendTaskCallback1<FriendInitTask, int32_t>(
			this, reinterpret_cast<void (FriendInitTask::*)(int32_t, void *)>(&FriendInitTask::Finish)));
	}

	virtual void Finish(int32_t result)
	{
		if (result < 0) {
			m_result = 3;
			Cancel();
			return;
		}
		Callback1<int32_t> *cb = new MemberCallback1<FriendInitTask, int32_t>(
			this, &FriendInitTask::OnSelfNpIdLoaded);
		FriendLibStartTask(new FriendLibGetSelfNpIdTask(
			reinterpret_cast<SceNpId *>(g_pendingOnlineId), cb));
	}
};

class FriendIdleTask : public FriendTaskBase {
public:
	FriendIdleTask() : FriendTaskBase() {}
	virtual ~FriendIdleTask() {}
	virtual void OnIdle() {}

	void OnImagesCanceled(void *)
	{
		m_result = 1;
		Cancel();
	}

	virtual void Start(Callback1<int32_t> *callback)
	{
		m_watchSignOut = false;
		FriendTaskBase::Start(callback);
		FriendLibCancelAllImages(new MemberCallback0<FriendIdleTask>(
			this, &FriendIdleTask::OnImagesCanceled));
	}
};

void FriendIdleState::Start(Callback1<int32_t> *callback)
{
	m_task = new FriendIdleTask();
	m_task->Start(callback);
}

class FriendProfileSubState : public FriendFlowState {
public:
	explicit FriendProfileSubState(FriendFlowState *saved)
		: m_saved(saved) {}
	virtual ~FriendProfileSubState() {}
	virtual void Start(Callback1<int32_t> *callback);
	virtual FriendFlowState *Next(const int32_t *event);

	FriendFlowState *m_saved;
};

class FriendProfileState : public FriendFlowState {
public:
	explicit FriendProfileState(FriendFlowState *nextState)
		: m_nextState(nextState) {}
	virtual ~FriendProfileState() {}
	virtual void Start(Callback1<int32_t> *callback);
	virtual FriendFlowState *Next(const int32_t *event);

	FriendFlowState *m_nextState;
};

class FriendListState : public FriendFlowState {
public:
	virtual ~FriendListState() {}
	virtual void Start(Callback1<int32_t> *callback);
	virtual FriendFlowState *Next(const int32_t *event);
};

class FriendReqState : public FriendFlowState {
public:
	virtual ~FriendReqState() {}
	virtual void Start(Callback1<int32_t> *callback);
	virtual FriendFlowState *Next(const int32_t *event);
};

class FriendSearchState : public FriendFlowState {
public:
	virtual ~FriendSearchState() {}
	virtual void Start(Callback1<int32_t> *callback);
	virtual FriendFlowState *Next(const int32_t *event);
};

class FriendBlockState : public FriendFlowState {
public:
	virtual ~FriendBlockState() {}
	virtual void Start(Callback1<int32_t> *callback);
	virtual FriendFlowState *Next(const int32_t *event);
};

class FriendSignInState : public FriendFlowState {
public:
	virtual ~FriendSignInState() {}
	virtual void Start(Callback1<int32_t> *callback);
	virtual FriendFlowState *Next(const int32_t *event);
};

class FriendUserNameState : public FriendFlowState {
public:
	virtual ~FriendUserNameState() {}
	virtual void Start(Callback1<int32_t> *callback);
	virtual FriendFlowState *Next(const int32_t *event);
};

class FriendInitState : public FriendFlowState {
public:
	virtual ~FriendInitState() {}
	virtual void Start(Callback1<int32_t> *callback);
	virtual FriendFlowState *Next(const int32_t *event);
};

void FriendInitState::Start(Callback1<int32_t> *callback)
{
	m_task = new FriendInitTask();
	m_task->Start(callback);
}

FriendFlowState *FriendInitState::Next(const int32_t *event)
{
	if (*event == kFriendEventNone) {
		int32_t mode = FriendGetLaunchMode();
		if (mode == kFriendLaunchModeDefault) {
			FriendListDataCreate();
			FriendMenuSelect(kFriendMenuFriends);
			return new FriendListState();
		}
		if (mode == kFriendLaunchModeFriendReq) {
			FriendReqListDataCreate();
			FriendMenuSelect(kFriendMenuFriendReq);
			return new FriendReqState();
		}
		if (mode == kFriendLaunchModeProfile) {
			FriendProfileTargetCreate();
			FriendListDataCreate();
			FriendProfileTargetSetNpId(FriendGetLaunchNpId());
			FriendMenuSelect(kFriendMenuFriends);
			return new FriendProfileState(new FriendListState());
		}
		return NULL;
	}
	if (*event == kFriendEventSignIn)
		return new FriendSignInState();
	return NULL;
}

void FriendSignInState::Start(Callback1<int32_t> *callback)
{
	m_task = new FriendSignupPage();
	m_task->Start(callback);
}

FriendFlowState *FriendSignInState::Next(const int32_t *event)
{
	if (*event == kFriendEventNone)
		return new FriendInitState();
	if (*event == kFriendEventUserName)
		return new FriendUserNameState();
	return NULL;
}

void FriendUserNameState::Start(Callback1<int32_t> *callback)
{
	m_task = new FriendUserNamePage();
	m_task->Start(callback);
}

FriendFlowState *FriendUserNameState::Next(const int32_t *event)
{
	if (*event == kFriendEventNone || *event == kFriendEventError)
		return new FriendSignInState();
	if (*event == kFriendEventUserName)
		return new FriendInitState();
	return NULL;
}

void FriendProfileSubState::Start(Callback1<int32_t> *callback)
{
	m_task = new FriendSignInPage();
	m_task->Start(callback);
}

FriendFlowState *FriendProfileSubState::Next(const int32_t *event)
{
	FriendFlowState *saved = m_saved;
	m_saved = NULL;
	if (*event == kFriendEventNone)
		return saved;
	if (saved != NULL)
		delete saved;
	return NULL;
}

void FriendProfileState::Start(Callback1<int32_t> *callback)
{
	m_task = FriendCreateProfileTask();
	m_task->Start(callback);
}

FriendFlowState *FriendProfileState::Next(const int32_t *event)
{
	FriendFlowState *next = m_nextState;
	m_nextState = NULL;
	FriendProfileTargetDestroy();
	if (*event == kFriendEventNone)
		return next;
	if (*event == kFriendEventSubFlow)
		return new FriendProfileSubState(next);
	if (next != NULL)
		delete next;
	return NULL;
}

void FriendListState::Start(Callback1<int32_t> *callback)
{
	m_task = new FriendListPage();
	m_task->Start(callback);
}

FriendFlowState *FriendListState::Next(const int32_t *event)
{
	if (*event == kFriendEventNone) {
		FriendProfileTargetCreate();
		FriendProfileTargetSetNpId(FriendListDataGetSelectedNpId());
		return new FriendProfileState(new FriendListState());
	}
	switch (*event) {
	case kFriendEventSearch:
		FriendListDataDestroy();
		FriendSearchListDataCreate();
		return new FriendSearchState();
	case kFriendEventFriendReq:
		FriendListDataDestroy();
		FriendReqListDataCreate();
		return new FriendReqState();
	case kFriendEventBlock:
		FriendListDataDestroy();
		FriendBlockListDataCreate();
		return new FriendBlockState();
	default:
		return NULL;
	}
}

void FriendReqState::Start(Callback1<int32_t> *callback)
{
	m_task = new FriendReqPage();
	m_task->Start(callback);
}

FriendFlowState *FriendReqState::Next(const int32_t *event)
{
	if (*event == kFriendEventNone) {
		FriendProfileTargetCreate();
		FriendProfileTargetSetNpId(FriendReqListDataGetSelectedNpId());
		return new FriendProfileState(new FriendReqState());
	}
	switch (*event) {
	case kFriendEventSearch:
		FriendReqListDataDestroy();
		FriendSearchListDataCreate();
		return new FriendSearchState();
	case kFriendEventFriends:
		FriendReqListDataDestroy();
		FriendListDataCreate();
		return new FriendListState();
	case kFriendEventBlock:
		FriendReqListDataDestroy();
		FriendBlockListDataCreate();
		return new FriendBlockState();
	default:
		return NULL;
	}
}

void FriendSearchState::Start(Callback1<int32_t> *callback)
{
	m_task = new FriendSearchPage();
	m_task->Start(callback);
}

FriendFlowState *FriendSearchState::Next(const int32_t *event)
{
	if (*event == kFriendEventNone) {
		FriendProfileTargetCreate();
		FriendProfileTargetSetNpId(FriendSearchListDataGetSelectedNpId());
		return new FriendProfileState(new FriendSearchState());
	}
	switch (*event) {
	case kFriendEventFriends:
		FriendSearchListDataDestroy();
		FriendListDataCreate();
		return new FriendListState();
	case kFriendEventFriendReq:
		FriendSearchListDataDestroy();
		FriendReqListDataCreate();
		return new FriendReqState();
	case kFriendEventBlock:
		FriendSearchListDataDestroy();
		FriendBlockListDataCreate();
		return new FriendBlockState();
	default:
		return NULL;
	}
}

void FriendBlockState::Start(Callback1<int32_t> *callback)
{
	m_task = new FriendBlockPage();
	m_task->Start(callback);
}

FriendFlowState *FriendBlockState::Next(const int32_t *event)
{
	if (*event == kFriendEventNone) {
		FriendProfileTargetCreate();
		FriendProfileTargetSetNpId(FriendBlockListDataGetSelectedNpId());
		return new FriendProfileState(new FriendBlockState());
	}
	switch (*event) {
	case kFriendEventSearch:
		FriendBlockListDataDestroy();
		FriendSearchListDataCreate();
		return new FriendSearchState();
	case kFriendEventFriends:
		FriendBlockListDataDestroy();
		FriendListDataCreate();
		return new FriendListState();
	case kFriendEventFriendReq:
		FriendBlockListDataDestroy();
		FriendReqListDataCreate();
		return new FriendReqState();
	default:
		return NULL;
	}
}

class FriendFlow {
public:
	FriendFlow();
	virtual ~FriendFlow();

	void Start(Callback1<int32_t> *callback);
	void Stop();
	void OnStateDone(int32_t event);

	Callback1<int32_t> *m_callback;
	FriendFlowState *m_state;
	int32_t m_exitCode;
};

template <typename T>
class FriendMethodCallback : public Callback1<int32_t> {
public:
	FriendMethodCallback(T *obj, void (T::*fn)(int32_t), void *userdata = NULL)
		: m_obj(obj), m_fn(fn), m_userdata(userdata) {}
	virtual ~FriendMethodCallback() {}
	virtual void Invoke(int32_t arg)
	{
		(m_obj->*m_fn)(arg);
	}

	T *m_obj;
	void (T::*m_fn)(int32_t);
	void *m_userdata;
};

FriendFlow::FriendFlow()
	: m_callback(NULL),
	  m_state(NULL),
	  m_exitCode(0)
{
	FriendAppCtrlInit();
}

FriendFlow::~FriendFlow()
{
	FriendPageCloseAll();
	FriendAppCtrlTerm();
}

void FriendFlow::Start(Callback1<int32_t> *callback)
{
	m_callback = callback;
	FriendListDataEnvInit();
	m_state = new FriendInitState();
	m_state->Start(new FriendMethodCallback<FriendFlow>(this, &FriendFlow::OnStateDone));
}

void FriendFlow::Stop()
{
	if (m_state != NULL && m_state->m_task != NULL)
		m_state->m_task->OnIdle();
}

void FriendFlow::OnStateDone(int32_t event)
{
	if (m_state->m_task != NULL) {
		delete m_state->m_task;
		m_state->m_task = NULL;
	}
	FriendFlowState *next = m_state->Next(&event);
	if (next == NULL && event == kFriendEventSubFlow) {
		next = new FriendProfileSubState(m_state);
	} else {
		if (m_state != NULL)
			delete m_state;
	}
	m_state = next;
	if (m_state == NULL) {
		if (event == kFriendEventComplete) {
			FriendDataDestroyAll();
			if (m_callback != NULL) {
				Callback1<int32_t> *cb = m_callback;
				m_callback = NULL;
				cb->Invoke(m_exitCode);
				delete cb;
			}
			return;
		}
		m_exitCode = event;
		m_state = new FriendIdleState();
	}
	m_state->Start(new FriendMethodCallback<FriendFlow>(this, &FriendFlow::OnStateDone));
}

class FriendApp {
public:
	explicit FriendApp(Plugin *plugin);
	virtual ~FriendApp() {}

	void Start();
	void Stop()
	{
		if (m_flow != NULL)
			m_flow->Stop();
	}
	void SetMode(int32_t mode, const char *jid);
	void OnFlowDone(int32_t result);

	Plugin *m_plugin;
	FriendFlow *m_flow;
	thread::Mutex m_mutex;
	int32_t m_mode;
	SceNpId m_npId;
};

static inline FriendApp *GetFriendApp(void)
{
	return reinterpret_cast<FriendApp *>(g_friendApp);
}

FriendApp::FriendApp(Plugin *plugin)
	: m_plugin(plugin),
	  m_flow(NULL),
	  m_mutex("SceFriend", 0),
	  m_mode(kFriendLaunchModeDefault)
{
	bool exists = false;
	Plugin::Argument modeArg = plugin->GetArg("mode", &exists);
	m_mode = static_cast<int32_t>(modeArg);
	if (!exists) {
		m_mode = kFriendLaunchModeDefault;
	} else if (m_mode == kFriendLaunchModeProfile) {
		Plugin::Argument jidArg = plugin->GetArg("jid", &exists);
		string jid = static_cast<string>(jidArg);
		if (!exists || npp2::FriendLibJidToNpId(&m_npId, jid, false) < 0)
			m_mode = kFriendLaunchModeDefault;
	}
}

void FriendApp::Start()
{
	m_mutex.Lock();
	m_flow = new FriendFlow();
	if (m_flow == NULL) {
		OnFlowDone(-3);
		return;
	}
	m_flow->Start(new FriendMethodCallback<FriendApp>(this, &FriendApp::OnFlowDone));
}

void FriendApp::SetMode(int32_t mode, const char *jid)
{
	m_mode = mode;
	if (mode == kFriendLaunchModeProfile) {
		string jidStr(jid);
		if (npp2::FriendLibJidToNpId(&m_npId, jidStr, false) < 0)
			m_mode = kFriendLaunchModeDefault;
	}
	if (GetFriendApp()->m_flow != NULL)
		GetFriendApp()->m_flow->Stop();
}

void FriendApp::OnFlowDone(int32_t result)
{
	if (result == -2) {
		m_flow->Start(new FriendMethodCallback<FriendApp>(this, &FriendApp::OnFlowDone));
		return;
	}
	if (m_flow != NULL) {
		delete m_flow;
		m_flow = NULL;
	}
	int32_t notifyCode = result;
	if (result <= -2 && result > -4)
		notifyCode = (result > -3) ? -2 : -3;
	else if (result > -2 && result < 0)
		notifyCode = -1;
	else if (result == 0)
		notifyCode = 0;
	m_plugin->Notify(notifyCode);
	m_mutex.Unlock();
}

static void FriendAppCreate(Plugin *plugin)
{
	g_friendApp = reinterpret_cast<FriendAppHeader *>(new FriendApp(plugin));
	FriendDataEnvInit();
}

static void FriendAppDestroy(void)
{
	FriendApp *app = GetFriendApp();
	if (app != NULL) {
		app->m_mutex.Lock();
		app->m_mutex.Unlock();
	}
	FriendDataEnvTerm();
	if (app != NULL) {
		delete app;
		g_friendApp = NULL;
	}
}

static void FriendAppStart(void)
{
	FriendApp *app = GetFriendApp();
	if (app != NULL)
		app->Start();
}

static void FriendAppStop(void)
{
	FriendApp *app = GetFriendApp();
	if (app != NULL && app->m_flow != NULL)
		app->m_flow->Stop();
}

static void FriendAppSetMode(int32_t mode, const char *jid)
{
	FriendApp *app = GetFriendApp();
	if (app != NULL)
		app->SetMode(mode, jid);
}

static void OnPluginSetMode(int32_t mode, const char *jid)
{
	FriendAppSetMode(mode, jid);
}

static void OnPluginStop(void)
{
	FriendAppStop();
}

static FriendPluginInterface s_pluginInterface = {
	OnPluginSetMode,
	OnPluginStop
};

} // namespace

bool FriendHasFrontTouch(void)
{
	return paf::system::Capability::HasFrontTouch();
}

void FriendPluginSetParam(Plugin::InitParam2 *param)
{
	FriendLibRegisterWidgetFactory();
	param->draw_priority = 100;
}

void FriendPluginInit(Plugin *plugin)
{
	plugin->SetInterface(1, &s_pluginInterface);
	FriendLibInit(plugin->m_private_heap, plugin->m_surface_pool);
	FriendAppCreate(plugin);
}

void FriendPluginStart(Plugin *plugin)
{
	(void)plugin;
	FriendLibStart();
	FriendAppStart();
}

void FriendPluginStop(Plugin *plugin)
{
	(void)plugin;
	FriendAppStop();
	FriendLibStop();
}

void FriendPluginExit(Plugin *plugin)
{
	(void)plugin;
	FriendAppDestroy();
	FriendLibTerm();
	FriendLibUnregisterWidgetFactory();
}

int32_t FriendGetLaunchMode(void)
{
	FriendApp *app = GetFriendApp();
	return (app != NULL) ? app->m_mode : kFriendLaunchModeDefault;
}

const SceNpId *FriendGetLaunchNpId(void)
{
	FriendApp *app = GetFriendApp();
	return (app != NULL) ? &app->m_npId : NULL;
}

namespace npp2 {
void ProfileSubSetParam(Plugin::InitParam2 *param);
void ProfileSubInit(Plugin *plugin);
void ProfileSubStart(Plugin *plugin);
void ProfileSubStop(Plugin *plugin);
void ProfileSubExit(Plugin *plugin);
} // namespace npp2

namespace {

static void AbortSubPluginImpl(void)
{
	Plugin *plg = Plugin::Find("friend_profile_plugin");
	if (plg != NULL) {
		typedef void (*AbortFn)(void);
		AbortFn *iface = static_cast<AbortFn *>(plg->GetInterface(1));
		if (iface != NULL && *iface != NULL)
			(*iface)();
	}
}

class FriendProfilePluginTask : public FriendTaskBase {
public:
	FriendProfilePluginTask() : FriendTaskBase() {}
	virtual ~FriendProfilePluginTask() {}

	virtual void Start(Callback1<int32_t> *callback);
	virtual void OnIdle();
	virtual void OnSignedOut();
	virtual void Finish(int32_t result);

	void LoadPlugin();

	static void OnPluginLoaded(Plugin *plugin);
	static void OnPluginNotify(int32_t event, void *userdata);
	static void OnPluginUnload(void *userdata);
	static void AbortSubPlugin();

	FriendMenuListener m_menuListener;
};

void FriendProfilePluginTask::AbortSubPlugin()
{
	AbortSubPluginImpl();
}

void FriendProfilePluginTask::OnPluginLoaded(Plugin *plugin)
{
	FriendProfilePluginTask *self = static_cast<FriendProfilePluginTask *>(plugin->m_param);
	if (self != NULL && self->m_result != 0x7FFFFFFF)
		AbortSubPluginImpl();
}

void FriendProfilePluginTask::OnPluginNotify(int32_t event, void *userdata)
{
	(void)event;
	FriendProfilePluginTask *self = static_cast<FriendProfilePluginTask *>(userdata);
	FriendLibClockUnregister(self);
	if (self->m_result == 0x7FFFFFFF) {
		self->m_result = 0;
		self->m_active = true;
	}
	Plugin *plg = Plugin::Find("friend_profile_plugin");
	if (plg != NULL)
		Plugin::UnloadAsync(plg, NULL, 0);
}

void FriendProfilePluginTask::OnPluginUnload(void *userdata)
{
	FriendProfilePluginTask *self = static_cast<FriendProfilePluginTask *>(userdata);
	self->m_active = false;
	self->Cancel();
}

void FriendProfilePluginTask::LoadPlugin()
{
	Plugin::InitParam initParam;
	initParam.name = "friend_profile_plugin";
	initParam.caller_name = "friend_plugin";
	initParam.resource_file = "vs0:data/external/cdlg/friend_profile_plugin.rco";
	initParam.set_param_func = npp2::ProfileSubSetParam;
	initParam.init_func = npp2::ProfileSubInit;
	initParam.start_func = npp2::ProfileSubStart;
	initParam.stop_func = npp2::ProfileSubStop;
	initParam.exit_func = npp2::ProfileSubExit;
	initParam.notify_callback = OnPluginNotify;
	initParam.unload_callback = OnPluginUnload;
	initParam.param = this;
	Plugin *hostPlg = FriendGetPlugin();
	initParam.draw_priority = (hostPlg != NULL) ? (hostPlg->m_draw_priority - 7) : 0;

	const SceNpId *npId = FriendProfileTargetGetNpId();
	if (npId != NULL)
		initParam.arguments["npid"] = Plugin::Argument(reinterpret_cast<intptr_t>(npId));
	initParam.arguments["mode"] = Plugin::Argument(1);

	Plugin::LoadAsync(initParam, OnPluginLoaded, 0);
}

void FriendProfilePluginTask::Start(Callback1<int32_t> *callback)
{
	FriendMenuState state;
	state.showMenu = false;
	state.showOption = false;
	state.callback = NULL;
	FriendMenuApplyState(&m_menuListener, &state);
	FriendTaskBase::Start(callback);
	FriendLibClockRegister(new MemberClockListener<FriendProfilePluginTask>(
		this, reinterpret_cast<void (FriendProfilePluginTask::*)()>(&FriendTaskBase::OnCancelDone)));
	LoadPlugin();
}

void FriendProfilePluginTask::OnIdle()
{
	m_result = -2;
	m_active = true;
	AbortSubPluginImpl();
}

void FriendProfilePluginTask::OnSignedOut()
{
	m_result = 0;
	m_active = true;
	AbortSubPluginImpl();
}

void FriendProfilePluginTask::Finish(int32_t result)
{
	if (result >= 0) {
		m_watchSignOut = true;
		common::MainThreadCallList::Register(
			FriendTaskBase::OnServiceStatePoll, this);
	} else {
		m_result = 3;
		m_active = true;
		AbortSubPluginImpl();
	}
}

} // namespace

FriendAppHeader *g_friendApp = NULL;

FriendTaskBase *FriendCreateProfileTask(void)
{
	return new FriendProfilePluginTask();
}
