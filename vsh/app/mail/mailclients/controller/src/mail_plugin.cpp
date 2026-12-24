/*
 * MailPlugin implementation (0x81035F58..0x81036CC4).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <appmgr.h>
#include <kernel/sysmodule.h>
#include <apputil.h>
#include <net/net.h>
#include <system/system.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <framework.h>
#include <common/main_thread_call_list.h>
#include <graphics/graphmem/graphmem.h>
#include "vsh/cdlg/src/friendlist_dialog/fl_common.h"
#include "controller/include/mail_plugin.h"
#include "np/np_community/np_community.h"
#include "vsh/cdlg/src/psn_mail_dialog/src/msg_api/np_community_ext.h"
#include "controller/include/mail_tasks.h"
#include "manager/include/account.h"
#include "manager/include/avatar_cache_helper.h"
#include "manager/include/image_surface_pool.h"
#include "common/include/mail_types.h"

extern "C" {

int32_t sceKernelGetThreadId();
int32_t sceNetTerm();
int32_t sceNetCtlInit();
int32_t sceNetCtlTerm();
int32_t sceHttpInit(uint32_t poolSize);
int32_t sceHttpTerm();
int32_t sceSslInit(uint32_t poolSize);
int32_t sceSslTerm();
int32_t sceNpTerm();
int32_t sceNpBasicInit(const void *opt);
int32_t sceNpBasicTerm();
int32_t SceNpActivityNet_348268A0(void *(*allocFn)(size_t), void (*freeFn)(void *));
int32_t SceNpActivityNet_2351D75A();
int32_t ScebXCe_EF4AF9F9(int32_t argA, int32_t argB);
int32_t ScebXCe_2ECC8276();
int32_t SceNpWebApi_A11FBA1A(int32_t poolSize, void *mem, const char *name);
int32_t SceNpWebApi_66CEC1A6(int32_t libCtxId);
int32_t SceNpWebApi_4699EF17(const void *commId, const void *passphrase);
int32_t sceAppUtilShutdown();
int32_t sceAppUtilPhotoMount();
int32_t sceAppUtilPhotoUmount();
int32_t sceRegMgrGetKeyInt(const char *category, const char *name, int32_t *buf);
int32_t sceAppMgrGetAppParam(char *param);
int32_t sceAppMgrReceiveEventNum(int32_t *num);
int32_t sceNetCheckDialogGetStatus();
int32_t sceNetCheckDialogAbort();
}

/* Donor / external module functions */
void arlGraphicsInit(int32_t mode);
void arlGraphicsTerm();

using namespace paf;
using namespace paf::common;

namespace mail {

static const char *s_npCommIdStr = "NPXS10014_00";
static const uint8_t s_npCommPassphrase[128] = {
	0xa7, 0x33, 0x98, 0xbf, 0xe9, 0x4a, 0x56, 0x13, 0xe2, 0xc4, 0x2d, 0x6c, 0xda, 0x07, 0xa4, 0xc3,
	0xbc, 0xc8, 0xea, 0x5f, 0xd1, 0x36, 0x05, 0x01, 0xd2, 0x9b, 0xec, 0xbd, 0x8a, 0x29, 0x81, 0x20,
	0x14, 0xe2, 0x64, 0xbe, 0x5f, 0x52, 0x23, 0x9f, 0x07, 0xfe, 0xdb, 0x37, 0xb5, 0xc4, 0x70, 0xa5,
	0xe3, 0x6b, 0x0a, 0x5f, 0xfc, 0x49, 0x89, 0xd1, 0x65, 0xf4, 0xee, 0xf1, 0x23, 0x26, 0x26, 0x5a,
	0x20, 0x9b, 0xfe, 0xa9, 0x8a, 0xba, 0x0f, 0x4f, 0xfb, 0x89, 0xc4, 0x9a, 0x67, 0x3d, 0xd4, 0xd1,
	0x8f, 0xc0, 0x26, 0x47, 0x7c, 0xcf, 0x7d, 0x96, 0x8f, 0x58, 0xe7, 0x7f, 0x43, 0x27, 0xa2, 0x04,
	0x4f, 0xe6, 0xc2, 0xa0, 0x52, 0xe1, 0x4a, 0xca, 0x3f, 0xda, 0x12, 0xbc, 0xd4, 0x81, 0x35, 0x45,
	0xe5, 0x57, 0xe7, 0x5b, 0xf2, 0x09, 0xe5, 0xac, 0x88, 0x2b, 0x45, 0xb7, 0x67, 0xe1, 0xf5, 0x04
};

MailPlugin::MailPlugin(Plugin *plugin)
	: m_plugin(plugin)
	, m_account()
	, m_eventMgr()
	, m_mailRequestMgr()
	, m_sessionRequestMgr()
	, m_gameDataRequestMgr()
	, m_addressMap(NULL)
	, m_networkMgr()
	, m_receiveTaskMgr(NULL)
	, m_sendTaskMgr(NULL)
	, m_searchTaskMgr(NULL)
	, m_miscTaskMgr(NULL)
	, m_dialogMgr(NULL)
	, m_viewStack(NULL)
	, m_voiceMgr()
	, m_asmInfoCache()
	, m_mainThreadId(0)
	, m_appParams()
	, m_dateFormat(0)
	, m_isEnterCircle(false)
	, m_avatarPoolMem(NULL)
	, m_avatarSurfacePool(NULL)
	, m_isChatRestricted(false)
{
}

MailPlugin::~MailPlugin()
{
}

int32_t MailPlugin::Initialize()
{
	m_mainThreadId = sceKernelGetThreadId();
	arlGraphicsInit(0);

	if (sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_BXCE) < 0)
		return MAIL_ERROR_GENERIC;
	if (sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_SQLITE_VSH) < 0)
		return MAIL_ERROR_GENERIC;
	if (sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_DBUTIL) < 0)
		return MAIL_ERROR_GENERIC;
	if (sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_NP_ACTIVITY_NET) < 0)
		return MAIL_ERROR_GENERIC;
	if (sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_ACTIVITY_DB) < 0)
		return MAIL_ERROR_GENERIC;
	if (sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_DB_RECOVERY_UTILITY) < 0)
		return MAIL_ERROR_GENERIC;
	if (sceSysmoduleLoadModule(SCE_SYSMODULE_NET) < 0)
		return MAIL_ERROR_GENERIC;
	if (sceSysmoduleLoadModule(SCE_SYSMODULE_HTTPS) < 0)
		return MAIL_ERROR_GENERIC;
	if (sceSysmoduleLoadModule(SCE_SYSMODULE_NP) < 0)
		return MAIL_ERROR_GENERIC;
	if (sceSysmoduleLoadModule(SCE_SYSMODULE_NP_UTILITY) < 0)
		return MAIL_ERROR_GENERIC;
	if (sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_COMMON_GUI_DIALOG) < 0)
		return MAIL_ERROR_GENERIC;
	if (sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_JPEG_ENC_ARM) < 0)
		return MAIL_ERROR_GENERIC;
	if (sceSysmoduleLoadModule(SCE_SYSMODULE_SHUTTER_SOUND) < 0)
		return MAIL_ERROR_GENERIC;
	if (sceSysmoduleLoadModule(SCE_SYSMODULE_PHOTO_EXPORT) < 0)
		return MAIL_ERROR_GENERIC;
	if (sceSysmoduleLoadModule(SCE_SYSMODULE_NP_BASIC) < 0)
		return MAIL_ERROR_GENERIC;
	if (sceSysmoduleLoadModule(SCE_SYSMODULE_VOICE) < 0)
		return MAIL_ERROR_GENERIC;
	if (sceSysmoduleLoadModule(SCE_SYSMODULE_SSL) < 0)
		return MAIL_ERROR_GENERIC;
	if (sceSysmoduleLoadModule(SCE_SYSMODULE_NP_WEBAPI) < 0)
		return MAIL_ERROR_GENERIC;

	SceNetInitParam netParam;
	netParam.memory = m_netMem;
	netParam.size = sizeof(m_netMem);
	netParam.flags = 0;
	if (sceNetInit(&netParam) < 0) return MAIL_ERROR_GENERIC;
	if (sceNetCtlInit() < 0) return MAIL_ERROR_GENERIC;
	if (sceHttpInit(0x20000u) < 0) return MAIL_ERROR_GENERIC;
	if (sceSslInit(0x50000u) < 0) return MAIL_ERROR_GENERIC;
	if (sceNpInit(NULL, NULL) < 0) return MAIL_ERROR_GENERIC;
	if (SceNpActivityNet_348268A0(sce_paf_malloc, sce_paf_free) < 0) return MAIL_ERROR_GENERIC;
	if (npCommunityInitWithMem(sizeof(m_npCommunityMem), m_npCommunityMem) < 0) return MAIL_ERROR_GENERIC;
	if (sceNpBasicInit(NULL) < 0) return MAIL_ERROR_GENERIC;
	if (ScebXCe_EF4AF9F9(0, 0) < 0) return MAIL_ERROR_GENERIC;

	uint8_t commId[16];
	uint8_t passphrase[128];
	sce_paf_memset(commId, 0, sizeof(commId));
	sce_paf_memcpy(commId, s_npCommIdStr, 13);
	sce_paf_memset(passphrase, 0, sizeof(passphrase));
	sce_paf_memcpy(passphrase, s_npCommPassphrase, sizeof(passphrase));

	m_webApiLibCtxId = SceNpWebApi_A11FBA1A(0x4000, m_webApiMem, "SceMessages");
	if (m_webApiLibCtxId < 0) return MAIL_ERROR_GENERIC;
	if (SceNpWebApi_4699EF17(commId, passphrase) < 0) return MAIL_ERROR_GENERIC;

	SceAppUtilInitParam appUtilInit;
	SceAppUtilBootParam appUtilBoot;
	sce_paf_memset(&appUtilInit, 0, sizeof(appUtilInit));
	sce_paf_memset(&appUtilBoot, 0, sizeof(appUtilBoot));
	sceAppUtilInit(&appUtilInit, &appUtilBoot);
	sceAppUtilPhotoMount();

	int32_t regRet = sceRegMgrGetKeyInt("/CONFIG/DATE", "date_format", &m_dateFormat);
	if (regRet < 0) {
		ReportRegError(regRet, 1);
		return MAIL_ERROR_GENERIC;
	}

	if ((ScePafMisc_C51EF81D() & 1) != 0)
		m_isEnterCircle = true;

	int32_t evRet = m_eventMgr.StartThread();
	if (evRet != 0)
		return evRet;

	m_addressMap = new AddressMap();
	if (m_addressMap == NULL) return MAIL_ERROR_GENERIC;
	m_addressMap->AddRef();
	m_eventMgr.AddObserver(m_addressMap);

	m_networkMgr.Initialize();

	m_receiveTaskMgr = new TaskManager("SceGrpMsgReceiveTaskManager",
					   "SceGrpMsgReceiveTaskList",
					   "SceGrpMsgReceiveTaskList");
	if (m_receiveTaskMgr == NULL) return MAIL_ERROR_GENERIC;
	m_receiveTaskMgr->AddRef();
	m_receiveTaskMgr->StartThread();

	m_sendTaskMgr = new TaskManager("SceGrpMsgSendTaskListManager",
					"SceGrpMsgSendTaskList",
					"SceGrpMsgSendTaskList");
	if (m_sendTaskMgr == NULL) return MAIL_ERROR_GENERIC;
	m_sendTaskMgr->AddRef();
	m_sendTaskMgr->StartThread();

	m_searchTaskMgr = new TaskManager("SceGrpMsgSearchTaskManager",
					  "SceGrpMsgSearchTaskList",
					  "SceGrpMsgSearchTaskList");
	if (m_searchTaskMgr == NULL) return MAIL_ERROR_GENERIC;
	m_searchTaskMgr->AddRef();
	m_searchTaskMgr->StartThread();

	m_miscTaskMgr = new TaskManager("SceGrpMsgMiscTaskManager",
					"SceGrpMsgMiscTaskList",
					"SceGrpMsgMiscTaskList");
	if (m_miscTaskMgr == NULL) return MAIL_ERROR_GENERIC;
	m_miscTaskMgr->AddRef();
	m_miscTaskMgr->StartThread();

	m_dialogMgr = new DialogManager();
	if (m_dialogMgr == NULL) return MAIL_ERROR_GENERIC;
	m_dialogMgr->AddRef();
	m_dialogMgr->Initialize();

	m_viewStack = new ViewStack();
	if (m_viewStack == NULL) return MAIL_ERROR_GENERIC;
	m_viewStack->AddRef();
	m_viewStack->Initialize();

	m_imagePool = new ImageSurfacePool();
	m_imagePool->AddRef();
	if (m_imagePool->Initialize() != 0) return MAIL_ERROR_GENERIC;

	m_avatarPoolMem = paf::GraphMem::AllocOSMemory(
		paf::GraphMem::DeviceType_SystemMemory, 0x100000,
		"SceGrpMsgAvatarSurfacePoolMem", NULL);
	if (m_avatarPoolMem == NULL) return MAIL_ERROR_GENERIC;

	m_avatarSurfacePool = new paf::graph::SurfacePool(
		m_avatarPoolMem, 0x100000, "SceGrpMsgAvatarSurfacePool",
		NULL, paf::graph::SurfacePool::MemoryType_Normal);
	if (m_avatarSurfacePool == NULL) return MAIL_ERROR_GENERIC;

	if (fl_dlg::FriendsImageCacheManager::Initialize(NULL, NULL, NULL, m_avatarSurfacePool) != 0)
		return MAIL_ERROR_GENERIC;

	m_avatarCacheHelper = new AvatarCacheHelper();
	m_avatarCacheHelper->AddRef();
	m_avatarCacheHelper->TrimCacheIfNeeded();

	if (FriendSelectTask::Submit(0, true, intrusive_ptr<RefObj>(NULL), 0) != 0)
		return MAIL_ERROR_GENERIC;

	if (m_voiceMgr.Initialize() != 0)
		return MAIL_ERROR_GENERIC;

	m_asmInfoCache.m_limit = 100;
	MainThreadCallList::Register(OnMainThreadLoopCallback, this);
	MainThreadCallList::Register(OnMainThreadTickCallback, this);
	return 0;
}

int32_t MailPlugin::Finalize()
{
	MainThreadCallList::Unregister(OnMainThreadLoopCallback, this);
	MainThreadCallList::Unregister(OnMainThreadTickCallback, this);

	fl_dlg::CloseFriendsSystem();
	fl_dlg::TermFriendsDcnClient();
	m_avatarCacheHelper->Release();
	m_avatarCacheHelper = NULL;

	fl_dlg::FriendsImageCacheManager::Terminate();
	if (m_avatarSurfacePool != NULL)
		delete m_avatarSurfacePool;
	m_avatarSurfacePool = NULL;
	paf::GraphMem::FreeOSMemory(paf::GraphMem::DeviceType_SystemMemory, m_avatarPoolMem);
	m_avatarPoolMem = NULL;

	m_imagePool->Finalize();
	m_imagePool->Release();
	m_imagePool = NULL;

	m_eventMgr.ClearObservers();
	m_viewStack->Finalize();
	m_viewStack->Release();
	m_viewStack = NULL;

	m_dialogMgr->Finalize();
	m_dialogMgr->Release();
	m_dialogMgr = NULL;

	m_receiveTaskMgr->StopThread();
	m_receiveTaskMgr->Release();
	m_receiveTaskMgr = NULL;

	m_sendTaskMgr->StopThread();
	m_sendTaskMgr->Release();
	m_sendTaskMgr = NULL;

	m_searchTaskMgr->StopThread();
	m_searchTaskMgr->Release();
	m_searchTaskMgr = NULL;

	m_miscTaskMgr->StopThread();
	m_miscTaskMgr->Release();
	m_miscTaskMgr = NULL;

	m_mailRequestMgr.Finalize();
	m_sessionRequestMgr.Finalize();
	m_gameDataRequestMgr.Finalize();
	m_networkMgr.Finalize();

	m_addressMap->Release();
	m_addressMap = NULL;

	m_eventMgr.StopThread();
	m_voiceMgr.Finalize();

	sceAppUtilPhotoUmount();
	sceAppUtilShutdown();
	ScebXCe_2ECC8276();
	npCommunityTerm();
	SceNpActivityNet_2351D75A();
	sceNpTerm();
	sceNpBasicTerm();
	sceSslTerm();
	sceHttpTerm();
	sceNetCtlTerm();
	sceNetTerm();
	SceNpWebApi_66CEC1A6(m_webApiLibCtxId);
	m_webApiLibCtxId = 0;

	if (sceSysmoduleUnloadModule(SCE_SYSMODULE_PHOTO_EXPORT) < 0)
		return MAIL_ERROR_GENERIC;
	if (sceSysmoduleUnloadModule(SCE_SYSMODULE_SHUTTER_SOUND) < 0)
		return MAIL_ERROR_GENERIC;
	if (sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_JPEG_ENC_ARM) < 0)
		return MAIL_ERROR_GENERIC;
	if (sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_COMMON_GUI_DIALOG) < 0)
		return MAIL_ERROR_GENERIC;
	if (sceSysmoduleUnloadModule(SCE_SYSMODULE_NP_UTILITY) < 0)
		return MAIL_ERROR_GENERIC;
	if (sceSysmoduleUnloadModule(SCE_SYSMODULE_NP) < 0)
		return MAIL_ERROR_GENERIC;
	if (sceSysmoduleUnloadModule(SCE_SYSMODULE_HTTPS) < 0)
		return MAIL_ERROR_GENERIC;
	if (sceSysmoduleUnloadModule(SCE_SYSMODULE_NET) < 0)
		return MAIL_ERROR_GENERIC;
	if (sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_DB_RECOVERY_UTILITY) < 0)
		return MAIL_ERROR_GENERIC;
	if (sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_ACTIVITY_DB) < 0)
		return MAIL_ERROR_GENERIC;
	if (sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_NP_ACTIVITY_NET) < 0)
		return MAIL_ERROR_GENERIC;
	if (sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_DBUTIL) < 0)
		return MAIL_ERROR_GENERIC;
	if (sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_SQLITE_VSH) < 0)
		return MAIL_ERROR_GENERIC;
	if (sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_BXCE) < 0)
		return MAIL_ERROR_GENERIC;
	if (sceSysmoduleUnloadModule(SCE_SYSMODULE_NP_BASIC) < 0)
		return MAIL_ERROR_GENERIC;
	if (sceSysmoduleUnloadModule(SCE_SYSMODULE_VOICE) < 0)
		return MAIL_ERROR_GENERIC;
	if (sceSysmoduleUnloadModule(SCE_SYSMODULE_SSL) < 0)
		return MAIL_ERROR_GENERIC;

	int32_t ret = sceSysmoduleUnloadModule(SCE_SYSMODULE_NP_WEBAPI);
	if (ret < 0) return MAIL_ERROR_GENERIC;
	arlGraphicsTerm();
	return ret;
}

void MailPlugin::SetAccount(intrusive_ptr<Account> account)
{
	m_account = account;
}

intrusive_ptr<Account> MailPlugin::GetAccount()
{
	return m_account;
}

string MailPlugin::PopAppParam()
{
	if (m_appParams.size() == 0)
		return string();
	string front = m_appParams.front();
	m_appParams.pop_front();
	return front;
}

bool MailPlugin::IsMainThread() const
{
	return sceKernelGetThreadId() == m_mainThreadId;
}

bool MailPlugin::PollAppParams()
{
	char buf[1025];
	char lastParam[1025];
	int32_t ret;
	while (true) {
		sce_paf_memset(buf, 0, sizeof(buf));
		ret = sceAppMgrGetAppParam(buf);
		if (ret != 0)
			break;
		sce_paf_memset(lastParam, 0, sizeof(lastParam));
		sce_paf_strncpy(lastParam, buf, sce_paf_strlen(buf));
	}
	if (ret == APPMGR_ERROR_QUEUE_EMPTY) {
		lastParam[1024] = '\0';
		if (sce_paf_strlen(lastParam) != 0) {
			string paramStr(lastParam);
			m_appParams.push_back(paramStr);
			return true;
		}
	}
	return false;
}

void MailPlugin::OnMainThreadTick()
{
}

void MailPlugin::OnMainThreadTickCallback(void *userData)
{
	MailPlugin *self = (MailPlugin *)userData;
	self->OnMainThreadTick();
}

void MailPlugin::ProcessAppEvents()
{
	int32_t numEvents = 0;
	if (sceAppMgrReceiveEventNum(&numEvents) >= 0) {
		for (int32_t i = 0; i < numEvents; ++i) {
			SceAppMgrAppEvent appEvent;
			if (sceAppMgrReceiveEvent(&appEvent) < 0)
				break;
			if (appEvent.eventId == 0x20000004u) {
				if (PollAppParams()) {
					m_eventMgr.PostBgEvent(2, 0, 0, intrusive_ptr<RefObj>(NULL));
				}
			} else if (appEvent.eventId == 0x20000001u) {
				if (sceNetCheckDialogGetStatus() == 1)
					sceNetCheckDialogAbort();
				Framework::Instance()->RequestShutdown();
				return;
			} else if (appEvent.eventId == 0x10000003u) {
				m_eventMgr.PostBgEvent(1, 0, 0, intrusive_ptr<RefObj>(NULL));
			}
		}
	}
	m_eventMgr.DispatchMainEvents();
	m_networkMgr.CheckCallbacks();
}

void MailPlugin::OnMainThreadLoopCallback(void *userData)
{
	MailPlugin *self = (MailPlugin *)userData;
	self->ProcessAppEvents();
}

} /* namespace mail */
