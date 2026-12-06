/*
 * SceNpMessageDialogPlugin (vs0:sys/external/libcdlg_np_message.suprx):
 * launcher and sub-plugin orchestrator for NP Message Dialog.
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <sysmodule/sysmodule.h>
#include <common_dialog.h>
#include <np/np_message.h>
#include <np_message_dialog.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <math/ngp/v4.h>
#include <framework.h>
#include <plugin.h>
#include <module/module.h>
#include <versatileparam/idparam.h>
#include <common/main_thread_call_list.h>
#include <widget/w_scene.h>
#include "../../../../sys/internal/usermode/src/bXCe/bxce_internal.h"
#include "../../../../sys/internal/usermode/src/friend_select/friend_select_internal.h"
#include "../../../app/common/src/np/np_community/np_community.h"
#include "../../../app/common/src/np/np_message_contacts/np_message_contacts.h"
#include "../../../app/common/src/party_member_list_plugin/party_member_list.h"
#include "np_message_dialog_plugin.h"

extern "C" {
#include "../../../paf/src/std/stdc++/atexit.h"

/* SceAppMgrUser */
int sceAppMgrAppDataMount(int id, char *mountPoint);
int sceAppMgrUmount(const char *mountPoint);

/* SceNpMessageDialogPlugin (np_message_dialog_impl.suprx) */
void SceNpMessageDialogPlugin_30A03EE4(paf::Plugin *plugin);
void SceNpMessageDialogPlugin_C80065AA(paf::Plugin *plugin);
void SceNpMessageDialogPlugin_618894C6(paf::Plugin *plugin);
void SceNpMessageDialogPlugin_47DA49AB(paf::Plugin *plugin);
}

using namespace paf;

namespace paf {
template <>
inline __attribute__((always_inline)) list<SceNpId, allocator<SceNpId> >::~list()
{
	if (head != NULL) {
		_Node *cur = head->next;
		while (cur != head) {
			_Node *next = cur->next;
			destroy(&cur->value);
			operator delete(cur);
			cur = next;
		}
		operator delete(head);
	}
}
}

extern "C" void *__dso_handle;
void *__dso_handle;

extern "C" void (*__start__Zpreinit_array[])(void);
extern "C" void (*__stop__Zpreinit_array[])(void);
extern "C" void (*__start__Zinit_array[])(void);
extern "C" void (*__stop__Zinit_array[])(void);

const char paf::s_empty_name[] = "";

#define SCE_APPMGR_ERROR_ALREADY_MOUNTED	(-2139095037)	/* 0x80800003 */
#define NP_MSG_APPDATA_MOUNT_FRIENDS_DB		101
#define NP_MSG_LIST_DRAW_PRIORITY		70
#define NP_MSG_BG_PAGE_HASH			0x9573096Eu
#define NP_MSG_BG_PLANE_HASH			0x80F87C88u

/* contacts_list_plugin interface */
struct ContactsListParam {
	ContactsListParam()
		: reserved(0), type(0), mode(0)
	{
		sce_paf_memset(&npId, 0, sizeof(npId));
		option = 0;
		selected = NULL;
		reservedTail[0] = 0;
		reservedTail[1] = 0;
		reservedTail[2] = 0;
		reservedTail[3] = 0;
	}

	SceInt64 reserved;
	string title;
	SceInt32 type;
	SceInt32 mode;
	SceNpId npId;
	SceInt32 option;
	void (*selected)(SceInt32 result, SceInt32 status, const SceNpId *npId);
	SceInt32 reservedTail[4];
};

struct ContactsListInterface {
	void (*open)(ContactsListParam *param);
};

/* party_memberlist_plugin interface */
struct PartyMemberListEntry {
	SceInt32 reserved;
	SceNpId npId;
};

struct PartyMemberListSelection {
	SceInt32 type;
	SceUInt32 maxNum;
	SceUInt32 num;
	PartyMemberListEntry *entries;
};

struct PartyMemberListParam {
	PartyMemberListParam()
		: type(0), mode(0), sort(0), selected(NULL),
		  reservedA(0), reservedB(0), selection(NULL)
	{
	}

	SceInt32 type;
	SceInt32 mode;
	SceInt32 sort;
	void (*selected)(SceInt32 result, SceInt32 status, const PartyMemberListSelection *selection);
	SceInt32 reservedA;
	SceInt32 reservedB;
	PartyMemberListSelection *selection;
};

struct PartyMemberListInterface {
	void (*open)(PartyMemberListParam *param);
};

/* bXCe allocator forwarding to PAF's heap when running in framework mode 5 */
class PafBxceAllocator : public bXCe::MemAllocator {
public:
	PafBxceAllocator() {}
	virtual ~PafBxceAllocator() {}

	virtual void *allocate(size_t size, void *userData)
	{
		(void)userData;
		return sce_paf_malloc(size);
	}

	virtual void deallocate(void *ptr, void *userData)
	{
		(void)userData;
		sce_paf_free(ptr);
	}
};

__attribute__((noinline)) static int loadSysmoduleInternalWithArg(SceUInt32 id, SceSize args,
								  void *argp, SceUInt32 flags,
								  int *status)
{
	SysmoduleUserOpt opt;
	opt.flags = flags;
	opt.status = status;
	return sceSysmoduleLoadModuleInternalWithArg(id, args, argp, &opt);
}

__attribute__((noinline)) static int unloadSysmoduleInternalWithArg(SceUInt32 id, SceSize args,
								    void *argp, SceUInt32 flags,
								    int *status)
{
	SysmoduleUserOpt opt;
	opt.flags = flags;
	opt.status = status;
	return sceSysmoduleUnloadModuleInternalWithArg(id, args, argp, &opt);
}

static bool s_abortHandled = false;
static job::JobQueue *s_pluginLoadQueue = NULL;
static Plugin::ModuleInterface s_moduleInterface;
static FriendSelectMultiExternalParam s_friendSelectMultiParam;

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
static void EnqueueLoadImplPlugin(void);
static void EnqueueUnloadImplPlugin(void);
static void EnqueueLoadContactsList(void);
static void EnqueueUnloadContactsList(void);
static void EnqueueLoadPartyMemberList(void);
static void EnqueueUnloadPartyMemberList(void);
static void EnqueueLoadFriendSelect(void);
static void EnqueueUnloadFriendSelect(void);
static void OnUpdate(void *userData);
static void OnImplPluginUnloaded(const char *name);
static void OnContactsListUnloaded(const char *name);
static void OnPartyMemberListUnloaded(const char *name);
static void OnFriendSelectUnloaded(const char *name);
static void CbLoadImplPlugin(SceInt32 result, common::SharedPtr<job::JobItem> item, void *userData);
static void CbUnloadImplPlugin(SceInt32 result, common::SharedPtr<job::JobItem> item, void *userData);
static void CbLoadContactsList(SceInt32 result, common::SharedPtr<job::JobItem> item, void *userData);
static void CbUnloadContactsList(SceInt32 result, common::SharedPtr<job::JobItem> item, void *userData);
static void CbLoadPartyMemberList(SceInt32 result, common::SharedPtr<job::JobItem> item, void *userData);
static void CbUnloadPartyMemberList(SceInt32 result, common::SharedPtr<job::JobItem> item, void *userData);
static void CbLoadFriendSelect(SceInt32 result, common::SharedPtr<job::JobItem> item, void *userData);
static void CbUnloadFriendSelect(SceInt32 result, common::SharedPtr<job::JobItem> item, void *userData);
static void CbPartyMemberListPluginLoaded(Plugin *plugin);
static void OnContactsListPluginLoaded(Plugin *plugin);
static void OnImplPluginLoaded(Plugin *plugin);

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

	Module *module = *(Module *const *)argp;
	s_moduleInterface.set_param_func = npMessagePluginSetParam;
	s_moduleInterface.init_func = npMessagePluginInit;
	s_moduleInterface.start_func = npMessagePluginStart;
	s_moduleInterface.stop_func = npMessagePluginStop;
	s_moduleInterface.exit_func = npMessagePluginExit;
	module->SetInterface(0, &s_moduleInterface);
}

static void npMessageDialogTerm(void)
{
	__cxa_finalize(&__dso_handle);
}

static void npMessagePluginInit(Plugin *plugin)
{
	(void)plugin;
	job::JobQueue::Option opt;
	opt.priority = 0x100000FB;
	opt.stackSize = 0x4000;
	opt.numThreads = 1;
	s_pluginLoadQueue = new job::JobQueue("ScePsmDialogPluginLoadQueue", &opt);

	if (Framework::Instance()->GetMode() == 5) {
		loadSysmoduleInternalWithArg(SCE_SYSMODULE_INTERNAL_BXCE, 0, NULL, 16, NULL);
		loadSysmoduleInternalWithArg(SCE_SYSMODULE_INTERNAL_SQLITE_VSH, 0, NULL, 16, NULL);
		loadSysmoduleInternalWithArg(SCE_SYSMODULE_INTERNAL_DBUTIL, 0, NULL, 16, NULL);
		static PafBxceAllocator s_bxceAllocator;
		ScebXCe_EB4E6C8D(&s_bxceAllocator, NULL);
		ScebXCe_EF4AF9F9(0, NULL);
		npCommunityInitWithAllocator(sce_paf_malloc, sce_paf_free);
	}
}

static void EnqueueLoadImplPlugin(void)
{
	sce_paf_printf_dummy();
	ScePsmJobPluginLoad *job = new ScePsmJobPluginLoad(NP_MSG_JOB_LOAD_IMPL);
	common::SharedPtr<job::JobItem> item(job);
	job->SetCallback(CbLoadImplPlugin, NULL);
	job->SetSelf(item);
	s_pluginLoadQueue->Enqueue(item);
}

static SceCommonDialogColor GetDialogBgColor(void)
{
	SceCommonDialogColor color;
	SceInt32 ret = SCE_OK;
	NpMessageDialogApiScope scope("GetDialogBgColor", ret);
	CommonDialogNpMessageParam *work = scope.work();
	if (ret == SCE_OK && work != NULL)
		color = work->bgColor;
	return color;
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

static void npMessagePluginStart(Plugin *plugin)
{
	(void)plugin;
	Plugin *selfPlugin = Plugin::Find("np_message_dialog_plugin");
	if (selfPlugin != NULL) {
		SceInt32 drawPriority = GetDrawPriority();
		SceCommonDialogColor bgColor = GetDialogBgColor();
		Plugin::PageOpenParam openParam;
		openParam.overwrite_draw_priority = drawPriority;
		ui::Scene *bgPage = selfPlugin->PageOpen(IDParam(s_empty_name, NP_MSG_BG_PAGE_HASH), openParam);
		if (bgPage != NULL) {
			ScePafWidget_0253DC9C(bgPage, true);
			ui::Widget *bgPlane = bgPage->FindChild(IDParam(s_empty_name, NP_MSG_BG_PLANE_HASH), 0);
			if (bgPlane != NULL) {
				math::v4 color(
					(float)bgColor.r / 255.0f,
					(float)bgColor.g / 255.0f,
					(float)bgColor.b / 255.0f,
					(float)bgColor.a / 255.0f);
				bgPlane->SetColor(color);
			}
		}
	}
	EnqueueLoadImplPlugin();
	common::MainThreadCallList::Register(OnUpdate, NULL);
}

static void npMessagePluginStop(Plugin *plugin)
{
	if (Plugin::Find("np_message_dialog_impl_plugin") != NULL)
		Plugin::UnloadAsync("np_message_dialog_impl_plugin", OnImplPluginUnloaded, 0);
	plugin->PageCloseAll();
}

static void npMessagePluginExit(Plugin *plugin)
{
	(void)plugin;
	if (Framework::Instance()->GetMode() == 5) {
		npCommunityTerm();
		ScebXCe_2ECC8276();
		unloadSysmoduleInternalWithArg(SCE_SYSMODULE_INTERNAL_BXCE, 0, NULL, 0, NULL);
		unloadSysmoduleInternalWithArg(SCE_SYSMODULE_INTERNAL_SQLITE_VSH, 0, NULL, 0, NULL);
		unloadSysmoduleInternalWithArg(SCE_SYSMODULE_INTERNAL_DBUTIL, 0, NULL, 0, NULL);
	}
	if (s_pluginLoadQueue != NULL) {
		s_pluginLoadQueue->CancelAllItems();
		s_pluginLoadQueue->WaitEmpty();
		delete s_pluginLoadQueue;
	}
}

static void npMessagePluginSetParam(Plugin::InitParam2 *param)
{
	(void)param;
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
		status = work->dialogStatus;
	return status;
}

static void SetResult(SceNpMessageDialogResult newResult)
{
	SceInt32 ret = SCE_OK;
	NpMessageDialogApiScope scope("SetResult", ret);
	CommonDialogNpMessageParam *work = scope.work();
	if (ret == SCE_OK && work != NULL) {
		sce_paf_memset(&work->result, 0, sizeof(work->result));
		work->result.mode = work->param.mode;
		work->result.type = work->param.type;
		work->result.userdata = work->param.userData;
		work->result.messageEntry = newResult.messageEntry;
		work->result.userAction = newResult.userAction;
		work->result.result = newResult.result;
	}
}

static void EnqueueLoadPartyMemberList(void)
{
	ScePsmJobPluginLoad *job = new ScePsmJobPluginLoad(NP_MSG_JOB_LOAD_PARTY_MEMBERS);
	common::SharedPtr<job::JobItem> item(job);
	job->SetCallback(CbLoadPartyMemberList, NULL);
	job->SetSelf(item);
	s_pluginLoadQueue->Enqueue(item);
}

static void EnqueueUnloadPartyMemberList(void)
{
	ScePsmJobPluginLoad *job = new ScePsmJobPluginLoad(NP_MSG_JOB_UNLOAD_PARTY_MEMBERS);
	common::SharedPtr<job::JobItem> item(job);
	job->SetCallback(CbUnloadPartyMemberList, NULL);
	job->SetSelf(item);
	s_pluginLoadQueue->Enqueue(item);
}

static void OnPartyMemberListUnloaded(const char *name)
{
	(void)name;
	EnqueueUnloadPartyMemberList();
}

static void OnPartyMemberListSelected(SceInt32 result, SceInt32 status,
				      const PartyMemberListSelection *selection)
{
	SceInt32 ret = SCE_OK;
	NpMessageDialogApiScope scope("OnPartyMemberListSelected", ret);
	CommonDialogNpMessageParam *work = scope.work();
	if (ret == SCE_OK && work != NULL) {
		if ((status | result) == 0 && selection != NULL) {
			for (SceUInt32 i = 0; i < selection->num; ++i) {
				for (SceInt32 j = 0; j < SCE_NP_MESSAGE_DIALOG_MAX_RECIPIENTS; ++j) {
					if (sce_paf_strncasecmp(work->sendNpIds[j].handle.data,
								selection->entries[i].npId.handle.data,
								sizeof(work->sendNpIds[j].handle.data)) == 0)
						break;
					if (work->sendNpIds[j].handle.data[0] == '\0') {
						sce_paf_memcpy(&work->sendNpIds[j],
							       &selection->entries[i].npId,
							       sizeof(SceNpId));
						sce_paf_memcpy(work->sendNpIds[j].opt, "x", 1);
						break;
					}
				}
			}
		}
		if (Plugin::Find("party_memberlist_plugin") != NULL)
			Plugin::UnloadAsync("party_memberlist_plugin", OnPartyMemberListUnloaded, 0);
	}
}

static void OnImplPluginNotify(int32_t status, void *userdata)
{
	(void)status;
	(void)userdata;
	if (Plugin::Find("np_message_dialog_impl_plugin") != NULL)
		Plugin::UnloadAsync("np_message_dialog_impl_plugin", OnImplPluginUnloaded, 0);
}

static void EnqueueUnloadContactsList(void)
{
	ScePsmJobPluginLoad *job = new ScePsmJobPluginLoad(NP_MSG_JOB_UNLOAD_CONTACTS);
	common::SharedPtr<job::JobItem> item(job);
	job->SetCallback(CbUnloadContactsList, NULL);
	job->SetSelf(item);
	s_pluginLoadQueue->Enqueue(item);
}

static void OnContactsListUnloaded(const char *name)
{
	(void)name;
	EnqueueUnloadContactsList();
}

static void OnContactsListSelected(SceInt32 result, SceInt32 status, const SceNpId *npId)
{
	SceInt32 ret = SCE_OK;
	NpMessageDialogApiScope scope("OnContactsListSelected", ret);
	CommonDialogNpMessageParam *work = scope.work();
	if (ret == SCE_OK && work != NULL) {
		if ((status | result) == 0) {
			SceNpId picked;
			sce_paf_memcpy(&picked, npId, sizeof(SceNpId));
			for (SceInt32 j = 0; j < SCE_NP_MESSAGE_DIALOG_MAX_RECIPIENTS; ++j) {
				if (sce_paf_strncmp(work->sendNpIds[j].handle.data,
						    picked.handle.data,
						    sizeof(work->sendNpIds[j].handle.data)) == 0)
					break;
				if (work->sendNpIds[j].handle.data[0] == '\0') {
					sce_paf_memcpy(&work->sendNpIds[j], &picked, sizeof(SceNpId));
					sce_paf_memcpy(work->sendNpIds[j].opt, "x", 1);
					break;
				}
			}
		}
		if (Plugin::Find("contacts_list_plugin") != NULL)
			Plugin::UnloadAsync("contacts_list_plugin", OnContactsListUnloaded, 0);
	}
}

static void OnContactsListPluginLoaded(Plugin *plugin)
{
	if (s_abortHandled) {
		if (Plugin::Find("contacts_list_plugin") != NULL)
			Plugin::UnloadAsync("contacts_list_plugin", OnContactsListUnloaded, 0);
		if (Plugin::Find("np_message_dialog_impl_plugin") != NULL)
			Plugin::UnloadAsync("np_message_dialog_impl_plugin", OnImplPluginUnloaded, 0);
	}
	ContactsListParam param;
	if (GetDialogStatus() == NP_MSG_STATUS_CONTACTS_LIST)
		param.option = 4;
	if (plugin != NULL) {
		ContactsListInterface *iface = (ContactsListInterface *)plugin->GetInterface(1);
		if (iface != NULL) {
			param.selected = OnContactsListSelected;
			param.type = 3;
			param.mode = 1;
			iface->open(&param);
		}
	}
}

static void OnImplPluginLoaded(Plugin *plugin)
{
	(void)plugin;
	if (s_abortHandled) {
		if (Plugin::Find("contacts_list_plugin") != NULL)
			Plugin::UnloadAsync("contacts_list_plugin", OnContactsListUnloaded, 0);
		if (Plugin::Find("np_message_dialog_impl_plugin") != NULL)
			Plugin::UnloadAsync("np_message_dialog_impl_plugin", OnImplPluginUnloaded, 0);
	}
}

static void EnqueueUnloadImplPlugin(void)
{
	ScePsmJobPluginLoad *job = new ScePsmJobPluginLoad(NP_MSG_JOB_UNLOAD_IMPL);
	common::SharedPtr<job::JobItem> item(job);
	job->SetCallback(CbUnloadImplPlugin, NULL);
	job->SetSelf(item);
	s_pluginLoadQueue->Enqueue(item);
}

static void OnImplPluginUnloaded(const char *name)
{
	(void)name;
	EnqueueUnloadImplPlugin();
}

static void EnqueueLoadContactsList(void)
{
	ScePsmJobPluginLoad *job = new ScePsmJobPluginLoad(NP_MSG_JOB_LOAD_CONTACTS);
	common::SharedPtr<job::JobItem> item(job);
	job->SetCallback(CbLoadContactsList, NULL);
	job->SetSelf(item);
	s_pluginLoadQueue->Enqueue(item);
}

static void EnqueueLoadFriendSelect(void)
{
	ScePsmJobPluginLoad *job = new ScePsmJobPluginLoad(NP_MSG_JOB_LOAD_FRIEND_SELECT);
	common::SharedPtr<job::JobItem> item(job);
	job->SetCallback(CbLoadFriendSelect, NULL);
	job->SetSelf(item);
	s_pluginLoadQueue->Enqueue(item);
}

static void EnqueueUnloadFriendSelect(void)
{
	ScePsmJobPluginLoad *job = new ScePsmJobPluginLoad(NP_MSG_JOB_UNLOAD_FRIEND_SELECT);
	common::SharedPtr<job::JobItem> item(job);
	job->SetCallback(CbUnloadFriendSelect, NULL);
	job->SetSelf(item);
	s_pluginLoadQueue->Enqueue(item);
}

static void OnFriendSelectUnloaded(const char *name)
{
	(void)name;
	EnqueueUnloadFriendSelect();
}

static void OnFriendSelectSelected(int32_t status, void *userdata)
{
	(void)userdata;
	SceInt32 ret = SCE_OK;
	NpMessageDialogApiScope scope("OnFriendSelectSelected", ret);
	CommonDialogNpMessageParam *work = scope.work();
	if (ret == SCE_OK && work != NULL) {
		if (status == 0) {
			for (list<SceNpId>::iterator it = s_friendSelectMultiParam.selectedList.begin();
			     it != s_friendSelectMultiParam.selectedList.end(); ++it) {
				for (SceInt32 j = 0; j < SCE_NP_MESSAGE_DIALOG_MAX_RECIPIENTS; ++j) {
					if (sce_paf_strncmp(work->sendNpIds[j].handle.data,
							    it->handle.data,
							    sizeof(work->sendNpIds[j].handle.data)) == 0)
						break;
					if (work->sendNpIds[j].handle.data[0] == '\0') {
						sce_paf_memcpy(&work->sendNpIds[j], &(*it), sizeof(SceNpId));
						sce_paf_memcpy(work->sendNpIds[j].opt, "x", 1);
						break;
					}
				}
			}
		}
		if (Plugin::Find("friend_select_plugin") != NULL)
			Plugin::UnloadAsync("friend_select_plugin", OnFriendSelectUnloaded, 0);
	}
}

static void OnUpdate(void *userData)
{
	(void)userData;
	if (SceCommonDialogMain_75F10F83(COMMON_DIALOG_TYPE_NP_MESSAGE) && !s_abortHandled) {
		s_abortHandled = true;
		common::MainThreadCallList::Unregister(OnUpdate, NULL);
		SceNpMessageDialogResult abortRes;
		sce_paf_memset(&abortRes, 0, sizeof(abortRes));
		abortRes.result = SCE_COMMON_DIALOG_RESULT_ABORTED;
		SetResult(abortRes);
		if (Plugin::Find("contacts_list_plugin") != NULL)
			Plugin::UnloadAsync("contacts_list_plugin", OnContactsListUnloaded, 0);
		if (Plugin::Find("np_message_dialog_impl_plugin") != NULL)
			Plugin::UnloadAsync("np_message_dialog_impl_plugin", OnImplPluginUnloaded, 0);
	}
}

static void CbLoadPartyMemberList(SceInt32 result, common::SharedPtr<job::JobItem> item, void *userData)
{
	(void)result;
	(void)userData;
	static_cast<ScePsmJobPluginLoad *>(item.get())->ReleaseSelf();

	Plugin::InitParam initParam;
	initParam.name = "party_memberlist_plugin";
	initParam.resource_file = "vs0:data/external/cdlg/party_member_list_plugin.rco";
	initParam.caller_name = "np_message_dialog_plugin";
	initParam.init_func = ScePartyMemberListPlugin_948AF6E3;
	initParam.start_func = ScePartyMemberListPlugin_8DA476F3;
	initParam.stop_func = ScePartyMemberListPlugin_CA3A2524;
	initParam.exit_func = ScePartyMemberListPlugin_852B695D;
	initParam.draw_priority = NP_MSG_LIST_DRAW_PRIORITY;
	Plugin::LoadAsync(initParam, CbPartyMemberListPluginLoaded, 0);
}

static void CbPartyMemberListPluginLoaded(Plugin *plugin)
{
	if (plugin == NULL)
		return;
	PartyMemberListParam param;
	PartyMemberListInterface *iface = (PartyMemberListInterface *)plugin->GetInterface(1);
	if (iface == NULL)
		return;

	PartyMemberListSelection selection;
	PartyMemberListEntry entries[SCE_NP_MESSAGE_DIALOG_MAX_RECIPIENTS];
	sce_paf_memset(&selection, 0, sizeof(selection));
	selection.type = 1;
	selection.maxNum = SCE_NP_MESSAGE_DIALOG_MAX_RECIPIENTS;
	selection.num = 0;
	selection.entries = entries;

	{
		SceInt32 ret = SCE_OK;
		NpMessageDialogApiScope scope("CbPartyMemberListPluginLoaded", ret);
		CommonDialogNpMessageParam *work = scope.work();
		if (ret == SCE_OK && work != NULL) {
			SceSize maxCount = work->param.sendParam->userSelectableNpIdsCount;
			selection.maxNum = (maxCount != 0) ? maxCount : SCE_NP_MESSAGE_DIALOG_MAX_RECIPIENTS;
			selection.num = work->sendNpIdCount;
			for (SceUInt32 i = 0; i < work->sendNpIdCount; ++i)
				sce_paf_memcpy(&entries[i].npId, &work->sendNpIds[i], sizeof(SceNpId));
		}
	}

	param.type = 1;
	param.mode = 1;
	param.sort = 1;
	param.selected = OnPartyMemberListSelected;
	param.selection = &selection;
	iface->open(&param);
}

static void CbUnloadPartyMemberList(SceInt32 result, common::SharedPtr<job::JobItem> item, void *userData)
{
	(void)result;
	(void)userData;
	static_cast<ScePsmJobPluginLoad *>(item.get())->ReleaseSelf();

	if (s_abortHandled) {
		common::MainThreadCallList::Unregister(OnUpdate, NULL);
		SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_NP_MESSAGE);
		SceNpMessageDialogResult abortRes;
		sce_paf_memset(&abortRes, 0, sizeof(abortRes));
		abortRes.result = SCE_COMMON_DIALOG_RESULT_ABORTED;
		SetResult(abortRes);
	} else {
		EnqueueLoadImplPlugin();
	}
}

static void CbLoadImplPlugin(SceInt32 result, common::SharedPtr<job::JobItem> item, void *userData)
{
	(void)result;
	(void)userData;
	static_cast<ScePsmJobPluginLoad *>(item.get())->ReleaseSelf();

	if (s_abortHandled) {
		EnqueueUnloadImplPlugin();
		return;
	}
	char rcoPath[128];
	if (SceCommonDialogMain_1DE9E1A7(rcoPath, sizeof(rcoPath),
					 "np_message_dialog_impl_plugin.rco", 1) < 0)
		return;

	Plugin::InitParam initParam;
	initParam.name = "np_message_dialog_impl_plugin";
	initParam.resource_file = rcoPath;
	initParam.caller_name = "np_message_dialog_plugin";
	initParam.init_func = SceNpMessageDialogPlugin_30A03EE4;
	initParam.start_func = SceNpMessageDialogPlugin_C80065AA;
	initParam.stop_func = SceNpMessageDialogPlugin_618894C6;
	initParam.exit_func = SceNpMessageDialogPlugin_47DA49AB;
	initParam.notify_callback = OnImplPluginNotify;
	initParam.draw_priority = GetDrawPriority() - 10;
	Plugin::LoadAsync(initParam, OnImplPluginLoaded, 0);
}

static void CbUnloadImplPlugin(SceInt32 result, common::SharedPtr<job::JobItem> item, void *userData)
{
	(void)result;
	(void)userData;
	static_cast<ScePsmJobPluginLoad *>(item.get())->ReleaseSelf();

	if (s_abortHandled) {
		common::MainThreadCallList::Unregister(OnUpdate, NULL);
		SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_NP_MESSAGE);
		SceNpMessageDialogResult abortRes;
		sce_paf_memset(&abortRes, 0, sizeof(abortRes));
		abortRes.result = SCE_COMMON_DIALOG_RESULT_ABORTED;
		SetResult(abortRes);
		return;
	}
	if (GetDialogMode() == SCE_NP_MESSAGE_DIALOG_MODE_MESSAGE_SEND) {
		if (GetDialogStatus() == NP_MSG_STATUS_FRIEND_SELECT)
			EnqueueLoadFriendSelect();
		if (GetDialogStatus() == NP_MSG_STATUS_CONTACTS_LIST)
			EnqueueLoadContactsList();
		if (GetDialogStatus() == NP_MSG_STATUS_PARTY_MEMBER_LIST)
			EnqueueLoadPartyMemberList();
		if (GetDialogStatus() == NP_MSG_STATUS_DONE) {
			common::MainThreadCallList::Unregister(OnUpdate, NULL);
			SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_NP_MESSAGE);
		}
	} else {
		common::MainThreadCallList::Unregister(OnUpdate, NULL);
		SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_NP_MESSAGE);
	}
}

static void CbLoadContactsList(SceInt32 result, common::SharedPtr<job::JobItem> item, void *userData)
{
	(void)result;
	(void)userData;
	static_cast<ScePsmJobPluginLoad *>(item.get())->ReleaseSelf();

	if (s_abortHandled) {
		EnqueueUnloadContactsList();
		return;
	}
	Plugin::InitParam initParam;
	initParam.name = "contacts_list_plugin";
	initParam.resource_file = "vs0:data/external/cdlg/contacts_list_plugin.rco";
	initParam.caller_name = "np_message_dialog_plugin";
	initParam.init_func = SceNpMessageContacts_0212231C;
	initParam.start_func = SceNpMessageContacts_812F9D28;
	initParam.stop_func = SceNpMessageContacts_92636117;
	initParam.exit_func = SceNpMessageContacts_88E9872C;
	initParam.draw_priority = NP_MSG_LIST_DRAW_PRIORITY;
	Plugin::LoadAsync(initParam, OnContactsListPluginLoaded, 0);
}

static void CbUnloadContactsList(SceInt32 result, common::SharedPtr<job::JobItem> item, void *userData)
{
	(void)result;
	(void)userData;
	static_cast<ScePsmJobPluginLoad *>(item.get())->ReleaseSelf();

	if (s_abortHandled) {
		common::MainThreadCallList::Unregister(OnUpdate, NULL);
		SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_NP_MESSAGE);
		SceNpMessageDialogResult abortRes;
		sce_paf_memset(&abortRes, 0, sizeof(abortRes));
		abortRes.result = SCE_COMMON_DIALOG_RESULT_ABORTED;
		SetResult(abortRes);
	} else {
		EnqueueLoadImplPlugin();
	}
}

static void CbLoadFriendSelect(SceInt32 result, common::SharedPtr<job::JobItem> item, void *userData)
{
	(void)result;
	(void)userData;
	static_cast<ScePsmJobPluginLoad *>(item.get())->ReleaseSelf();

	if (s_abortHandled) {
		EnqueueUnloadFriendSelect();
		return;
	}

	s_friendSelectMultiParam.existingList.clear();
	s_friendSelectMultiParam.selectedList.clear();

	SceUInt32 maxNum = SCE_NP_MESSAGE_DIALOG_MAX_RECIPIENTS;
	{
		SceInt32 ret = SCE_OK;
		NpMessageDialogApiScope scope("CbLoadFriendSelect", ret);
		CommonDialogNpMessageParam *work = scope.work();
		if (ret == SCE_OK && work != NULL) {
			SceSize maxCount = work->param.sendParam->userSelectableNpIdsCount;
			if (maxCount != 0)
				maxNum = maxCount;
			for (SceUInt32 i = 0; i < work->sendNpIdCount; ++i)
				s_friendSelectMultiParam.existingList.push_front(work->sendNpIds[i]);
		}
	}
	s_friendSelectMultiParam.maxTotal = maxNum;

	Plugin::InitParam initParam;
	initParam.name = "friend_select_plugin";
	initParam.resource_file = "vs0:data/external/cdlg/friend_select_plugin.rco";
	initParam.caller_name = "np_message_dialog_plugin";
	initParam.set_param_func = FriendSelectSetParam;
	initParam.init_func = FriendSelectInit;
	initParam.start_func = FriendSelectStart;
	initParam.stop_func = FriendSelectStop;
	initParam.exit_func = FriendSelectExit;
	initParam.notify_callback = OnFriendSelectSelected;
	initParam.draw_priority = NP_MSG_LIST_DRAW_PRIORITY;
	initParam.arguments[string("mode")] = Plugin::Argument(1);
	initParam.arguments[string("multi_data")] = Plugin::Argument((int32_t)&s_friendSelectMultiParam);
	initParam.arguments[string("sort")] = Plugin::Argument(1);
	Plugin::LoadAsync(initParam, NULL, 0);
}

static void CbUnloadFriendSelect(SceInt32 result, common::SharedPtr<job::JobItem> item, void *userData)
{
	(void)result;
	(void)userData;
	static_cast<ScePsmJobPluginLoad *>(item.get())->ReleaseSelf();

	if (s_abortHandled) {
		common::MainThreadCallList::Unregister(OnUpdate, NULL);
		SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_NP_MESSAGE);
		SceNpMessageDialogResult abortRes;
		sce_paf_memset(&abortRes, 0, sizeof(abortRes));
		abortRes.result = SCE_COMMON_DIALOG_RESULT_ABORTED;
		SetResult(abortRes);
	} else {
		EnqueueLoadImplPlugin();
	}
}

ScePsmJobPluginLoad::ScePsmJobPluginLoad(SceInt32 kind)
	: common::SlotJobItem("ScePsmJobPluginLoad", NULL)
	, m_kind(kind)
	, m_succeeded(false)
	, m_self()
{
}

ScePsmJobPluginLoad::~ScePsmJobPluginLoad()
{
}

void ScePsmJobPluginLoad::Cancel()
{
}

void ScePsmJobPluginLoad::SetCallback(NpMessagePluginLoadCallback callback, void *userData)
{
	m_callback = callback;
	m_userData = userData;
}

void ScePsmJobPluginLoad::InvokeCallback(SceInt32 result)
{
	if (m_callback != NULL)
		m_callback(result, m_self, m_userData);
}

void ScePsmJobPluginLoad::SetSelf(const common::SharedPtr<job::JobItem> &self)
{
	m_self = self;
}

SceInt32 ScePsmJobPluginLoad::ReleaseSelf()
{
	m_self.reset();
	return 0;
}

bool ScePsmJobPluginLoad::ExecuteLoadUnload(SceInt32 kind)
{
	SceUInt32 loadFlags = 0;
	if (Framework::Instance()->GetMode() == 5)
		loadFlags = 16;

	switch (kind) {
	case NP_MSG_JOB_LOAD_IMPL:
		if (loadSysmoduleInternalWithArg(SCE_SYSMODULE_INTERNAL_NP_MESSAGE_DIALOG_IMPL,
						 0, NULL, loadFlags, NULL) < 0)
			return false;
		break;
	case NP_MSG_JOB_UNLOAD_IMPL:
		if (unloadSysmoduleInternalWithArg(SCE_SYSMODULE_INTERNAL_NP_MESSAGE_DIALOG_IMPL,
						   0, NULL, 0, NULL) < 0)
			return false;
		break;
	case NP_MSG_JOB_LOAD_CONTACTS: {
		if (loadSysmoduleInternalWithArg(SCE_SYSMODULE_INTERNAL_DB_RECOVERY_UTILITY,
						 0, NULL, loadFlags, NULL) < 0 ||
		    loadSysmoduleInternalWithArg(SCE_SYSMODULE_INTERNAL_NP_MESSAGE_CONTACTS,
						 0, NULL, loadFlags, NULL) < 0)
			return false;
		string dbPath;
		char mountPoint[16];
		sce_paf_memset(mountPoint, 0, sizeof(mountPoint));
		int ret = sceAppMgrAppDataMount(NP_MSG_APPDATA_MOUNT_FRIENDS_DB, mountPoint);
		if (ret < 0 && ret != SCE_APPMGR_ERROR_ALREADY_MOUNTED)
			return false;
		dbPath = mountPoint;
		dbPath += "/database/friends.db";
		SceNpMessageContacts_017D299D();
		SceNpMessageContacts_3E7B69AE(dbPath.c_str());
		SceNpMessageContacts_E5E42852();
		SceNpMessageContacts_2117B92A();
		break;
	}
	case NP_MSG_JOB_UNLOAD_CONTACTS: {
		SceNpMessageContacts_FA2CA5A5();
		SceNpMessageContacts_44B59B98();
		SceNpMessageContacts_C157920F();
		SceNpMessageContacts_21B462D1();
		char mountPoint[16];
		sce_paf_memset(mountPoint, 0, sizeof(mountPoint));
		sceAppMgrAppDataMount(NP_MSG_APPDATA_MOUNT_FRIENDS_DB, mountPoint);
		sceAppMgrUmount(mountPoint);
		if (unloadSysmoduleInternalWithArg(SCE_SYSMODULE_INTERNAL_NP_MESSAGE_CONTACTS,
						   0, NULL, 0, NULL) < 0 ||
		    unloadSysmoduleInternalWithArg(SCE_SYSMODULE_INTERNAL_DB_RECOVERY_UTILITY,
						   0, NULL, 0, NULL) < 0)
			return false;
		break;
	}
	case NP_MSG_JOB_LOAD_PARTY_MEMBERS:
		if (loadSysmoduleInternalWithArg(SCE_SYSMODULE_INTERNAL_PARTY_MEMBER_LIST,
						 0, NULL, loadFlags, NULL) < 0)
			return false;
		break;
	case NP_MSG_JOB_UNLOAD_PARTY_MEMBERS:
		if (unloadSysmoduleInternalWithArg(SCE_SYSMODULE_INTERNAL_PARTY_MEMBER_LIST,
						   0, NULL, 0, NULL) < 0)
			return false;
		break;
	default:
		break;
	}
	return true;
}

SceInt32 ScePsmJobPluginLoad::Run()
{
	m_succeeded = ExecuteLoadUnload(m_kind);
	return 0;
}

void ScePsmJobPluginLoad::Finish(SceInt32 result)
{
	InvokeCallback(result);
}
