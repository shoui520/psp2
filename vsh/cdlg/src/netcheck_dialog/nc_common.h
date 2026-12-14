/*
 * nc_common.h: internal types, constants, RCO resource hashes, error codes,
 * and cross-TU interfaces for SceNetCheckDialogPlugin
 * (vs0:sys/external/libcdlg_netcheck.suprx).
 */
#ifndef NETCHECK_DIALOG_NC_COMMON_H
#define NETCHECK_DIALOG_NC_COMMON_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <sceerror.h>
#include <common_dialog.h>
#include <netcheck_dialog.h>
#include <plugin.h>
#include <std/string.h>
#include <std/string>
#include <std/vector>
#include <common/shared_ptr.h>
#include <job/job.h>
#include <thread/thread.h>
#include <versatileparam/idparam.h>
#include <widget/core/widget.h>
#include <widget/core/handler.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <patch_chk_plugin.h>
#include "../cdlg_mgr/common_dialog_mgr.h"
#include "../cdlg_main/common_dialog_main.h"

/* =========================================================================
 * CommonDialog work-memory structures (exact 1664-byte layout matching cdlg_mgr)
 * ========================================================================= */

struct NetCheckDialogInitArg {
	SceUInt16 enabled[2];
	SceUInt16 useAgeRestriction;
	SceUInt16 cleared[2];
	SceUInt8 reserved[122];
};

struct CommonDialogNetCheckParam {
	SceNetCheckDialogParam param;
	NetCheckDialogInitArg initArg;
	SceNetCheckDialogPS3ConnectParam ps3ConnectParam;
	SceNetCheckDialogResult result;
	SceNetCheckDialogPS3ConnectInfo ps3ConnectInfo;
	SceUInt8 pluginState[44];
	SceCommonDialogColor bgColor;
	char apiName[64];
	SceNetAdhocctlGroupName groupName;
	SceNetCheckDialogAgeRestriction ageRestriction[SCE_NETCHECK_DIALOG_AGE_RESTRICTION_COUNT_MAX];
};

/* =========================================================================
 * Error codes
 * ========================================================================= */
#define NC_ERR_NO_MEMORY                -2147351425 /* 0x8002047F */
#define NC_ERR_PARAM                    -2146431999 /* 0x80100C01 */
#define NC_ERR_ADHOC_FAILED             -2146431998 /* 0x80100C02 */
#define NC_ERR_HTTP_MEM_SHORTAGE        -2146431997 /* 0x80100C03 */
#define NC_ERR_SSL_MEM_SHORTAGE         -2146431996 /* 0x80100C04 */
#define NC_ERR_NP_SIGNIN_CANCELED       -2146431995 /* 0x80100C05 */
#define NC_ERR_NP_OFFLINE               -2146431994 /* 0x80100C06 */
#define NC_ERR_INVALID_GROUP_NAME       -2146431993 /* 0x80100C07 */
#define NC_ERR_PSN_REQUIRED_UPDATE      -2146431991 /* 0x80100C09 */
#define NC_ERR_SIGNIN_EXT_CANCELED      -2146425598 /* 0x80102502 */
#define NC_ERR_NP_AGE_RESTRICTION       -2146417919 /* 0x80104301 */
#define NC_ERR_NET_CANCELED             -2143223517 /* 0x80410123 */
#define NC_ERR_NETCTL_NO_WIFI           -2143215346 /* 0x8041210E */
#define NC_ERR_NETCTL_NO_PS3            -2143215342 /* 0x80412112 */
#define NC_ERR_GAMEUPDATE_INVALID_ARG   -2143213565 /* 0x80412803 */
#define NC_ERR_IMPS_BUSY                -2141908733 /* 0x80551103 */
#define NC_ERR_IMPS_NOT_INIT            -2141908706 /* 0x8055111E */
#define NC_ERR_IMPS_CANCELED            -2141907693 /* 0x80551513 */
#define NC_ERR_IMPS_TIMEOUT             -2141904373 /* 0x8055220B */
#define NC_ERR_SIGNIN_USER_CANCEL       -2141876320 /* 0x80558FA0 */
#define NC_ERR_SYSUPCHK_CANCELED        -2145902583 /* 0x80182009 */

/* NetCtl/Adhoc/PS3/PSN resource IDs */
#define NC_MSG_DEFAULT_ERROR            0xC51AA4A4U
#define NC_MSG_ADHOC_WIFI_POWERSAVE     0x4F1234E4U
#define NC_MSG_ADHOC_CONNECTING         0x4C07677EU
#define NC_MSG_DISCONNECT_CONFIRM       0xDB05B3A9U
#define NC_MSG_PS3_ERROR_TITLE          0xA1EB3F2FU
#define NC_MSG_PS3_SEARCHING            0xB9650C36U
#define NC_MSG_PS3_CONNECTING           0xC42F213AU
#define NC_MSG_PSN_SIGNIN_PROMPT        0xA1C23453U
#define NC_BTN_CANCEL                   0xADCD9ADFU
#define NC_BTN_SIGNIN                   0x27B537BDU
#define NC_MSG_PSN_UPDATE_REQUIRED      0xC5C27BF9U
#define NC_MSG_IMPS_WAITING             0xCE443D25U
#define NC_MSG_SUBPLUGIN_WAIT           0x632B6733U

/* =========================================================================
 * External C / NID imports across Vita system libraries
 * ========================================================================= */
extern "C" {

/* SceLibKernel */
SceUInt32 SceLibKernel_9F793F84(void); /* sceKernelGetProcessSdkVersion */

/* SceAppMgr / SceAppMgrUser */
int sceAppMgrIsGameProgram(void);
int sceAppMgrIsNonGameProgram(void);
int sceAppMgrGetStatusByName(const char *name, void *status);
int sceAppMgrAppParamGetInt(SceUID pid, int paramId, int *outVal);
int sceAppMgrAppParamGetString(SceUID pid, int paramId, char *outStr, SceSize size);
int sceAppMgrSendNotificationRequest(const void *buf, int flag);

/* SceThreadmgr */
SceUID sceKernelGetProcessId(void);

/* SceSysmodule */
int sceSysmoduleLoadModuleInternal(SceUInt32 id);
int sceSysmoduleUnloadModuleInternal(SceUInt32 id);
int sceSysmoduleLoadModuleInternalWithArg(SceUInt32 id, SceSize args, void *argp,
					  SceUInt32 flags, int *outRes);
int sceSysmoduleUnloadModuleInternalWithArg(SceUInt32 id, SceSize args, void *argp,
					    SceUInt32 flags, int *outRes);

/* SceRegMgrForGame */
int sceRegMgrSystemParamGetInt(int id, int *buf);

/* SceNetInternal */
int SceNetInternal_0DFC23D6(SceUID pid, int flag, int reserved);
int SceNetInternal_55733320(int a, int b);
int SceNetInternal_BC192E05(void);

/* SceNetCtl (exact NIDs from 3.650.011-CEX.cmake) */
int SceNetCtl_0CC36330(int cid);
int SceNetCtl_1172C5FC(const void *info, int prio, int stackSize, const void *opt,
		       int flags, void *buf, const char *groupName);
int SceNetCtl_147B054C(int *outState);
int SceNetCtl_1581FABC(void *a);
int SceNetCtl_21AD7A46(void);
int SceNetCtl_27932A1B(void *outInfo);
int SceNetCtl_2B34DCCE(SceUInt64 *outTick);
int SceNetCtl_300E8877(int eventType, int *outCode);
int SceNetCtl_47980B9B(void *a);
int SceNetCtl_495CA1DB(void);
int SceNetCtl_54848654(const void *profile);
int SceNetCtl_5AD6CBE8(void *cb, void *arg, int *cid);
int SceNetCtl_67DE0C31(void *a);
int SceNetCtl_6A56FC3A(const void *ssidList, int count);
int SceNetCtl_6FFC4D4E(void *a);
int SceNetCtl_7118C99D(void *a);
int SceNetCtl_8E379B9C(int a);
int SceNetCtl_92EB6B1A(void *a, void *b, int *cid);
int SceNetCtl_9D96400C(void);
int SceNetCtl_A25FE027(void *cb, void *arg, int *cid);
int SceNetCtl_AB1462C5(int a);
int SceNetCtl_AC00BA34(int eventType, int *outCode);
int SceNetCtl_B26D07F3(void *a);
int SceNetCtl_BC0563A0(int a);
int SceNetCtl_C15740E9(int *outVal);
int SceNetCtl_C1677C65(const void *ssid);
int SceNetCtl_CCF30B92(int flag);
int SceNetCtl_CD188648(void);
int SceNetCtl_D315EE4F(void *a, SceUInt32 timeout);
int SceNetCtl_DD96DA85(void);
int SceNetCtl_E4B3142E(int a);
int SceNetCtl_E63C100B(int cid);
int SceNetCtl_E8E8DF18(void *a, void *b);
int SceNetCtl_E99EE305(int cid);
int SceNetCtl_ED43B79A(void *a);
int SceNetCtl_F081EFF9(void);
int SceNetCtl_FFDC123A(const void *commId, void *dst, SceSize len);

/* ScePspnetAdhoc */
int ScePspnetAdhoc_5C83C5C8(const void *groupName);
int ScePspnetAdhoc_A3EC45B9(int prio, int stackSize, const void *opt, int flags,
			    const char *nickname);
int ScePspnetAdhoc_F87F9518(const void *groupName, void *dst, SceSize len);

/* SceNpCommon */
int sceNpCommonGetNpEnviroment(char *buf);
int SceNpCommon_BBC13621(void);

/* SceNpManager */
int sceNpManagerGetAccountRegion(void *countryCode, int *langCode);
int sceNpManagerGetContentRatingFlag(int *isRestricted, int *age);
int SceNpManager_0E26EA86(int flags);
int SceNpManager_0F6AC47E(int reqHandle, int checkLevel, int cacheOpt,
			  int downloadOpt, int *outNeedsUpdate);
int SceNpManager_1796CD2E(void);
int SceNpManager_27112D01(void);
int SceNpManager_29C9B8A5(int reqHandle, int flags);
int SceNpManager_44DF26F5(int *outState);
int SceNpManager_4C5D2A19(void *outFlags);
int SceNpManager_63EF4853(int reqHandle, const char *loginId, const char *password);
int SceNpManager_7CE94530(int reqHandle, int flags, int *outRes);
int SceNpManager_80036A44(int reqHandle);
int SceNpManager_8D7981D4(void);
int SceNpManager_96534006(int reqHandle, int *outStatus);
int SceNpManager_997CD5A7(void);
int SceNpManager_A775A452(void);
int SceNpManager_B24FC028(int *outVal);
int SceNpManager_D157DC12(int reqType);
int SceNpManager_D1D191FB(int reqHandle);
int SceNpManager_D4180D28(void);
int SceNpManager_DDF30B0E(void *loginId, void *password, int flags);
int SceNpManager_EB16514C(int reqHandle);
int SceNpManager_F35CC917(int *outHandle, int flags);
int SceNpManager_FAEA7A73(void);

/* SceNpFriendPrivacyLevel */
int SceNpFriendPrivacyLevel_0DBE63D7(int ctxId);
int SceNpFriendPrivacyLevel_0FCF5624(int ctxId, int *outLevel);
int SceNpFriendPrivacyLevel_4FCC8C4F(void);
int SceNpFriendPrivacyLevel_553802EA(int *outCtxId);
int SceNpFriendPrivacyLevel_75AD3F62(int ctxId);
int SceNpFriendPrivacyLevel_9AB5E611(const void *allocators);
int SceNpFriendPrivacyLevel_CAE56596(int *outInit);
int SceNpFriendPrivacyLevel_FC331519(int ctxId, int level);

/* SceNpActivityNet */
int SceNpActivityNet_2351D75A(void);
int SceNpActivityNet_26B9D4A3(int *outInit);
int SceNpActivityNet_348268A0(void *(*allocFn)(SceSize), void (*freeFn)(void *));
int SceNpActivityNet_35B49CA4(int ctxId);
int SceNpActivityNet_42CFC0DE(int ctxId, int opt, const int *levels);
int SceNpActivityNet_48B5F8B3(int ctxId, int opt, int *outLevel);
int SceNpActivityNet_72346DA7(int ctxId);
int SceNpActivityNet_BE4CC2D1(int ctxId, int flag);
int SceNpActivityNet_F3586055(int ctxId);
int SceNpActivityNet_F8049E41(int *outCtxId);

} /* extern "C" */

/* =========================================================================
 * Forward declarations and cross-TU APIs
 * ========================================================================= */
namespace nc_dlg {

struct GameUpdateCacheInfo {
	SceUInt64 networkTick;
	SceInt32 status;
	SceUInt32 flags;
};

/* Callback interface for ModeRunner / ModeBase / WaitNpInitJob */
class NetCheckResultCallback {
public:
	virtual ~NetCheckResultCallback() {}
	virtual void OnResult(int result) = 0;
};

template <typename T>
class MemberResultCallback : public NetCheckResultCallback {
public:
	typedef void (T::*Method)(int);
	MemberResultCallback(T *obj, Method method)
		: m_obj(obj), m_method(method) {}
	virtual ~MemberResultCallback() {}
	virtual void OnResult(int result)
	{
		if (m_obj != NULL && m_method != NULL)
			(m_obj->*m_method)(result);
	}
private:
	T *m_obj;
	Method m_method;
};

/* Callback interface for NetCheckNetCtlMgr (0x81053E84) */
class NetCheckNetCtlCallback {
public:
	virtual ~NetCheckNetCtlCallback() {}
	virtual void OnEvent(int eventType, void *arg) = 0;
};

template <typename T>
class MemberNetCtlCallback : public NetCheckNetCtlCallback {
public:
	typedef void (T::*Method)(int, void *);
	MemberNetCtlCallback(T *obj, Method method)
		: m_obj(obj), m_method(method) {}
	virtual ~MemberNetCtlCallback() {}
	virtual void OnEvent(int eventType, void *arg)
	{
		if (m_obj != NULL && m_method != NULL)
			(m_obj->*m_method)(eventType, arg);
	}
private:
	T *m_obj;
	Method m_method;
};

class NetCheckModeRunner;

/* Main controller singleton (off_8105600C, 484 bytes) */
class SceNetCheckDialogCtrl {
public:
	SceNetCheckDialogCtrl();
	virtual ~SceNetCheckDialogCtrl();

	int StartMode(int mode);
	void OnModeFinished(int result);
	void RequestAbort();
	int GetResult(int *outResult);
	void EmptyHook();
	void DispatchAgeCheckCallback(int status);
	int PollNpStatus();
	void SetGroupName(const SceNetAdhocctlGroupName *groupName);
	void ScheduleCallback(void (*fn)(void *), void *arg);
	void DispatchScheduledCallback();

	static void OnParentalDialogClosed(int dialogId, int button, void *arg);

	NetCheckModeRunner *m_modeRunner;                       /* +4 */
	bool m_finished;                                        /* +8 */
	bool m_needNetCtlCheck;                                 /* +9 */
	bool m_needPatchCacheCheck;                             /* +10 */
	bool m_needImpsCheck;                                   /* +11 */
	bool m_aborted;                                         /* +12 */
	bool m_npEnvSupported1;                                 /* +13 */
	bool m_npEnvSupported2;                                 /* +14 */
	bool m_waitingAgeCheck;                                 /* +15 */
	int m_result;                                           /* +16 */
	NetCheckDialogInitArg m_initArg;                        /* +20..+151 */
	SceNetCheckDialogPS3ConnectParam m_ps3Param;            /* +152..+263 */
	SceNetCheckDialogPS3ConnectInfo m_ps3Info;              /* +264..+407 */
	SceNpCommunicationId m_npCommId;                        /* +408..+419 */
	const SceCommonDialogColor *m_bgColor;                  /* +420 */
	void (*m_ageCheckCallback)(int, void *);                /* +424 */
	void *m_ageCheckArg;                                    /* +428 */
	int m_psnResultCode;                                    /* +432 */
	int m_mode;                                             /* +436 */
	SceNetAdhocctlGroupName m_groupName;                    /* +440..+447 */
	SceUInt32 m_timeoutUs;                                  /* +448 */
	SceInt8 m_defaultAgeRestriction;                        /* +452 */
	SceInt32 m_ageRestrictionCount;                         /* +456 */
	const SceNetCheckDialogAgeRestriction *m_ageRestriction;/* +460 */
	bool m_useAgeRestriction;                               /* +464 */
	int m_parentalDialogId;                                 /* +468 */
	bool m_hasScheduledCb;                                  /* +472 */
	void (*m_scheduledCb)(void *);                          /* +476 */
	void *m_scheduledArg;                                   /* +480 */
};

extern SceNetCheckDialogCtrl *g_ctrl;
extern paf::Plugin *g_plugin;
extern int g_bgState;

/* Controller subsystem lifecycle (nc_dialog_ctrl.cpp) */
void CreateSubsystems(paf::Plugin *plugin);
void StopSubsystems();
void DestroySubsystems();

/* Dialog & GUI helpers (nc_gui_util.cpp) */
void GuiInit(paf::Plugin *plugin);
void GuiTerm();
paf::ui::Widget *GuiGetDialogPart(int dialogId, int partId);
void GuiCloseDialog(int dialogId);
int GuiOpenYesNoDialog(const paf::IDParam &msgId, CommonGuiDialogFunction fn, void *arg);
int GuiOpenWaitDialog(const paf::IDParam &msgId, CommonGuiDialogFunction fn,
		      int style, void *arg);
int GuiOpenCancelWaitDialog(const paf::IDParam &msgId, CommonGuiDialogFunction fn,
			    int style, void *arg);
int GuiOpenErrorDialog(const paf::IDParam &titleId, int errorCode,
		       CommonGuiDialogHandler *handler, int flags);
int GuiOpenTwoButtonDialog(const paf::IDParam &msgId, const paf::IDParam &btn1Id,
			   const paf::IDParam &btn2Id, CommonGuiDialogFunction fn, void *arg);
void GuiRequestBgOpen();
bool GuiIsBgPending();
void GuiOpenBackground(const paf::math::v4 &color, bool usePsnBg);
void GuiCloseBackground(bool usePsnBg);
int GuiShowParentalControlInfo(SceInt8 defaultAge,
			       const SceNetCheckDialogAgeRestriction *list,
			       SceInt32 count, CommonGuiDialogFunction fn, void *arg);
int CheckParentalControlAge(SceInt8 defaultAge,
			    const SceNetCheckDialogAgeRestriction *list,
			    SceInt32 count);
int ValidateAgeRestrictionParam(SceInt8 defaultAge,
				const SceNetCheckDialogAgeRestriction *list,
				SceInt32 count);
int FillPatchCheckAppParam(void *patchChkStartParam);
bool IsAppPatchCheckSupported();
bool ShouldRunPatchCheck();
bool IsPatchCacheValid(SceUInt64 cachedTick);
bool IsPatchStatusUpdateNeeded(const int *resultData);
int CheckPatchResultCacheUpdate(const int *resultData);
bool IsSdkAfter209();
bool IsSdkAtLeast355();
bool IsSdkAfter249();
int ValidateAdhocGroupName(const char *name);
void SendModeNotification(int mode);

/* Job manager, NetCtl/NP low-level wrappers & IMPS / ShellSvc (nc_imps_nchk.cpp) */
class NetCheckJobBase : public paf::job::JobItem {
public:
	NetCheckJobBase();
	virtual ~NetCheckJobBase();
	virtual int32_t Run() = 0;
	virtual void Finish(int32_t result);
	virtual int OnFinishResult(int result) { return result; }
};

class NetCheckCancelableJobBase : public NetCheckJobBase {
public:
	NetCheckCancelableJobBase();
	virtual ~NetCheckCancelableJobBase();
	virtual void Cancel();
	virtual int32_t Run();
};

class WaitNpInitJob : public NetCheckCancelableJobBase {
public:
	WaitNpInitJob() : NetCheckCancelableJobBase() {}
	virtual ~WaitNpInitJob() {}
	virtual int32_t Run();
	virtual int OnFinishResult(int result);
};

class GameUpdateJob : public paf::job::JobItem {
public:
	typedef void (*CallbackFn)(int result, GameUpdateCacheInfo info, void *userData);
	GameUpdateJob(CallbackFn cb, void *userData);
	virtual ~GameUpdateJob();
	virtual int32_t Run();
	virtual void Finish(int32_t result);
private:
	void *m_userData;                 /* +28 */
	GameUpdateCacheInfo m_cacheInfo;  /* +32..+47 */
	CallbackFn m_callback;            /* +48 */
};

void JobMgrCreate();
void JobMgrDestroy();
void JobMgrCancelAll();
void JobMgrEnqueue(NetCheckJobBase *job, NetCheckResultCallback *cb);
void JobMgrEnqueueCancelable(NetCheckCancelableJobBase *job, NetCheckResultCallback *cb);

void NetCtlCheckCallback();
int NetCtlInitWrapper(void *cb, void *arg, int *cid);
int NetCtlTermWrapper(int cid);
int NetCtlRegisterCallbackWrapper(void *cb, void *arg, int *cid);
int NetCtlUnregisterCallbackWrapper(int cid);
int NetCtlBindProcess(const void *profile);
int NetCtlAcquireMode(int mode);
int NetCtlConnectDefaultAdhoc();
int NetCtlConnectAdhocSsid(const void *ssid);
int NetCtlGetIfType(void *outVal);
int NetCtlGetLinkState(void *outVal);
int NetCtlGetInetState(void *outVal, SceUInt32 timeout);
int NetCtlGetAdhocState();
int NetCtlAdhocDisconnectWrapper();
int NetCtlPspAdhocDisconnectWrapper();
int NetCtlConnectInet(int eventType, int *outCode);
int NetCtlDisconnectInet(int eventType, int *outCode);
int NetCtlConnectPs3(int *outState);
int NetCtlGetPs3State(int flag);
int NetCtlGetAdhocSsid(int *outVal);
int NetCtlAdhocGetInAddrWrapper(void *inAddr);
int NetCtlConnectPspAdhoc(const void *ssidList, int count);
int NetCtlJoinPspAdhoc(void *outInfo);
int NetCtlReleaseMode(int mode);
void RequestGameCacheInfoRefresh();
int GetNetCtlLastPatchTick(SceUInt64 *outTick);
int PspnetAdhocBuildSsid(const void *groupName, void *dst, SceSize len);
int NetCtlBuildAdhocSsid(const void *commId, void *dst, SceSize len);
int NetCtlGetWifiPowerSave();

void PatchCacheCheckTick();
int GetNpAccountReady(int *outReady);
int CheckNpStatus();
int ImpsInitForNetCheck();
int ImpsTermWrapper();
int ImpsEnterOnlineAsyncWrapper(void (*cb)(void *), void *arg);
int ImpsGetEnterOnlineResultWrapper(int *outResult);
int ImpsCancelEnterOnlineWrapper();
void ImpsPollTickWrapper();
int ImpsCheckStatusWrapper(SceUInt8 *outStatus);
int ImpsEnterOnlineSyncWrapper();
int GetNpSigninState(int *outState);
int GetHttpMemPoolStats(void *stats);
int GetSslMemPoolStats(void *stats);
bool IsParentalControlDebugEnabled();
int GetNpAccountRegion(void *countryCode, int *langCode);
int GetNpContentRatingFlag(int *isRestricted, int *age);
int GetGameUpdateCacheStatus(const char *titleId, GameUpdateCacheInfo *outEntry);

/* Managers (nc_managers.cpp) */
class NetCheckJobQueueMgr {
public:
	__attribute__((always_inline)) NetCheckJobQueueMgr()
	{
		m_queues[0] = NULL;
		m_queues[1] = NULL;
	}
	virtual ~NetCheckJobQueueMgr();

	static void Create();
	static void Destroy();
	static NetCheckJobQueueMgr *Instance();

	void Init();
	paf::job::JobQueue *GetQueue(int index);

private:
	paf::job::JobQueue *m_queues[2];
};

class NetCheckNetCtlMgr {
public:
	__attribute__((always_inline)) NetCheckNetCtlMgr()
		: m_adhocCid(-1),
		  m_inetCid(-1),
		  m_extraCb(NULL),
		  m_adhocCb(NULL),
		  m_inetCb(NULL)
	{
	}
	virtual ~NetCheckNetCtlMgr();

	static int Create();
	static void Destroy();
	__attribute__((always_inline)) static NetCheckNetCtlMgr *Instance() { return s_instance; }

	int UnregisterInetCallback();
	int UnregisterAdhocCallback();
	int RegisterInetCallback(NetCheckNetCtlCallback *cb);
	int RegisterAdhocCallback(NetCheckNetCtlCallback *cb);

	int ConnectDefaultAdhoc();
	int ConnectAdhocSsid(const void *ssid);
	int DisconnectAdhoc();
	int GetAdhocEventResult(int eventType, int *outCode);
	int GetAdhocInAddr(void *inAddr);
	int ConnectPspAdhocMode(int mode, void *ssid, SceUInt32 timeout);
	int DisconnectPspAdhoc();
	int ConnectPs3Profile(const void *profile);
	int ScanPs3AccessPoint(const void *ssidList, int count);
	int GetPs3ScanResult(void *outInfo);
	int DisconnectInet();
	int GetInetEventResult(int eventType, int *outCode);
	int SetWifiEnable(int flag);
	int GetWifiEnable(int *outVal);
	int GetConnectionState();
	int ReleaseMode(int mode);
	int AcquireMode(int mode);
	int BuildPspAdhocSsid(const void *groupName, void *dst);
	int BuildAdhocSsid(const void *commId, void *dst);
	int GetWifiPowerSave();

private:
	static void OnAdhocEvent(int eventType, void *arg);
	static void OnInetEvent(int eventType, void *arg);

	static NetCheckNetCtlMgr *s_instance;

	int m_adhocCid;                         /* +4 */
	int m_inetCid;                          /* +8 */
	int m_adhocState;                       /* +12 */
	int m_inetState;                        /* +16 */
	NetCheckNetCtlCallback *m_extraCb;      /* +20 */
	NetCheckNetCtlCallback *m_adhocCb;      /* +24 */
	NetCheckNetCtlCallback *m_inetCb;       /* +28 */
};

class NetCheckNpMgr {
public:
	__attribute__((always_inline)) NetCheckNpMgr() : m_reserved(0) {}
	virtual ~NetCheckNpMgr();

	static int Create();
	static void Destroy();
	__attribute__((always_inline)) static NetCheckNpMgr *Instance() { return s_instance; }

	int GetAccountReady(int *outReady);
	int InitImps();
	int TermImps();
	int EnterOnlineAsync(void (*cb)(void *), void *arg);
	int GetEnterOnlineResult(int *outResult);
	int CancelEnterOnline();
	int CheckImpsStatus(SceUInt8 *outStatus);
	int EnterOnlineSync();
	int CheckHttpSslMemoryPools();

private:
	static NetCheckNpMgr *s_instance;
	int m_reserved;                         /* +4 */
};

/* Mode task base hierarchy (nc_mode_base.cpp) */
class NetCheckTaskBase {
public:
	NetCheckTaskBase();
	virtual ~NetCheckTaskBase();
	virtual void Start(NetCheckResultCallback *cb);
	virtual void Cancel();
	virtual void Complete(int result);
protected:
	NetCheckResultCallback *m_finishCb;     /* +4 */
};

class NetCheckModeBase : public NetCheckTaskBase {
public:
	explicit NetCheckModeBase(int modeId);
	virtual ~NetCheckModeBase();
	virtual void Start(NetCheckResultCallback *cb);
	virtual void Cancel();
	virtual void Complete(int result);
	virtual void FinishWithResult(int result);
	virtual void OnStart() = 0;
protected:
	int m_modeId;                           /* +8 */
	int m_modeResult;                       /* +12 */
};

/* Mode runner (nc_mode_runner.cpp) */
class NetCheckModeRunner {
public:
	NetCheckModeRunner();
	virtual ~NetCheckModeRunner();

	void SetMode(int mode);
	int Start(NetCheckResultCallback *cb);
	void Abort();
	void Stop();

private:
	typedef int (NetCheckModeRunner::*StateFn)(int);

	int AdvanceState(int prevResult);
	int StateCreateMode(int prevResult);
	int OnErrorModeDone(int result);
	int OnAdhocModeDone(int result);
	int OnPsnModeDone(int result);
	int OnPsnOnlineModeDone(int result);
	int OnPs3ModeDone(int result);

	NetCheckResultCallback *m_finishCb;     /* +4 */
	NetCheckModeBase *m_currentMode;        /* +8 */
	StateFn m_stateFn;                      /* +12..+19 */
	int m_mode;                             /* +20 */
};

/* Sub-plugin & psnreg launchers (nc_subplugin_launcher.cpp) */
class NetCheckPsnRegHelper {
public:
	typedef void (*DoneCallback)(int result, void *arg);

	NetCheckPsnRegHelper();
	~NetCheckPsnRegHelper();

	int LaunchPsnReg(int type);
	int StartWaitJob();
	void CancelFromAbort();
	void CancelFromUser();
	int RegisterCallback(DoneCallback cb, void *arg);

private:
	void OnWaitJobFinished(int result);

	int m_type;                             /* +0 */
	int m_result;                           /* +4 */
	int m_reserved;                         /* +8 */
	bool m_active;                          /* +12 */
	DoneCallback m_cb;                      /* +16 */
	WaitNpInitJob *m_job;                   /* +20 */
	void *m_userArg;                        /* +24 */
};

class NetCheckSubPluginLauncher {
public:
	typedef void (*SigninDoneCb)(int result, void *arg);
	typedef void (*PatchDoneCb)(int result, PatchChkResultData data, void *arg);
	typedef void (*UnloadDoneCb)(int result, void *arg);

	NetCheckSubPluginLauncher();
	~NetCheckSubPluginLauncher();

	int LaunchSignin(int pluginMode, SigninDoneCb cb, void *arg);
	int LaunchPatchChk(int pluginMode, PatchChkStartParam param, PatchDoneCb cb, void *arg);
	int UnloadAll(UnloadDoneCb cb, void *arg);
	void CancelCurrent();

private:
	void OpenWaitDialog();
	static void OnSigninLoaded(paf::Plugin *plugin);
	static void OnSigninUnloaded(void *arg);
	static void OnSigninDone(int result, void *arg);
	static void OnPatchChkLoaded(paf::Plugin *plugin);
	static void OnPatchChkUnloaded(void *arg);
	static void OnPatchChkDone(int result, PatchChkResultData data, void *arg);
	static void OnSubPluginStateEvent(int state, void *arg);
	static void OnMainThreadUpdate(void *arg);
	static int OnWaitDialogOpened(SceInt32 id, void *arg);
	static void OnWaitDialogButton(SceInt32 value, SceInt32 button, void *arg);

	int m_pluginMode;                       /* +0 */
	int m_signinState;                      /* +4 */
	int m_patchState;                       /* +8 */
	int m_pendingAction;                    /* +12 */
	int m_waitDialogId;                     /* +16 */
	int m_result;                           /* +20 */
	PatchChkResultData m_patchResult;       /* +24..+31 */
	PatchChkStartParam m_patchParam;        /* +32..+139 */
	SigninDoneCb m_signinCb;                /* +140 */
	PatchDoneCb m_patchCb;                  /* +144 */
	UnloadDoneCb m_unloadCb;                /* +148 */
	void *m_userArg;                        /* +152 */
	void *m_unloadArg;                      /* +156 */
};

/* Mode subclasses (nc_mode_*.cpp) */
class NetCheckAdhocMode : public NetCheckModeBase {
public:
	NetCheckAdhocMode();
	virtual ~NetCheckAdhocMode();

	virtual void Start(NetCheckResultCallback *cb);
	virtual void Cancel();
	virtual void OnStart();

private:
	class ErrorDialogHandler : public CommonGuiDialogHandler {
	public:
		explicit ErrorDialogHandler(NetCheckAdhocMode *owner) : m_owner(owner) {}
		virtual ~ErrorDialogHandler() {}
		virtual void operator()(SceInt32 value, SceInt32 button);
	private:
		NetCheckAdhocMode *m_owner;
	};

	void ShowError(int errorCode);
	int FinishAdhoc(int result);
	void BeginConnect();
	int StartAdhocConnect();
	void OnInetDisconnectEvent(int eventType, void *arg);
	void OnAdhocNetCtlEvent(int eventType, void *arg);

	static int OnWaitDialogOpened(SceInt32 id, void *arg);
	static void OnWifiEnableConfirm(SceInt32 value, SceInt32 button, void *arg);
	static void OnWifiPowerSaveConfirm(SceInt32 value, SceInt32 button, void *arg);
	static void OnWaitCancel(SceInt32 value, SceInt32 button, void *arg);

	int m_dialogId;          /* +16 */
	int m_connState;         /* +20 */
	int m_result;            /* +24 */
	bool m_disconnecting;    /* +28 */
	int m_wifiEnabled;       /* +32 */
	char *m_ssidBuf;         /* +36 */
};

class NetCheckErrorMode : public NetCheckModeBase {
public:
	NetCheckErrorMode();
	virtual ~NetCheckErrorMode() {}

	virtual void Start(NetCheckResultCallback *cb);
	virtual void Cancel();
	virtual void OnStart();

private:
	class ErrorDialogHandler : public CommonGuiDialogHandler {
	public:
		explicit ErrorDialogHandler(NetCheckErrorMode *owner) : m_owner(owner) {}
		virtual ~ErrorDialogHandler() {}
		virtual void operator()(SceInt32 value, SceInt32 button);
	private:
		NetCheckErrorMode *m_owner;
	};

	int m_errorCode; /* +16 */
};

class NetCheckPS3ConnectMode : public NetCheckModeBase {
public:
	NetCheckPS3ConnectMode();
	virtual ~NetCheckPS3ConnectMode() {}

	virtual void Start(NetCheckResultCallback *cb);
	virtual void Cancel();
	virtual void OnStart();

private:
	class ErrorDialogHandler : public CommonGuiDialogHandler {
	public:
		explicit ErrorDialogHandler(NetCheckPS3ConnectMode *owner) : m_owner(owner) {}
		virtual ~ErrorDialogHandler() {}
		virtual void operator()(SceInt32 value, SceInt32 button);
	private:
		NetCheckPS3ConnectMode *m_owner;
	};

	class FindPs3Thread : public paf::thread::Thread {
	public:
		explicit FindPs3Thread(NetCheckPS3ConnectMode *owner)
			: paf::thread::Thread(0x10000100, 0x2000, "SceNetCheckDialogFindPS3", NULL),
			  m_owner(owner)
		{
		}
		virtual ~FindPs3Thread() {}
		virtual void EntryFunction();
	private:
		NetCheckPS3ConnectMode *m_owner;
	};

	void ShowPs3Error();
	int DisconnectCurrentInet();
	void FinishPs3(int result);
	void OpenSearchingDialog();
	void CheckConnectionState();
	int StartScanPs3();
	int ConnectToPs3Ap();
	int RunPs3Discovery();
	void OnDisconnectDone(int eventType, void *arg);
	void OnScanEvent(int eventType, void *arg);
	void OnConnectEvent(int eventType, void *arg);
	void OnAdhocDisconnectEvent(int eventType, void *arg);

	static void OnWifiEnableConfirm(SceInt32 value, SceInt32 button, void *arg);
	static void OnAdhocDisconnectConfirm(SceInt32 value, SceInt32 button, void *arg);
	static void OnSearchCancel(SceInt32 value, SceInt32 button, void *arg);
	static int OnSearchDialogOpened(SceInt32 id, void *arg);
	static void OnDiscoveryDoneMain(void *arg);

	FindPs3Thread *m_findThread;    /* +16 */
	int m_reservedPad;              /* +20 */
	paf::thread::Mutex m_mutex;     /* +24..+55 */
	bool m_done;                    /* +56 */
	bool m_needDisconnectRetry;     /* +57 */
	int m_dialogId;                 /* +60 */
	int m_connState;                /* +64 */
	int m_result;                   /* +68 */
	int m_wifiEnabled;              /* +72 */
	int m_sock;                     /* +76 */
};

class NetCheckPSNMode : public NetCheckModeBase {
public:
	NetCheckPSNMode();
	virtual ~NetCheckPSNMode();

	virtual void Start(NetCheckResultCallback *cb);
	virtual void Cancel();
	virtual void OnStart();

private:
	class ErrorDialogHandler : public CommonGuiDialogHandler {
	public:
		explicit ErrorDialogHandler(NetCheckPSNMode *owner) : m_owner(owner) {}
		virtual ~ErrorDialogHandler() {}
		virtual void operator()(SceInt32 value, SceInt32 button);
	private:
		NetCheckPSNMode *m_owner;
	};

	void ShowError(int errorCode);
	void OpenSigninPromptDialog();
	void ShowAgeError(int errorCode);
	__attribute__((always_inline)) void CompleteOrUnload(int result)
	{
		if (result < 0) {
			ShowError(result);
			return;
		}
		if (m_subPlugin == NULL || m_subPlugin->UnloadAll(OnSubPluginUnloaded, this) == 1)
			FinishWithResult(result);
	}
	__attribute__((always_inline)) void LaunchSigninSubPlugin()
	{
		if (m_subPlugin == NULL)
			m_subPlugin = new NetCheckSubPluginLauncher();
		if (m_subPlugin != NULL) {
			m_subPlugin->LaunchSignin(1, OnSigninSubPluginDone, this);
			m_state = 6;
		}
	}
	__attribute__((always_inline)) void LaunchPatchChkSubPlugin(int presetStatus)
	{
		if (m_subPlugin == NULL)
			m_subPlugin = new NetCheckSubPluginLauncher();
		if (m_subPlugin != NULL) {
			PatchChkStartParam param;
			sce_paf_memset(&param, 0, sizeof(param));
			if (FillPatchCheckAppParam(&param) == 0) {
				param.checkMode = 1;
				param.presetStatus = presetStatus;
				m_subPlugin->LaunchPatchChk(3, param, OnPatchChkSubPluginDone, this);
				m_state = 7;
			}
		}
	}

	static void OnSigninPromptButton(SceInt32 value, SceInt32 button, void *arg);
	static void OnSigninSubPluginDone(int result, void *arg);
	static void OnPatchChkSubPluginDone(int result, PatchChkResultData data, void *arg);
	static void OnGameUpdateCacheDone(int result, GameUpdateCacheInfo info, void *arg);
	static void OnSubPluginUnloaded(int result, void *arg);
	static void OnPsnRegDone(int result, void *arg);

	SceInt8 m_state;                             /* +16 */
	bool m_useCachedPatchData;                   /* +17 */
	int m_dialogId;                              /* +20 */
	int m_result;                                /* +24 */
	NetCheckSubPluginLauncher *m_subPlugin;      /* +28 */
	NetCheckPsnRegHelper *m_psnReg;              /* +32 */
	int m_reservedPad;                           /* +36 */
	GameUpdateCacheInfo m_cacheInfo;             /* +40..+55 */
};

class NetCheckPSNOnlineMode : public NetCheckModeBase {
public:
	NetCheckPSNOnlineMode();
	virtual ~NetCheckPSNOnlineMode();

	virtual void Start(NetCheckResultCallback *cb);
	virtual void Cancel();
	virtual void OnStart();

private:
	class ErrorDialogHandler : public CommonGuiDialogHandler {
	public:
		explicit ErrorDialogHandler(NetCheckPSNOnlineMode *owner) : m_owner(owner) {}
		virtual ~ErrorDialogHandler() {}
		virtual void operator()(SceInt32 value, SceInt32 button);
	private:
		NetCheckPSNOnlineMode *m_owner;
	};

	void ShowError(int errorCode);
	void OpenSigninPromptDialog();
	void ShowAgeError(int errorCode);
	void KillImpsWaitTimer();
	__attribute__((always_inline)) void FinishImpsAndComplete(int result)
	{
		g_ctrl->m_needImpsCheck = false;
		NetCheckNpMgr::Instance()->TermImps();
		if (result < 0) {
			ShowError(result);
			return;
		}
		if (m_subPlugin == NULL || m_subPlugin->UnloadAll(OnSubPluginUnloaded, this) == 1)
			FinishWithResult(result);
	}
	__attribute__((always_inline)) void LaunchSigninSubPlugin()
	{
		m_state = 5;
		if (m_subPlugin == NULL)
			m_subPlugin = new NetCheckSubPluginLauncher();
		if (m_subPlugin != NULL) {
			m_subPlugin->LaunchSignin(2, OnSigninSubPluginDone, this);
			m_state = 6;
		}
	}
	__attribute__((always_inline)) void LaunchPatchChkSubPlugin(int presetStatus)
	{
		if (m_subPlugin == NULL)
			m_subPlugin = new NetCheckSubPluginLauncher();
		if (m_subPlugin != NULL) {
			PatchChkStartParam param;
			sce_paf_memset(&param, 0, sizeof(param));
			if (FillPatchCheckAppParam(&param) == 0) {
				param.checkMode = 1;
				param.presetStatus = presetStatus;
				m_subPlugin->LaunchPatchChk(3, param, OnPatchChkSubPluginDone, this);
				m_state = 7;
			}
		}
	}

	static void OnSigninPromptButton(SceInt32 value, SceInt32 button, void *arg);
	static int OnImpsWaitDialogOpened(SceInt32 id, void *arg);
	static void OnImpsWaitCancel(SceInt32 value, SceInt32 button, void *arg);
	static void OnSigninSubPluginDone(int result, void *arg);
	static void OnPatchChkSubPluginDone(int result, PatchChkResultData data, void *arg);
	static void OnGameUpdateCacheDone(int result, GameUpdateCacheInfo info, void *arg);
	static void OnSubPluginUnloaded(int result, void *arg);
	static void OnPsnRegDone(int result, void *arg);
	static void OnImpsEnterOnlineComplete(void *arg);
	static void OnImpsMinDisplayTimer(int32_t eventId, paf::ui::Handler *handler,
					  paf::ui::Event *event, void *userData);
	static void OnImpsSyncComplete(void *arg);

	SceInt8 m_state;                             /* +16 */
	bool m_useCachedPatchData;                   /* +17 */
	int m_dialogId;                              /* +20 */
	int m_result;                                /* +24 */
	bool m_impsComplete;                         /* +28 */
	NetCheckSubPluginLauncher *m_subPlugin;      /* +32 */
	NetCheckPsnRegHelper *m_psnReg;              /* +36 */
	GameUpdateCacheInfo m_cacheInfo;             /* +40..+55 */
};

/* Embedded signin_plugin (nc_signin_plugin.cpp) */
struct SigninStartParam {
	const SceCommonDialogColor *bgColor;
	SceUInt16 mode;
	SceUInt16 enabled0;
	SceUInt16 enabled1;
	SceUInt16 npEnvSupported;
	SceUInt16 cleared1;
	SceUInt16 reserved;
};

struct SigninPluginInterface {
	int (*startSignin)(SigninStartParam param, void (*cb)(int, void *), void *arg);
	int (*startPasswordOnly)(void (*cb)(int, const char *, void *), void *arg);
	void (*abortSignin)();
	void (*handleEvent)(int eventId);
};

void SigninPluginSetParam(paf::Plugin::InitParam2 *param);
void SigninPluginInit(paf::Plugin *plugin);
void SigninPluginStart(paf::Plugin *plugin);
void SigninPluginStop(paf::Plugin *plugin);
void SigninPluginExit(paf::Plugin *plugin);

} /* namespace nc_dlg */

#endif /* NETCHECK_DIALOG_NC_COMMON_H */
