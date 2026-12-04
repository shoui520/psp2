/*
 * SceNpMessageDialogPlugin (vs0:sys/external/libcdlg_np_message.suprx):
 * launcher, sysmodule/contacts/utility bootstrap, and sub-plugin orchestrator
 * for NP Message Dialog (impl, friend_select, contacts_list, party_memberlist).
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <common_dialog.h>
#include <np/np_message.h>
#include <np_message_dialog.h>
#include <std/list>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/string>
#include <std/vector>
#include <math/ngp/v4.h>
#include <framework.h>
#include <plugin.h>
#include <module/module.h>
#include <versatileparam/idparam.h>
#include <common/main_thread_call_list.h>
#include <widget/w_scene.h>
#include "../friendlist2_dialog/src/friend_select_plugin.h"
#include "np_message_dialog_plugin.h"

extern "C" {
#include "../../../paf/src/std/stdc++/atexit.h"
SceInt32 sceSysmoduleLoadModuleInternalWithArg(SceUInt32 id, SceSize args, void *argp,
					       SceUInt32 flags, SceInt32 *status);
SceInt32 sceSysmoduleUnloadModuleInternalWithArg(SceUInt32 id, SceSize args, void *argp,
						 SceUInt32 flags, SceInt32 *status);
SceInt32 sceAppMgrAppDataMount(SceInt32 id, char *mountPoint);

/* ScebXCe runtime bootstrap (mode 5) */
void ScebXCe_EB4E6C8D(void *allocatorTable, SceInt32 flags);
void ScebXCe_EF4AF9F9(SceInt32 a, SceInt32 b);
void ScebXCe_2ECC8276(SceInt32 state);

/* SceNpUtility bootstrap */
SceInt32 SceNpUtility_16954FFF(void);
void SceNpUtility_5FC4B7D5(SceInt32 ctx);
void SceNpUtility_4A3FDD3B(SceInt32 ctx, void *allocFn, void *freeFn);
void SceNpUtility_B5711AF9(SceInt32 ctx, void *allocFn, void *freeFn);
SceInt32 SceNpUtility_E38548AB(SceInt32 ctx);
SceInt32 SceNpUtility_9F142A92(SceInt32 ctx);
SceInt32 SceNpUtility_17385829(SceInt32 ctx);
void SceNpUtility_5D6FC99E(SceInt32 enabled);
void SceNpUtility_6DF884DA(SceInt32 ctx);
void SceNpUtility_26B4AC00(SceInt32 ctx);

/* Sub-plugin PAF entry hooks */
void SceNpMessageDialogPlugin_30A03EE4(paf::Plugin *plugin);
void SceNpMessageDialogPlugin_47DA49AB(paf::Plugin *plugin);
void SceNpMessageDialogPlugin_618894C6(paf::Plugin *plugin);
void SceNpMessageDialogPlugin_C80065AA(paf::Plugin *plugin);

void ScePartyMemberListPlugin_948AF6E3(paf::Plugin *plugin);
void ScePartyMemberListPlugin_8DA476F3(paf::Plugin *plugin);
void ScePartyMemberListPlugin_CA3A2524(paf::Plugin *plugin);
void ScePartyMemberListPlugin_852B695D(paf::Plugin *plugin);

void SceNpMessageContacts_0212231C(paf::Plugin *plugin);
void SceNpMessageContacts_812F9D28(paf::Plugin *plugin);
void SceNpMessageContacts_88E9872C(paf::Plugin *plugin);
void SceNpMessageContacts_92636117(paf::Plugin *plugin);
void SceNpMessageContacts_017D299D(const char *dbPath);
SceInt32 SceNpMessageContacts_3E7B69AE(const char *dbPath);
SceInt32 SceNpMessageContacts_E5E42852(SceInt32 handle);
void SceNpMessageContacts_44B59B98(void);
void SceNpMessageContacts_2117B92A(void);
void SceNpMessageContacts_21B462D1(void);
void SceNpMessageContacts_C157920F(void);
}

using namespace paf;

extern "C" void *__dso_handle;
void *__dso_handle;

extern "C" void (*__start__Zpreinit_array[])(void);
extern "C" void (*__stop__Zpreinit_array[])(void);
extern "C" void (*__start__Zinit_array[])(void);
extern "C" void (*__stop__Zinit_array[])(void);

const char paf::s_empty_name[] = "";

/* Internal sysmodule IDs loaded by NP Message Dialog */
#define NP_MSG_SYSMOD_BASE_A		0x80000005U
#define NP_MSG_SYSMOD_BASE_B		0x80000009U
#define NP_MSG_SYSMOD_BASE_C		0x8000000AU
#define NP_MSG_SYSMOD_IMPL		0x80000021U
#define NP_MSG_SYSMOD_CONTACTS_A	0x80000023U
#define NP_MSG_SYSMOD_CONTACTS_B	0x80000022U
#define NP_MSG_SYSMOD_PARTY		0x80000024U
#define NP_MSG_SYSMOD_FRIEND_SELECT	0x80000025U

enum NpMessageLoadOp {
	NP_MSG_OP_LOAD_IMPL = 1,
	NP_MSG_OP_UNLOAD_IMPL = 2,
	NP_MSG_OP_LOAD_CONTACTS = 3,
	NP_MSG_OP_UNLOAD_CONTACTS = 4,
	NP_MSG_OP_LOAD_PARTY = 5,
	NP_MSG_OP_UNLOAD_PARTY = 6,
	NP_MSG_OP_LOAD_FRIEND_SELECT = 7,
	NP_MSG_OP_UNLOAD_FRIEND_SELECT = 8
};

struct FriendSelectMultiBridge {
	SceUInt32 maxSelectable;
	SceUInt32 selectedCount;
	SceNpId *selectedList;
};

struct PartyMemberListStartParam {
	SceUInt32 maxSelectable;
	SceUInt32 selectedCount;
	SceNpId *selectedList;
	void (*onFinish)(SceInt32 result, const SceNpId *selected, SceUInt32 count);
};

struct PartyMemberListInterface {
	void (*start)(PartyMemberListStartParam *param);
	void (*abort)(void);
};

struct ContactsListInterface {
	void (*start)(void *param);
	void (*abort)(void);
};

class NpMessageBxcAllocator {
public:
	virtual ~NpMessageBxcAllocator() {}
	virtual void *Alloc(size_t size) { return sce_paf_malloc(size); }
	virtual void Free(void *ptr) { sce_paf_free(ptr); }
};

static Plugin::ModuleInterface s_moduleInterface;
static job::JobQueue *s_pluginLoadQueue = NULL;
static bool s_abortHandled = false;
static bool s_contactsDbInitialized = false;
static SceInt32 s_activeSubPluginKind = 0;

static list<SceNpId> s_selectedRecipients;
static list<SceNpId> s_excludedRecipients;
static SceNpId s_bridgeSelectedArray[SCE_NP_MESSAGE_DIALOG_MAX_RECIPIENTS];
static FriendSelectMultiBridge s_friendSelectBridge;

static const SceUInt32 kBgPageHash = 0x9572A90Eu;
static const SceUInt32 kBgPlaneHash = 0x80F88408u;

class NpMessageDialogApiScope {
public:
	NpMessageDialogApiScope(const char *apiName, SceInt32 &ret)
		: m_apiName(apiName), m_work(NULL)
	{
		ret = SceCommonDialogMain_B9D0E5A8(COMMON_DIALOG_TYPE_NP_MESSAGE);
		if (ret != SCE_OK)
			return;
		m_work = (CommonDialogNpMessageParam *)SceCommonDialogMain_DD2CAC30(
			COMMON_DIALOG_TYPE_NP_MESSAGE);
		if (m_work == NULL) {
			ret = NP_MESSAGE_DIALOG_ERROR_NO_WORK_MEMORY;
			SceCommonDialogMain_5739BC42(COMMON_DIALOG_TYPE_NP_MESSAGE);
			return;
		}
		sce_paf_strncpy(m_work->apiName, apiName, sizeof(m_work->apiName));
		m_work->apiName[sizeof(m_work->apiName) - 1] = '\0';
		ret = SCE_OK;
	}

	~NpMessageDialogApiScope()
	{
		if (m_work == NULL)
			return;
		if (sce_paf_strncmp(m_work->apiName, m_apiName, sizeof(m_work->apiName)) == 0) {
			sce_paf_memset(m_work->apiName, 0, sizeof(m_work->apiName));
			SceCommonDialogMain_5739BC42(COMMON_DIALOG_TYPE_NP_MESSAGE);
		}
	}

	CommonDialogNpMessageParam *work(void) const
	{
		return m_work;
	}

private:
	const char *m_apiName;
	CommonDialogNpMessageParam *m_work;
};

static void npMessageDialogInit(SceSize argSize, const void *argp);
static void npMessageDialogTerm(void);
static void npMessagePluginInit(Plugin *plugin);
static void npMessagePluginStart(Plugin *plugin);
static void npMessagePluginStop(Plugin *plugin);
static void npMessagePluginExit(Plugin *plugin);
static void npMessagePluginSetParam(Plugin::InitParam2 *param);
static void OnUpdate(void *userData);
static void OnUnloadImplPlugin(const char *name);
static void OnUnloadFriendSelectPlugin(const char *name);
static void OnUnloadContactsPlugin(const char *name);
static void OnUnloadPartyPlugin(const char *name);
static void CbLoadImplPlugin(SceInt32 kind, SceInt32 result, void *userData);
static void CbLoadFriendSelect(SceInt32 kind, SceInt32 result, void *userData);
static void CbPartyMemberListPluginLoaded(SceInt32 kind, SceInt32 result, void *userData);
static void CbContactsListPluginLoaded(SceInt32 kind, SceInt32 result, void *userData);
static void OnFriendSelectNotify(SceInt32 notifyCode, void *userData);
static void OnPartyMemberListFinished(SceInt32 result, const SceNpId *selected, SceUInt32 count);

extern "C" int module_start(SceSize arglen, const void *argp)
{
	npMessageDialogInit(arglen, argp);
	return SCE_KERNEL_START_SUCCESS;
}

extern "C" int module_stop(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	npMessageDialogTerm();
	return SCE_KERNEL_STOP_SUCCESS;
}

static void npMessageDialogInit(SceSize argSize, const void *argp)
{
	(void)argSize;
	__dso_handle = &__dso_handle;
	for (void (**fn)(void) = __start__Zpreinit_array; fn < __stop__Zpreinit_array; ++fn) {
		if (*fn != NULL)
			(*fn)();
	}
	for (void (**fn)(void) = __start__Zinit_array; fn < __stop__Zinit_array; ++fn) {
		if (*fn != NULL)
			(*fn)();
	}

	Module *module = (argp != NULL) ? *(Module *const *)argp : NULL;
	s_moduleInterface.set_param_func = npMessagePluginSetParam;
	s_moduleInterface.init_func = npMessagePluginInit;
	s_moduleInterface.start_func = npMessagePluginStart;
	s_moduleInterface.stop_func = npMessagePluginStop;
	s_moduleInterface.exit_func = npMessagePluginExit;
	if (module != NULL)
		module->SetInterface(0, &s_moduleInterface);
}

static void npMessageDialogTerm(void)
{
	__cxa_finalize(&__dso_handle);
}

/* SceNpUtility bootstrap helpers (0x81002E28 / 0x81002EC4 / 0x81002EDE) */
static SceInt32 InitNpUtilityCore(SceUInt32 allocMode, void *allocFnA, void *freeFnA,
				  void *allocFnB, void *freeFnB)
{
	if (SceNpUtility_16954FFF() != 0)
		return (SceInt32)0x80550701U;

	if (allocMode == 0) {
		SceNpUtility_5FC4B7D5(0);
	} else if (allocMode == 1) {
		SceNpUtility_4A3FDD3B(0, allocFnA, freeFnA);
	} else if (allocMode == 2) {
		SceNpUtility_B5711AF9(0, allocFnB, freeFnB);
	} else {
		return (SceInt32)0x80550704U;
	}

	SceInt32 ret = SceNpUtility_E38548AB(0);
	if (ret >= 0) {
		ret = SceNpUtility_9F142A92(0);
		if (ret >= 0) {
			ret = SceNpUtility_17385829(0);
			if (ret >= 0) {
				SceNpUtility_5D6FC99E(1);
				return SCE_OK;
			}
			SceNpUtility_6DF884DA(0);
		}
		SceNpUtility_26B4AC00(0);
	}
	return ret;
}

static SceInt32 InitNpUtilityWithAllocator(void *allocFn, void *freeFn)
{
	return InitNpUtilityCore(1, allocFn, freeFn, NULL, NULL);
}

static SceInt32 TermNpUtilityCore(void)
{
	if (SceNpUtility_16954FFF() == 0)
		return SCE_OK;
	SceNpUtility_5D6FC99E(0);
	SceNpUtility_6DF884DA(0);
	SceNpUtility_26B4AC00(0);
	return SCE_OK;
}

/* Internal sysmodule & contacts DB helper (0x81002BCE) */
static SceInt32 ExecuteSubPluginSysmoduleOp(SceInt32 opCode)
{
	SceUInt32 loadFlags = 0;

	if (Framework::Instance() != NULL && Framework::Instance()->GetMode() == 5)
		loadFlags = 16;

	switch (opCode) {
	case NP_MSG_OP_LOAD_IMPL:
		if (sceSysmoduleLoadModuleInternalWithArg(NP_MSG_SYSMOD_IMPL, 0, NULL, loadFlags,
							  NULL) < 0)
			return -1;
		return SCE_OK;

	case NP_MSG_OP_UNLOAD_IMPL:
		if (sceSysmoduleUnloadModuleInternalWithArg(NP_MSG_SYSMOD_IMPL, 0, NULL, 0,
							    NULL) < 0)
			return -1;
		return SCE_OK;

	case NP_MSG_OP_LOAD_CONTACTS: {
		if (sceSysmoduleLoadModuleInternalWithArg(NP_MSG_SYSMOD_CONTACTS_A, 0, NULL,
							  loadFlags, NULL) < 0 ||
		    sceSysmoduleLoadModuleInternalWithArg(NP_MSG_SYSMOD_CONTACTS_B, 0, NULL,
							  loadFlags, NULL) < 0)
			return -1;

		char mountBuf[16];
		sce_paf_memset(mountBuf, 0, sizeof(mountBuf));
		SceInt32 mountRet = sceAppMgrAppDataMount(101, mountBuf);
		if (mountRet < 0 && mountRet != (SceInt32)0x80800003U)
			return -1;

		string dbPath(mountBuf);
		dbPath += "/database/friends.db";
		SceNpMessageContacts_017D299D(dbPath.c_str());
		SceInt32 dbHandle = SceNpMessageContacts_3E7B69AE(dbPath.c_str());
		SceNpMessageContacts_E5E42852(dbHandle);
		s_contactsDbInitialized = true;
		return SCE_OK;
	}

	case NP_MSG_OP_UNLOAD_CONTACTS:
		if (s_contactsDbInitialized) {
			SceNpMessageContacts_44B59B98();
			SceNpMessageContacts_2117B92A();
			SceNpMessageContacts_21B462D1();
			SceNpMessageContacts_C157920F();
			s_contactsDbInitialized = false;
		}
		sceSysmoduleUnloadModuleInternalWithArg(NP_MSG_SYSMOD_CONTACTS_B, 0, NULL, 0, NULL);
		sceSysmoduleUnloadModuleInternalWithArg(NP_MSG_SYSMOD_CONTACTS_A, 0, NULL, 0, NULL);
		return SCE_OK;

	case NP_MSG_OP_LOAD_PARTY:
		if (sceSysmoduleLoadModuleInternalWithArg(NP_MSG_SYSMOD_PARTY, 0, NULL, loadFlags,
							  NULL) < 0)
			return -1;
		return SCE_OK;

	case NP_MSG_OP_UNLOAD_PARTY:
		sceSysmoduleUnloadModuleInternalWithArg(NP_MSG_SYSMOD_PARTY, 0, NULL, 0, NULL);
		return SCE_OK;

	case NP_MSG_OP_LOAD_FRIEND_SELECT:
		if (sceSysmoduleLoadModuleInternalWithArg(NP_MSG_SYSMOD_FRIEND_SELECT, 0, NULL,
							  loadFlags, NULL) < 0)
			return -1;
		return SCE_OK;

	case NP_MSG_OP_UNLOAD_FRIEND_SELECT:
		sceSysmoduleUnloadModuleInternalWithArg(NP_MSG_SYSMOD_FRIEND_SELECT, 0, NULL, 0,
							NULL);
		return SCE_OK;

	default:
		return SCE_OK;
	}
}

ScePsmJobPluginLoad::ScePsmJobPluginLoad(SceInt32 kind)
	: job::JobItem("ScePsmJobPluginLoad", NULL)
	, m_kind(kind)
	, m_callback(NULL)
	, m_userData(NULL)
{
}

ScePsmJobPluginLoad::~ScePsmJobPluginLoad()
{
}

void ScePsmJobPluginLoad::SetCallback(NpMessagePluginLoadCallback callback, void *userData)
{
	m_callback = callback;
	m_userData = userData;
}

SceInt32 ScePsmJobPluginLoad::Run(void)
{
	if (IsCanceled())
		return -1;
	return ExecuteSubPluginSysmoduleOp(m_kind);
}

void ScePsmJobPluginLoad::Finish(SceInt32 result)
{
	if (!IsCanceled() && m_callback != NULL)
		m_callback(m_kind, result, m_userData);
}

static SceUInt32 GetDialogBgColor(void)
{
	SceUInt32 packed = 0;
	SceInt32 ret = SCE_OK;
	NpMessageDialogApiScope scope("GetDialogBgColor", ret);
	CommonDialogNpMessageParam *work = scope.work();
	if (ret == SCE_OK && work != NULL) {
		packed = ((SceUInt32)work->bgColor.r) |
			 ((SceUInt32)work->bgColor.g << 8) |
			 ((SceUInt32)work->bgColor.b << 16) |
			 ((SceUInt32)work->bgColor.a << 24);
	}
	return packed;
}

static SceInt32 GetDrawPriority(void)
{
	SceInt32 priority = 120;
	SceInt32 ret = SCE_OK;
	NpMessageDialogApiScope scope("GetDrawPriority", ret);
	CommonDialogNpMessageParam *work = scope.work();
	if (ret == SCE_OK && work != NULL && work->drawPriority != -1)
		priority = work->drawPriority;
	return priority;
}

static SceInt32 GetDialogMode(void)
{
	SceInt32 mode = 0;
	SceInt32 ret = SCE_OK;
	NpMessageDialogApiScope scope("GetDialogMode", ret);
	CommonDialogNpMessageParam *work = scope.work();
	if (ret == SCE_OK && work != NULL)
		mode = (SceInt32)work->param.mode;
	return mode;
}

static SceInt32 GetDialogStatus(void)
{
	SceInt32 status = 0;
	SceInt32 ret = SCE_OK;
	NpMessageDialogApiScope scope("GetDialogStatus", ret);
	CommonDialogNpMessageParam *work = scope.work();
	if (ret == SCE_OK && work != NULL)
		status = work->result.result;
	return status;
}

static void SetDialogResult(const SceNpMessageDialogResult *newResult)
{
	if (newResult == NULL)
		return;
	SceInt32 ret = SCE_OK;
	NpMessageDialogApiScope scope("SetResult", ret);
	CommonDialogNpMessageParam *work = scope.work();
	if (ret == SCE_OK && work != NULL) {
		sce_paf_memset(&work->result, 0, sizeof(work->result));
		work->result = *newResult;
		work->result.mode = work->param.mode;
		work->result.type = work->param.type;
		work->result.userdata = work->param.userData;
	}
}

static void EnqueueSubPluginJob(SceInt32 opCode, NpMessagePluginLoadCallback cb)
{
	if (s_pluginLoadQueue == NULL)
		return;
	ScePsmJobPluginLoad *job = new ScePsmJobPluginLoad(opCode);
	if (job == NULL)
		return;
	job->SetCallback(cb, NULL);
	common::SharedPtr<job::JobItem> item(job);
	s_pluginLoadQueue->Enqueue(item);
}

static void FinishDialogWithError(SceInt32 errorCode)
{
	SceNpMessageDialogResult errRes;

	sce_paf_memset(&errRes, 0, sizeof(errRes));
	errRes.result = errorCode;
	SetDialogResult(&errRes);
	common::MainThreadCallList::Unregister(OnUpdate, NULL);
	SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_NP_MESSAGE);
}

static void OnUnloadImplPlugin(const char *name)
{
	(void)name;
	EnqueueSubPluginJob(NP_MSG_OP_UNLOAD_IMPL, NULL);
	common::MainThreadCallList::Unregister(OnUpdate, NULL);
	SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_NP_MESSAGE);
}

static void OnUnloadFriendSelectPlugin(const char *name)
{
	(void)name;
	EnqueueSubPluginJob(NP_MSG_OP_UNLOAD_FRIEND_SELECT, NULL);
	if (Plugin::Find("np_message_dialog_impl_plugin") != NULL) {
		Plugin::UnloadAsync("np_message_dialog_impl_plugin", OnUnloadImplPlugin,
				    Plugin::LoadUnloadOption_None);
	} else {
		common::MainThreadCallList::Unregister(OnUpdate, NULL);
		SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_NP_MESSAGE);
	}
}

static void OnUnloadContactsPlugin(const char *name)
{
	(void)name;
	EnqueueSubPluginJob(NP_MSG_OP_UNLOAD_CONTACTS, NULL);
	if (Plugin::Find("np_message_dialog_impl_plugin") != NULL) {
		Plugin::UnloadAsync("np_message_dialog_impl_plugin", OnUnloadImplPlugin,
				    Plugin::LoadUnloadOption_None);
	} else {
		common::MainThreadCallList::Unregister(OnUpdate, NULL);
		SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_NP_MESSAGE);
	}
}

static void OnUnloadPartyPlugin(const char *name)
{
	(void)name;
	EnqueueSubPluginJob(NP_MSG_OP_UNLOAD_PARTY, NULL);
	if (Plugin::Find("np_message_dialog_impl_plugin") != NULL) {
		Plugin::UnloadAsync("np_message_dialog_impl_plugin", OnUnloadImplPlugin,
				    Plugin::LoadUnloadOption_None);
	} else {
		common::MainThreadCallList::Unregister(OnUpdate, NULL);
		SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_NP_MESSAGE);
	}
}

static void UnloadImplPluginIfLoaded(void)
{
	if (Plugin::Find("np_message_dialog_impl_plugin") != NULL) {
		Plugin::UnloadAsync("np_message_dialog_impl_plugin", OnUnloadImplPlugin,
				    Plugin::LoadUnloadOption_None);
	} else {
		common::MainThreadCallList::Unregister(OnUpdate, NULL);
		SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_NP_MESSAGE);
	}
}

static void OnPartyMemberListSelected(SceInt32 result)
{
	SceInt32 ret = SCE_OK;
	NpMessageDialogApiScope scope("OnPartyMemberListSelected", ret);
	CommonDialogNpMessageParam *work = scope.work();
	if (ret == SCE_OK && work != NULL)
		work->result.result = result;
	if (Plugin::Find("party_memberlist_plugin") != NULL) {
		Plugin::UnloadAsync("party_memberlist_plugin", OnUnloadPartyPlugin,
				    Plugin::LoadUnloadOption_None);
	} else {
		UnloadImplPluginIfLoaded();
	}
}

static void OnPartyMemberListFinished(SceInt32 result, const SceNpId *selected, SceUInt32 count)
{
	SceInt32 ret = SCE_OK;
	NpMessageDialogApiScope scope("OnPartyMemberListSelected", ret);
	CommonDialogNpMessageParam *work = scope.work();
	if (ret == SCE_OK && work != NULL) {
		work->result.result = result;
		if (result == SCE_OK && selected != NULL) {
			SceUInt32 copyCount = count;
			if (copyCount > SCE_NP_MESSAGE_DIALOG_MAX_RECIPIENTS)
				copyCount = SCE_NP_MESSAGE_DIALOG_MAX_RECIPIENTS;
			sce_paf_memcpy(work->sendNpIds, selected,
				       copyCount * sizeof(SceNpId));
		}
	}
	if (Plugin::Find("party_memberlist_plugin") != NULL) {
		Plugin::UnloadAsync("party_memberlist_plugin", OnUnloadPartyPlugin,
				    Plugin::LoadUnloadOption_None);
	} else {
		UnloadImplPluginIfLoaded();
	}
}

static void OnContactsListSelected(SceInt32 result)
{
	SceInt32 ret = SCE_OK;
	NpMessageDialogApiScope scope("OnContactsListSelected", ret);
	CommonDialogNpMessageParam *work = scope.work();
	if (ret == SCE_OK && work != NULL)
		work->result.result = result;
	if (Plugin::Find("contacts_list_plugin") != NULL) {
		Plugin::UnloadAsync("contacts_list_plugin", OnUnloadContactsPlugin,
				    Plugin::LoadUnloadOption_None);
	} else {
		UnloadImplPluginIfLoaded();
	}
}

static void OnFriendSelectSelected(SceInt32 result)
{
	SceInt32 ret = SCE_OK;
	NpMessageDialogApiScope scope("OnFriendSelectSelected", ret);
	CommonDialogNpMessageParam *work = scope.work();
	if (ret == SCE_OK && work != NULL) {
		work->result.result = result;
		if (result == SCE_OK && s_friendSelectBridge.selectedCount > 0) {
			SceUInt32 copyCount = s_friendSelectBridge.selectedCount;
			if (copyCount > SCE_NP_MESSAGE_DIALOG_MAX_RECIPIENTS)
				copyCount = SCE_NP_MESSAGE_DIALOG_MAX_RECIPIENTS;
			sce_paf_memcpy(work->sendNpIds, s_bridgeSelectedArray,
				       copyCount * sizeof(SceNpId));
		}
	}
	if (Plugin::Find("friend_select_plugin") != NULL) {
		Plugin::UnloadAsync("friend_select_plugin", OnUnloadFriendSelectPlugin,
				    Plugin::LoadUnloadOption_None);
	} else {
		UnloadImplPluginIfLoaded();
	}
}

static void OnFriendSelectNotify(SceInt32 notifyCode, void *userData)
{
	(void)userData;
	if (notifyCode == 0)
		OnFriendSelectSelected(SCE_COMMON_DIALOG_RESULT_OK);
	else if (notifyCode == -1)
		OnFriendSelectSelected(SCE_COMMON_DIALOG_RESULT_USER_CANCELED);
	else if (notifyCode == -2)
		OnFriendSelectSelected(SCE_COMMON_DIALOG_RESULT_ABORTED);
	else
		OnFriendSelectSelected(notifyCode);
}

/* Plugin load-complete callbacks */
static void OnImplPluginLoaded(Plugin *plugin)
{
	if (plugin == NULL) {
		FinishDialogWithError(-1);
		return;
	}
	SceInt32 mode = GetDialogMode();
	if (mode == 1)
		EnqueueSubPluginJob(NP_MSG_OP_LOAD_FRIEND_SELECT, CbLoadFriendSelect);
	else if (mode == 2)
		EnqueueSubPluginJob(NP_MSG_OP_LOAD_CONTACTS, CbContactsListPluginLoaded);
	else if (mode == 3)
		EnqueueSubPluginJob(NP_MSG_OP_LOAD_PARTY, CbPartyMemberListPluginLoaded);
}

static void OnPartyPluginLoaded(Plugin *plugin)
{
	if (plugin == NULL) {
		OnPartyMemberListSelected(-1);
		return;
	}
	PartyMemberListInterface *iface = (PartyMemberListInterface *)plugin->GetInterface(1);
	if (iface == NULL || iface->start == NULL) {
		OnPartyMemberListSelected(-1);
		return;
	}
	PartyMemberListStartParam startParam;
	sce_paf_memset(&startParam, 0, sizeof(startParam));
	startParam.maxSelectable = SCE_NP_MESSAGE_DIALOG_MAX_RECIPIENTS;
	startParam.selectedList = s_bridgeSelectedArray;
	startParam.onFinish = OnPartyMemberListFinished;

	SceInt32 ret = SCE_OK;
	NpMessageDialogApiScope scope("CbPartyMemberListPluginLoaded", ret);
	CommonDialogNpMessageParam *work = scope.work();
	if (ret == SCE_OK && work != NULL) {
		sce_paf_memcpy(s_bridgeSelectedArray, work->sendNpIds,
			       sizeof(s_bridgeSelectedArray));
	}
	iface->start(&startParam);
}

static void OnContactsPluginLoaded(Plugin *plugin)
{
	if (plugin == NULL) {
		OnContactsListSelected(-1);
		return;
	}
	ContactsListInterface *iface = (ContactsListInterface *)plugin->GetInterface(1);
	if (iface != NULL && iface->start != NULL)
		iface->start(NULL);
}

static void OnFriendSelectPluginLoaded(Plugin *plugin)
{
	if (plugin == NULL)
		OnFriendSelectSelected(-1);
}

/* Sub-plugin loaders triggered after sysmodule load finishes (0x81001892 / 1CD2 / 207E / 23B0) */
static void CbLoadImplPlugin(SceInt32 kind, SceInt32 result, void *userData)
{
	(void)kind;
	(void)userData;
	if (result != SCE_OK) {
		FinishDialogWithError(result);
		return;
	}

	char rcoPath[128];
	sce_paf_memset(rcoPath, 0, sizeof(rcoPath));
	if (SceCommonDialogMain_1DE9E1A7(rcoPath, sizeof(rcoPath),
					 "np_message_dialog_impl_plugin.rco", 1) < 0) {
		FinishDialogWithError(-1);
		return;
	}

	Plugin::InitParam initParam;
	initParam.name = "np_message_dialog_impl_plugin";
	initParam.caller_name = "np_message_dialog_plugin";
	initParam.resource_file = rcoPath;
	initParam.init_func = SceNpMessageDialogPlugin_30A03EE4;
	initParam.start_func = SceNpMessageDialogPlugin_47DA49AB;
	initParam.stop_func = SceNpMessageDialogPlugin_618894C6;
	initParam.exit_func = SceNpMessageDialogPlugin_C80065AA;
	s_activeSubPluginKind = NP_MSG_SUBPLUGIN_IMPL;
	Plugin::LoadAsync(initParam, OnImplPluginLoaded, Plugin::LoadUnloadOption_None);
}

static void CbLoadFriendSelect(SceInt32 kind, SceInt32 result, void *userData)
{
	(void)kind;
	(void)userData;
	if (result != SCE_OK) {
		OnFriendSelectSelected(result);
		return;
	}
	if (s_abortHandled) {
		OnFriendSelectSelected(SCE_COMMON_DIALOG_RESULT_ABORTED);
		return;
	}

	s_selectedRecipients.clear();
	s_excludedRecipients.clear();
	sce_paf_memset(s_bridgeSelectedArray, 0, sizeof(s_bridgeSelectedArray));
	sce_paf_memset(&s_friendSelectBridge, 0, sizeof(s_friendSelectBridge));
	s_friendSelectBridge.maxSelectable = SCE_NP_MESSAGE_DIALOG_MAX_RECIPIENTS;
	s_friendSelectBridge.selectedList = s_bridgeSelectedArray;

	SceUInt32 bgPacked = GetDialogBgColor();
	{
		SceInt32 ret = SCE_OK;
		NpMessageDialogApiScope scope("CbLoadFriendSelect", ret);
		CommonDialogNpMessageParam *work = scope.work();
		if (ret == SCE_OK && work != NULL && work->param.sendParam != NULL) {
			if (work->param.sendParam->npIdsCount > 0 &&
			    work->param.sendParam->npIdsCount <= SCE_NP_MESSAGE_DIALOG_MAX_RECIPIENTS) {
				s_friendSelectBridge.maxSelectable =
					work->param.sendParam->npIdsCount;
			}
		}
	}

	Plugin::InitParam initParam;
	initParam.name = "friend_select_plugin";
	initParam.caller_name = "np_message_dialog_plugin";
	initParam.resource_file = "vs0:data/external/cdlg/friend_select_plugin.rco";
	initParam.set_param_func = FriendSelectSetParam;
	initParam.init_func = FriendSelectInit;
	initParam.start_func = FriendSelectStart;
	initParam.stop_func = FriendSelectStop;
	initParam.exit_func = FriendSelectExit;
	initParam.arguments["mode"] = Plugin::Argument((int32_t)1);
	initParam.arguments["bg_color"] = Plugin::Argument((int32_t)bgPacked);
	initParam.arguments["multi_data"] =
		Plugin::Argument((int32_t)(uintptr_t)&s_friendSelectBridge);
	initParam.arguments["sort"] = Plugin::Argument((int32_t)0);
	initParam.notify_callback = OnFriendSelectNotify;
	initParam.draw_priority = 70;
	s_activeSubPluginKind = NP_MSG_SUBPLUGIN_FRIEND_SELECT;
	Plugin::LoadAsync(initParam, OnFriendSelectPluginLoaded, Plugin::LoadUnloadOption_None);
}

static void CbContactsListPluginLoaded(SceInt32 kind, SceInt32 result, void *userData)
{
	(void)kind;
	(void)userData;
	if (result != SCE_OK) {
		OnContactsListSelected(result);
		return;
	}

	Plugin::InitParam initParam;
	initParam.name = "contacts_list_plugin";
	initParam.caller_name = "np_message_dialog_plugin";
	initParam.resource_file = "vs0:data/external/cdlg/contacts_list_plugin.rco";
	initParam.init_func = SceNpMessageContacts_0212231C;
	initParam.start_func = SceNpMessageContacts_812F9D28;
	initParam.stop_func = SceNpMessageContacts_88E9872C;
	initParam.exit_func = SceNpMessageContacts_92636117;
	s_activeSubPluginKind = NP_MSG_SUBPLUGIN_CONTACTS;
	Plugin::LoadAsync(initParam, OnContactsPluginLoaded, Plugin::LoadUnloadOption_None);
}

static void CbPartyMemberListPluginLoaded(SceInt32 kind, SceInt32 result, void *userData)
{
	(void)kind;
	(void)userData;
	if (result != SCE_OK) {
		OnPartyMemberListSelected(result);
		return;
	}

	Plugin::InitParam initParam;
	initParam.name = "party_memberlist_plugin";
	initParam.caller_name = "np_message_dialog_plugin";
	initParam.resource_file = "vs0:data/external/cdlg/party_member_list_plugin.rco";
	initParam.init_func = ScePartyMemberListPlugin_948AF6E3;
	initParam.start_func = ScePartyMemberListPlugin_8DA476F3;
	initParam.stop_func = ScePartyMemberListPlugin_CA3A2524;
	initParam.exit_func = ScePartyMemberListPlugin_852B695D;
	s_activeSubPluginKind = NP_MSG_SUBPLUGIN_PARTY_MEMBERS;
	Plugin::LoadAsync(initParam, OnPartyPluginLoaded, Plugin::LoadUnloadOption_None);
}

static void OnUpdate(void *userData)
{
	(void)userData;
	if (s_abortHandled)
		return;
	if (SceCommonDialogMain_75F10F83(COMMON_DIALOG_TYPE_NP_MESSAGE)) {
		s_abortHandled = true;
		SceNpMessageDialogResult abortRes;
		sce_paf_memset(&abortRes, 0, sizeof(abortRes));
		abortRes.result = SCE_COMMON_DIALOG_RESULT_ABORTED;
		SetDialogResult(&abortRes);

		Plugin *contactsPlug = Plugin::Find("contacts_list_plugin");
		if (contactsPlug != NULL) {
			ContactsListInterface *iface =
				(ContactsListInterface *)contactsPlug->GetInterface(1);
			if (iface != NULL && iface->abort != NULL)
				iface->abort();
			Plugin::UnloadAsync("contacts_list_plugin", OnUnloadContactsPlugin,
					    Plugin::LoadUnloadOption_None);
			return;
		}
		Plugin *partyPlug = Plugin::Find("party_memberlist_plugin");
		if (partyPlug != NULL) {
			PartyMemberListInterface *iface =
				(PartyMemberListInterface *)partyPlug->GetInterface(1);
			if (iface != NULL && iface->abort != NULL)
				iface->abort();
			Plugin::UnloadAsync("party_memberlist_plugin", OnUnloadPartyPlugin,
					    Plugin::LoadUnloadOption_None);
			return;
		}
		Plugin *friendPlug = Plugin::Find("friend_select_plugin");
		if (friendPlug != NULL) {
			FriendSelectInterface *iface =
				(FriendSelectInterface *)friendPlug->GetInterface(1);
			if (iface != NULL && iface->abort != NULL)
				iface->abort();
			Plugin::UnloadAsync("friend_select_plugin", OnUnloadFriendSelectPlugin,
					    Plugin::LoadUnloadOption_None);
			return;
		}
		UnloadImplPluginIfLoaded();
	}
}

static void npMessagePluginInit(Plugin *plugin)
{
	(void)plugin;
	job::JobQueue::Option opt;
	opt.priority = 0x100000FB;
	opt.stackSize = 0x4000;
	opt.numThreads = 1;
	s_pluginLoadQueue = new job::JobQueue("ScePsmDialogPluginLoadQueue", &opt);
	s_abortHandled = false;
	s_activeSubPluginKind = 0;

	if (Framework::Instance() != NULL && Framework::Instance()->GetMode() == 5) {
		sceSysmoduleLoadModuleInternalWithArg(NP_MSG_SYSMOD_BASE_A, 0, NULL, 16, NULL);
		sceSysmoduleLoadModuleInternalWithArg(NP_MSG_SYSMOD_BASE_B, 0, NULL, 16, NULL);
		sceSysmoduleLoadModuleInternalWithArg(NP_MSG_SYSMOD_BASE_C, 0, NULL, 16, NULL);
		static NpMessageBxcAllocator s_bxcAllocator;
		ScebXCe_EB4E6C8D(&s_bxcAllocator, 0);
		ScebXCe_EF4AF9F9(0, 0);
		InitNpUtilityWithAllocator((void *)sce_paf_malloc, (void *)sce_paf_free);
	}
}

static void npMessagePluginStart(Plugin *plugin)
{
	(void)plugin;
	Plugin *selfPlugin = Plugin::Find("np_message_dialog_plugin");
	if (selfPlugin != NULL) {
		SceInt32 drawPriority = GetDrawPriority();
		SceUInt32 bgPacked = GetDialogBgColor();
		Plugin::PageOpenParam openParam;
		openParam.overwrite_draw_priority = drawPriority;
		ui::Scene *bgPage = selfPlugin->PageOpen(IDParam(kBgPageHash), openParam);
		if (bgPage != NULL) {
			ui::Widget *bgPlane = bgPage->FindChild(IDParam(kBgPlaneHash), 0);
			if (bgPlane != NULL) {
				math::v4 color(
					(float)(bgPacked & 0xFFu) / 255.0f,
					(float)((bgPacked >> 8) & 0xFFu) / 255.0f,
					(float)((bgPacked >> 16) & 0xFFu) / 255.0f,
					(float)((bgPacked >> 24) & 0xFFu) / 255.0f);
				bgPlane->SetColor(color);
			}
		}
	}
	(void)GetDialogStatus();
	common::MainThreadCallList::Register(OnUpdate, NULL);
	EnqueueSubPluginJob(NP_MSG_OP_LOAD_IMPL, CbLoadImplPlugin);
}

static void npMessagePluginStop(Plugin *plugin)
{
	(void)plugin;
	common::MainThreadCallList::Unregister(OnUpdate, NULL);
}

static void npMessagePluginExit(Plugin *plugin)
{
	(void)plugin;
	if (Framework::Instance() != NULL && Framework::Instance()->GetMode() == 5) {
		SceInt32 termRet = TermNpUtilityCore();
		ScebXCe_2ECC8276(termRet);
		sceSysmoduleUnloadModuleInternalWithArg(NP_MSG_SYSMOD_BASE_A, 0, NULL, 0, NULL);
		sceSysmoduleUnloadModuleInternalWithArg(NP_MSG_SYSMOD_BASE_B, 0, NULL, 0, NULL);
		sceSysmoduleUnloadModuleInternalWithArg(NP_MSG_SYSMOD_BASE_C, 0, NULL, 0, NULL);
	}
	if (s_pluginLoadQueue != NULL) {
		s_pluginLoadQueue->CancelAllItems();
		s_pluginLoadQueue->WaitEmpty();
		delete s_pluginLoadQueue;
		s_pluginLoadQueue = NULL;
	}
}

static void npMessagePluginSetParam(Plugin::InitParam2 *param)
{
	if (param == NULL)
		return;
	param->draw_priority = GetDrawPriority();
}
