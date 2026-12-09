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
#include <std/string>
#include <std/vector>
#include <common/shared_ptr.h>
#include <job/job.h>
#include <thread/thread.h>
#include <versatileparam/idparam.h>
#include <common_gui_dialog/common_gui_dialog.h>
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
int SceNetCtl_147B054C(void);
int SceNetCtl_1581FABC(void *a);
int SceNetCtl_21AD7A46(void);
int SceNetCtl_27932A1B(int a, int b, int c);
int SceNetCtl_2B34DCCE(SceUInt64 *outTick);
int SceNetCtl_300E8877(void);
int SceNetCtl_47980B9B(void *a);
int SceNetCtl_495CA1DB(void);
int SceNetCtl_54848654(int a, SceUID pid);
int SceNetCtl_5AD6CBE8(void);
int SceNetCtl_67DE0C31(void *a);
int SceNetCtl_6A56FC3A(int a, int b, int c);
int SceNetCtl_6FFC4D4E(void *a);
int SceNetCtl_7118C99D(void *a);
int SceNetCtl_8E379B9C(int a);
int SceNetCtl_92EB6B1A(void *a, void *b, int *cid);
int SceNetCtl_9D96400C(void *a);
int SceNetCtl_A25FE027(void *a, void *b, int *cid);
int SceNetCtl_AB1462C5(int a);
int SceNetCtl_AC00BA34(int a);
int SceNetCtl_B26D07F3(void *a);
int SceNetCtl_BC0563A0(int a);
int SceNetCtl_C15740E9(void *a);
int SceNetCtl_C1677C65(const void *ssid);
int SceNetCtl_CCF30B92(void *a);
int SceNetCtl_CD188648(void);
int SceNetCtl_D315EE4F(void *a);
int SceNetCtl_DD96DA85(void *a);
int SceNetCtl_E4B3142E(int a);
int SceNetCtl_E63C100B(int cid);
int SceNetCtl_E8E8DF18(void *a, void *b);
int SceNetCtl_E99EE305(void);
int SceNetCtl_ED43B79A(void *a);
int SceNetCtl_F081EFF9(void);
int SceNetCtl_FFDC123A(int a, void *dst, SceSize len);

/* ScePspnetAdhoc */
int ScePspnetAdhoc_5C83C5C8(const void *groupName);
int ScePspnetAdhoc_A3EC45B9(int prio, int stackSize, const void *opt, int flags,
			    const char *nickname);
int ScePspnetAdhoc_F87F9518(int a, void *dst, SceSize len);

/* SceNpCommon */
int sceNpCommonGetNpEnviroment(char *buf);
int SceNpCommon_BBC13621(void);

/* SceNpManager */
int sceNpManagerGetAccountRegion(void *countryCode, int *langCode);
int sceNpManagerGetContentRatingFlag(int *isRestricted, int *age);
int SceNpManager_0E26EA86(void *a, void *b);
int SceNpManager_0F6AC47E(int reqHandle, int checkLevel, int cacheOpt,
			  int downloadOpt, int *outNeedsUpdate);
int SceNpManager_1796CD2E(int a);
int SceNpManager_27112D01(void);
int SceNpManager_29C9B8A5(int reqHandle, int flags);
int SceNpManager_44DF26F5(int *outState);
int SceNpManager_4C5D2A19(int a, void *b);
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
int SceNpManager_D4180D28(int a, void *b, int c);
int SceNpManager_DDF30B0E(void *cb, void *arg, int flags);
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
int SceNpActivityNet_42CFC0DE(int ctxId, int opt, int level);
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

/* Callback interface for ModeRunner / ModeBase / NetCtl / NpMgr */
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
	void DispatchAgeCheckCallback(int status);
	int PollNpStatus();
	void SetGroupName(const SceNetAdhocctlGroupName *groupName);
	void ScheduleCallback(void (*fn)(void *), void *arg);
	void DispatchScheduledCallback();

	static void OnParentalDialogClosed(int dialogId, int button, void *arg);

	NetCheckModeRunner *m_modeRunner;          /* +4 */
	bool m_finished;                           /* +8 */
	bool m_needNetCtlCheck;                    /* +9 */
	bool m_needPatchCacheCheck;                /* +10 */
	bool m_needImpsCheck;                      /* +11 */
	bool m_aborted;                            /* +12 */
	bool m_npEnvSupported1;                    /* +13 */
	bool m_npEnvSupported2;                    /* +14 */
	bool m_waitingAgeCheck;                    /* +15 */
	int m_result;                              /* +16 */
	NetCheckDialogInitArg m_initArg;           /* +20..+151 */
	SceNetCheckDialogPS3ConnectParam m_ps3Param; /* +152..+263 */
	SceNetCheckDialogPS3ConnectInfo m_ps3Info; /* +264..+407 */
	SceNpCommunicationId m_npCommId;           /* +408..+419 */
	const SceCommonDialogColor *m_bgColor;     /* +420 */
	void (*m_ageCheckCallback)(int, void *);   /* +424 */
	void *m_ageCheckArg;                       /* +428 */
	int m_psnResultCode;                       /* +432 */
	int m_mode;                                /* +436 */
	SceNetAdhocctlGroupName m_groupName;       /* +440..+447 */
	SceUInt32 m_timeoutUs;                     /* +448 */
	SceInt8 m_defaultAgeRestriction;           /* +452 */
	SceInt32 m_ageRestrictionCount;            /* +456 */
	const SceNetCheckDialogAgeRestriction *m_ageRestriction; /* +460 */
	bool m_useAgeRestriction;                  /* +464 */
	int m_parentalDialogId;                    /* +468 */
	bool m_hasScheduledCb;                     /* +472 */
	void (*m_scheduledCb)(void *);             /* +476 */
	void *m_scheduledArg;                      /* +480 */
};

extern SceNetCheckDialogCtrl *g_ctrl;
extern paf::Plugin *g_plugin;
extern int g_bgState;

/* Dialog & GUI helpers (netcheck_dialog_plugin.cpp) */
void GuiInit(paf::Plugin *plugin);
void GuiTerm();
void GuiCloseDialog(int dialogId);
int GuiOpenOkDialog(const paf::IDParam &msgId, CommonGuiDialogFunction fn, void *arg);
int GuiOpenYesNoDialog(const paf::IDParam &msgId, CommonGuiDialogFunction fn, void *arg);
int GuiOpenCancelWaitDialog(const paf::IDParam &msgId, CommonGuiDialogFunction fn,
			    int style, void *arg);
int GuiOpenWaitDialog(const paf::IDParam &msgId, CommonGuiDialogFunction fn,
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

/* Job manager & IMPS / ShellSvc helpers (nc_imps_nchk.cpp) */
void JobMgrCreate();
void JobMgrDestroy();
paf::job::JobQueue *JobMgrGetQueue(int index);
void NetCtlCheckCallback();
void PatchCacheCheckTick();
int GetGameCacheInfo(GameUpdateCacheInfo *outInfo);
void RequestGameCacheInfoRefresh();
int CheckNpStatus();
int GetNpSigninState(int *outState);
void ImpsPollTick();
bool IsParentalControlDebugEnabled();

int ImpsInitForNetCheck();
int ImpsTermForNetCheck();
int ImpsEnterOnlineAsync(void (*cb)(void *), void *arg);
int ImpsGetEnterOnlineResult();
int ImpsCancelEnterOnline();
int ImpsCheckStatus(int *outStatus);
int EnqueueGameUpdateCacheJob(void (*cb)(int), void *userData);
int GetGameUpdateCacheStatus(const char *titleId, GameUpdateCacheInfo *outEntry);

/* Mode runner & NetCtl / Np managers (nc_mode_handlers.cpp) */
void NetCtlMgrCreate();
void NetCtlMgrDestroy();
void NetCtlMgrInit();
void NpMgrCreate();
void NpMgrDestroy();

class NetCheckModeRunner {
public:
	NetCheckModeRunner();
	virtual ~NetCheckModeRunner();

	void SetMode(int mode);
	int Start(NetCheckResultCallback *cb);
	void Abort();
	void Stop();

private:
	void OnModeDone(int result);

	int m_mode;
	void *m_activeHandler;
	NetCheckResultCallback *m_finishCb;
	bool m_aborted;
	bool m_started;
};

/* Embedded signin_plugin (nc_signin_plugin.cpp) */
void SigninPluginSetParam(paf::Plugin::InitParam2 *param);
void SigninPluginInit(paf::Plugin *plugin);
void SigninPluginStart(paf::Plugin *plugin);
void SigninPluginStop(paf::Plugin *plugin);
void SigninPluginExit(paf::Plugin *plugin);

struct SigninPluginInterface {
	int (*startSignin)(void *param, void (*cb)(int, void *),
			   void (*cbWithPw)(int, const char *, void *), void *arg);
	void (*cancelSignin)();
};

} /* namespace nc_dlg */

#endif /* NETCHECK_DIALOG_NC_COMMON_H */
