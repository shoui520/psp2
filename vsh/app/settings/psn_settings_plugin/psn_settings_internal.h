/*
 * SceSettings psn_settings_plugin — internal structures, classes, and APIs
 * (0x81065514..0x8108474c & 0x81088730..0x8108a164 CEX).
 */
#ifndef VSH_APP_SETTINGS_PSN_SETTINGS_INTERNAL_H
#define VSH_APP_SETTINGS_PSN_SETTINGS_INTERNAL_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <std/list>
#include <std/string.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <common/shared_ptr.h>
#include <common/main_thread_call_list.h>
#include <common/encoded_string.h>
#include <versatileparam/idparam.h>
#include <plugin.h>
#include <framework.h>
#include <job/job.h>
#include <thread/thread.h>
#include <inputdevice/inputdevice.h>
#include <widget/core/widget.h>
#include <widget/core/handler.h>
#include <widget/core/event.h>
#include <widget/w_box.h>
#include <widget/w_button.h>
#include <widget/w_button_base.h>
#include <widget/w_text.h>
#include <widget/w_plane.h>
#include <widget/w_list_view.h>
#include <widget/w_busyindicator.h>
#include <widget/w_dialog.h>
#include <cache/cache_manager.h>
#include <file/httpfile.h>
#include <buffer/buffer.h>
#include <data_accessor/data_accessor.h>
#include <widget/w_scene.h>
#include <np/np_error.h>
#include "../common/encoded_text.h"
#include "../common/widget_cast.h"
#include <graphics/surface/surface.h>
#include <allocator/heap_allocator.h>
#include <kernel/regmgr.h>
#include <libnetctl.h>
#include <kernel/sysmodule.h>
#include <np/np_common.h>
#include <np/np_manager.h>
#include <np/np_auth.h>
#include <generic_page/element.h>
#include <ui_manager/ui_manager.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "psn_settings_plugin.h"

/* Donor library entrypoints statically linked into eboot.bin */
extern "C" {

/* SceNpFriendPrivacyLevel (vsh/app/common/src/np/np_friend_privacylevel/) */
typedef struct PsnFplAllocator {
	void *(*allocFn)(SceSize size, void *user);
	void (*freeFn)(void *ptr, void *user);
} PsnFplAllocator;

typedef struct PsnFplMessageSetting {
	SceInt32 friendRequest;
	SceInt32 messageReceive;
} PsnFplMessageSetting;

int SceNpFriendPrivacyLevel_9AB5E611(const PsnFplAllocator *alloc);
int SceNpFriendPrivacyLevel_553802EA(int *ctxIdOut);
int SceNpFriendPrivacyLevel_0DBE63D7(int ctxId);
int SceNpFriendPrivacyLevel_75AD3F62(int ctxId);
int SceNpFriendPrivacyLevel_0FCF5624(int ctxId, int *levelOut);
int SceNpFriendPrivacyLevel_FC331519(int ctxId, int level);
int SceNpFriendPrivacyLevel_4FCC8C4F(void);

int SceNpFriendPrivacyLevel_930AE1C5(const PsnFplAllocator *alloc);
int SceNpFriendPrivacyLevel_2084754C(int *ctxIdOut);
int SceNpFriendPrivacyLevel_7329E546(int ctxId);
int SceNpFriendPrivacyLevel_CA5CCFC3(int ctxId);
int SceNpFriendPrivacyLevel_A6A29020(int ctxId, PsnFplMessageSetting *settingOut);
int SceNpFriendPrivacyLevel_E1CBA890(int ctxId, const PsnFplMessageSetting *setting);
int SceNpFriendPrivacyLevel_5F889D6B(void);

/* SceNpActivityNet (vsh/app/common/src/np/activity/) */
typedef void *(*PsnActivityAllocFn)(SceSize size, void *user);
typedef void (*PsnActivityFreeFn)(void *ptr, void *user);
int SceNpActivityNet_2351D75A(void);
int SceNpActivityNet_F8049E41(int *context);
int SceNpActivityNet_72346DA7(int context);
int SceNpActivityNet_BE4CC2D1(int context, int mode);
int SceNpActivityNet_F3586055(int context);
int SceNpActivityNet_48B5F8B3(int context, const SceNpId *npId, int *setting);
int SceNpActivityNet_42CFC0DE(int context, const SceNpId *npId, const int *setting);

/* SceNpManager / SceNpCommon / SceNpCommerce2 / ScePafMisc / SceCommonGuiDialog NIDs */
int32_t SceNpManager_BF8921C8(SceInt32 *outEnabled);
int32_t SceNpManager_B24FC028(SceInt32 *outState);
int32_t SceNpManager_A775A452(SceInt32 arg);
int32_t SceNpManager_4E94274C(void);
int32_t SceNpManager_D4180D28(void);
int32_t SceNpManager_DDF30B0E(void *outBuf);
int32_t SceNpManager_6EA27D2A(SceInt32 reqId);
int32_t SceNpManager_8D7981D4(void);
int32_t SceNpManager_82DA7CFD(SceInt32 ctxId, void *outNpId);
int32_t SceNpManager_7CE94530(SceInt32 ctxId, void *buf, SceSize *ioSize);
int32_t SceNpManager_2FE3625C(SceInt32 ctxId, void *outInfo, void *outExtra);
int32_t SceNpManager_80036A44(SceInt32 ctxId);
int32_t SceNpManager_21F1D18E(void);
int32_t SceNpManager_A3E472B8(SceInt32 reqId);
int32_t SceNpManager_6D13F55F(SceInt32 reqId, SceInt32 locale, SceInt32 pageIndex, void *buf,
			      SceUInt32 maxCount, SceUInt32 *outCount);
int32_t SceNpManager_A5F0BD9C(SceInt32 reqId, SceInt32 locale, SceInt32 pageIndex, void *buf,
			      SceUInt32 maxCount, SceUInt32 *outCount);
int32_t SceNpManager_557D5CC1(SceInt32 reqId, SceInt32 authReqId, SceInt32 entitlementId,
			      const void *catIdPtr, SceInt32 locale, SceInt32 startOneBased,
			      void *outIds, void *outUrls, SceInt32 reserved, SceUInt32 maxCount,
			      SceUInt32 *outCount, SceInt32 *outHasMore);
int32_t SceNpManager_D6C54CC2(SceInt32 reqId, const void *catIdPtr, SceInt32 locale,
			      SceInt32 startOneBased, void *outIds, void *outUrls,
			      SceUInt32 maxCount, SceUInt32 *outCount);
int32_t SceNpManager_89E693FB(SceInt32 reqId, SceInt32 locale, SceInt32 pageIndex, void *buf,
			      SceUInt32 maxCount, SceUInt32 *outCount);
int32_t SceNpManager_28DED5D1(SceInt32 reqId, const void *catIdPtr, SceInt32 locale,
			      SceInt32 startOneBased, void *outIds, void *outColors, void *outUrls,
			      SceUInt32 maxCount, SceUInt32 *outCount);
int32_t SceNpManager_FF0D6501(SceInt32 reqId, const void *npId, SceInt32 flags, void *outProfile);
int32_t SceNpManager_2BB7D844(SceInt32 reqId, const void *aboutMe, const void *langIds,
			      const void *statusMsg, const void *avatarId, const void *panelColor,
			      SceInt32 platformType, const void *panelId, SceInt32 reservedA,
			      SceInt32 reservedB, void *outProfile, void *outFlagA,
			      void *outFlagB, void *outFlagC, const void *ticket,
			      SceSize ticketSize);
int32_t SceNpManager_D891AB9A(SceInt32 reqId, SceInt32 authReqId, SceInt32 entitlementId,
			      SceInt32 avatarId, SceInt32 platformType, const void *url);
int32_t SceNpCommon_F585C86C(void);
int32_t sceNpCommerce2Init(void);
int32_t sceNpCommerce2Term(void);
int32_t sceNpCommerce2AbortReq(SceUInt32 reqId);
int32_t sceNpCommerce2DestroyReq(SceUInt32 reqId);
int32_t SceNpCommerce2_AA090F5E(SceUInt32 version, SceUInt32 *outCtxId);
int32_t SceNpCommerce2_8ECAE666(SceUInt32 ctxId, SceInt32 arg);
int32_t SceNpCommerce2_71ADF5A6(SceUInt32 ctxId, SceInt32 *outVal);
int32_t SceNpCommerce2_8F24F115(void *outRes, const void *buf, SceSize len);
int32_t SceNpCommerce2_1B0B5798(const void *res, SceUInt32 idx, void *outItem);
int32_t SceNpCommerce2_115DF6B1(void *outResult, const void *buf, SceSize len);
int32_t SceNpCommerce2_B37493FA(const void *res, void *outAccount);
int32_t SceNpCommerce2_9DB36783(const void *account, void *outName);
int32_t SceNpCommerce2_C46EB548(const void *res, void *outAddr);
int32_t SceNpCommerce2_AED6006D(const void *res, SceUInt32 idx, void *outCurrency);
int32_t SceNpCommerce2_5EE39E3F(const void *res, SceUInt32 idx, void *outSub);
int32_t SceNpCommerce2_26602DA1(const void *res, SceUInt32 idx, SceInt32 *outVal);
int32_t SceNpCommerce2_145137BE(SceInt32 *outStatus);
int32_t SceNpCommerce2_1EC16D19(SceUInt32 ctxId);
int32_t SceNpCommerce2_34CDA223(void *arg);
int32_t SceNpCommerce2_624B7A50(void);
int32_t SceNpCommerce2_BC89C4D3(SceInt32 type);
int32_t SceNpCommerce2_B75D54D3(SceUInt32 ctxId, SceUInt32 *outReqId);
int32_t SceNpCommerce2_4A36892A(SceUInt32 reqId, void *buf, SceSize bufSize, SceSize *outSize);
int32_t SceNpCommerce2_FE0EB375(SceUInt32 reqId, SceInt32 loginType, const char *email, const char *password, SceInt32 authFlags);
int32_t SceNpCommerce2_C737A929(SceUInt32 ctxId, SceUInt32 *outReqId);
int32_t SceNpCommerce2_7E3C9196(SceUInt32 reqId, void *buf, SceSize bufSize, SceSize *outSize);
int32_t SceNpCommerce2_2DC2A0F9(SceUInt32 reqId);
int32_t SceNpCommerce2_24257016(SceUInt32 ctxId, SceUInt32 *outReqId);
int32_t SceNpCommerce2_4C1B2B7B(SceUInt32 reqId, void *buf, SceSize bufSize, SceSize *outSize);
int32_t SceNpCommerce2_518197E0(SceUInt32 reqId, const char *lang);
int32_t SceNpCommerce2_76DA0D80(SceUInt32 ctxId, SceUInt32 *outReqId);
int32_t SceNpCommerce2_F40D2B1E(SceUInt32 reqId, void *buf, SceSize bufSize, SceSize *outSize);
int32_t SceNpCommerce2_F50D7BE4(SceUInt32 reqId, const char *lang);
int32_t SceNpCommerce2_749C8571(SceUInt32 ctxId, SceUInt32 *outReqId);
int32_t SceNpCommerce2_45ACE466(SceUInt32 reqId, void *buf, SceSize bufSize, SceSize *outSize);
int32_t SceNpCommerce2_D09A38DA(SceUInt32 reqId);
int32_t SceNpCommerce2_86405E79(void *outRes, const void *buf, SceSize len);
int32_t SceNpCommerce2_4BE534B6(const void *res, SceUInt32 idx, void *outCountry);
int32_t SceNpCommerce2_BDECB406(const void *country, SceUInt32 idx, const char **outLang);
int32_t SceNpCommerce2_E324B61B(SceUInt32 ctxId, SceUInt32 *outReqId);
int32_t SceNpCommerce2_12467D66(SceUInt32 reqId, void *buf, SceSize bufSize, SceSize *outSize);
int32_t SceNpCommerce2_AFD1BEE5(SceUInt32 reqId, const char *lang);
int32_t SceNpCommerce2_F764DBA5(SceUInt32 ctxId, SceUInt32 *outReqId);
int32_t SceNpCommerce2_0CA0B23F(SceUInt32 reqId, void *buf, SceSize bufSize, SceSize *outSize);
int32_t SceNpCommerce2_7DB5D84A(SceUInt32 reqId, const char *loginId);
int32_t SceNpCommerce2_F4DD3FD8(SceUInt32 ctxId, SceUInt32 *outReqId);
int32_t SceNpCommerce2_2FC09E2B(SceUInt32 reqId, void *buf, SceSize bufSize, SceSize *outSize);
int32_t SceNpCommerce2_A4C52416(SceUInt32 reqId, const char *newPw, const char *oldPw);
int32_t SceNpCommerce2_9C1C168D(SceUInt32 ctxId, SceUInt32 *outReqId);
int32_t SceNpCommerce2_8E4CB649(SceUInt32 reqId, void *buf, SceSize bufSize, SceSize *outSize);
int32_t SceNpCommerce2_513940B4(SceUInt32 reqId, const char *pw);
int32_t SceNpCommerce2_F8D3F362(SceUInt32 ctxId, SceUInt32 *outReqId);
int32_t SceNpCommerce2_22640144(SceUInt32 reqId, void *buf, SceSize bufSize, SceSize *outSize);
int32_t SceNpCommerce2_C9C5EBF7(SceUInt32 reqId);
int32_t SceNpCommerce2_B70BF176(void *outRes, const void *buf, SceSize len);
int32_t SceNpCommerce2_C3B1179E(const void *res, SceUInt32 idx, void *outProv);
int32_t SceNpCommerce2_F682B145(const void *prov, SceUInt32 idx, void *outCity);
int32_t SceNpCommerce2_27E08EFA(SceUInt32 ctxId, SceUInt32 *outReqId);
int32_t SceNpCommerce2_DDB75C18(SceUInt32 reqId, void *buf, SceSize bufSize, SceSize *outSize);
int32_t SceNpCommerce2_68CF4B6B(SceUInt32 reqId);
int32_t SceNpCommerce2_53235A9F(void *outRes, const void *buf, SceSize len);
int32_t SceNpCommerce2_3DF0BC8F(const void *res, void *outName);
int32_t SceNpCommerce2_693EAE89(SceUInt32 ctxId, SceUInt32 *outReqId);
int32_t SceNpCommerce2_E6BB6285(SceUInt32 reqId, void *buf, SceSize bufSize, SceSize *outSize);
int32_t SceNpCommerce2_BD0555F8(SceUInt32 reqId, const char *first, SceSize firstLen,
				const char *last, SceSize lastLen, const char *mid,
				SceSize midLen, SceInt32 gender);
int32_t SceNpCommerce2_CAC11D21(SceUInt32 ctxId, SceUInt32 *outReqId);
int32_t SceNpCommerce2_9FA3DB36(SceUInt32 reqId, void *buf, SceSize bufSize, SceSize *outSize);
int32_t SceNpCommerce2_D7B43E47(SceUInt32 reqId);
int32_t SceNpCommerce2_027A054E(void *outRes, const void *buf, SceSize len);
int32_t SceNpCommerce2_984036CB(SceUInt32 ctxId, SceUInt32 *outReqId);
int32_t SceNpCommerce2_97BE12D0(SceUInt32 reqId, void *buf, SceSize bufSize, SceSize *outSize);
int32_t SceNpCommerce2_F9730784(SceUInt32 reqId, const char *postalCode);
int32_t SceNpCommerce2_9FB0D052(void *outRes, const void *buf, SceSize len);
int32_t SceNpCommerce2_4E4A2898(SceUInt32 ctxId, SceUInt32 *outReqId);
int32_t SceNpCommerce2_E16A3E4F(SceUInt32 reqId, void *buf, SceSize bufSize, SceSize *outSize);
int32_t SceNpCommerce2_D4D3D6D2(SceUInt32 reqId, const void *addrParam);
int32_t SceNpCommerce2_AC9457D4(SceUInt32 ctxId, SceUInt32 *outReqId);
int32_t SceNpCommerce2_9E1F6D58(SceUInt32 reqId, void *buf, SceSize bufSize, SceSize *outSize);
int32_t SceNpCommerce2_8EDA59C2(SceUInt32 reqId);
int32_t SceNpCommerce2_F762E758(void *outRes, const void *buf, SceSize len);
int32_t SceNpCommerce2_447274CD(const void *res, void *outOptin);
int32_t SceNpCommerce2_1729CBC6(SceUInt32 ctxId, SceUInt32 *outReqId);
int32_t SceNpCommerce2_BC05DE41(SceUInt32 reqId, void *buf, SceSize bufSize, SceSize *outSize);
int32_t SceNpCommerce2_81C509DA(SceUInt32 reqId, SceInt32 optin1, SceInt32 optin2);
int32_t SceNpCommerce2_5402711A(SceUInt32 ctxId, SceUInt32 *outReqId);
int32_t SceNpCommerce2_6632CE20(SceUInt32 reqId, void *buf, SceSize bufSize, SceSize *outSize);
int32_t SceNpCommerce2_10B76A6F(SceUInt32 reqId, const char *subId, SceInt32 contentRestrict,
				SceInt32 chatRestrict, SceInt32 hasLimit, SceInt32 limit);
int32_t SceNpCommerce2_9A24EB17(SceUInt32 ctxId, SceUInt32 *outReqId);
int32_t SceNpCommerce2_92DF40CC(SceUInt32 reqId, void *buf, SceSize bufSize, SceSize *outSize);
int32_t SceNpCommerce2_4FB61A81(SceUInt32 reqId, const char *subId, const char *newPw);
int32_t SceNpCommerce2_07C16199(SceUInt32 ctxId, SceUInt32 *outReqId);
int32_t SceNpCommerce2_B7387C96(SceUInt32 reqId, void *buf, SceSize bufSize, SceSize *outSize);
int32_t SceNpCommerce2_D35F548B(SceUInt32 reqId);
int32_t SceNpCommerce2_5953F48D(void *outRes, const void *buf, SceSize len);
int32_t SceNpManager_1796CD2E(void);
int32_t SceNpManager_BB384A4D(void);
int32_t SceNpManager_6CDB2AEC(const char *loginId, SceInt32 flags, SceInt32 mode);
int32_t SceNpKdc_26F8A1B9(SceSize memSize, void *mem);
int32_t SceNpKdc_C3B78C87(void);
int32_t SceNpKdc_06CB1007(void);
int32_t SceNpKdc_D8903721(void *outRes, SceInt32 *outStatus, const char *encPw);
int32_t SceNpKdc_23521D81(void *outRes, SceInt32 *outStatus, const char *encPw, SceInt32 flags);
int32_t mlndl_C2783A9F(void);
int32_t mlndl_15B43EC9(SceInt32 *outState);
int sceNpDrmCheckActData(int *actType, int *versionFlag, SceUInt64 *accountId,
	SceUInt64 *startTime, SceUInt64 *endTime);
int KdcGetActInfo(int *pActType, int *pVersion, SceUInt64 *pAccountId,
	SceUInt64 *pStartTime, SceUInt64 *pEndTime);
int32_t sceMlnDrmExecActivation(void *outRes, SceInt32 *outStatus, const char *encPw);
int32_t sceMlnDrmExecDeactivation(void *outRes, SceInt32 *outStatus, const char *encPw, SceInt32 flags);
int32_t scePsmDrmKdcInit(SceSize memSize, void *mem, const char *path);
int32_t SceDrmPsmKdc_5380412F(void);
int32_t SceDrmPsmKdc_7EE0F1BC(void);
int32_t SceDrmPsmKdc_4321FAB4(const void *ticket, SceSize ticketSize, SceInt32 *outTotal, SceInt32 *outUsed);
int32_t SceDrmPsmKdc_BEDD3A8B(const void *ticket, SceSize ticketSize, SceInt32 *outTotal, SceInt32 *outUsed);
int32_t SceDrmPsmKdc_A4B7788D(const void *ticket, SceSize ticketSize, SceInt32 *outTotal, SceInt32 *outUsed);
int32_t sceNpSnsFacebookDialogGetStatus(void);
int32_t sceNpSnsFacebookDialogGetResult(void *result);
int32_t sceNpSnsFacebookDialogTerm(void);
int32_t SceNpSnsFacebook_06A167FC(void);
int32_t sceTwDialogInit(const void *param);
int32_t sceTwDialogGetStatus(void);
int32_t sceTwDialogGetResult(void *result);
int32_t sceTwDialogTerm(void);
DataAccessor *SceSystemSettingsCore_51A8F9FA(void);
int32_t SceNpActivityNet_35B49CA4(int context);
int32_t SceNpFriendPrivacyLevel_CA5CCFC3(int ctxId);

/* Shared settings helper */
paf::memory::HeapAllocator *GetGlobalHeapAllocator(void);
}

void endTextFieldEdit(void);
SceInt32 psnClearTwitterAppData(void);

/* Donor C++ namespaces */
namespace fl_dlg {
SceInt32 TrophyNetInit(const void *opt);
SceInt32 TrophyNetTerm(void);
SceInt32 TrophyNetCreateContext(SceInt32 *outCtxId);
SceInt32 TrophyNetDestroyContext(SceInt32 ctxId);
SceInt32 TrophyNetCreateHandle(SceInt32 *outHandleId);
SceInt32 TrophyNetGetPrivacyLevel(SceInt32 handleId, SceInt32 ctxId, SceInt32 *outLevel);
SceInt32 TrophyNetSetPrivacyLevel(SceInt32 handleId, SceInt32 ctxId, SceInt32 level);
SceInt32 TrophyNetDestroyHandle(SceInt32 handleId);
SceInt32 TrophyNetAbortHandle(SceInt32 handleId);
}

namespace nc_dlg {
void SigninPluginInit(paf::Plugin *plugin);
void SigninPluginStart(paf::Plugin *plugin);
void SigninPluginStop(paf::Plugin *plugin);
void SigninPluginExit(paf::Plugin *plugin);
}

/* Shared allocator helpers */

/* ---- PSN Settings Internal Error Codes ---- */
#define PSN_ERR_INVALID_STATE       (-1023)
#define PSN_ERR_WRONG_EMAIL         (-1022)
#define PSN_ERR_CANCELLED           (-1021)
#define PSN_ERR_WRONG_PASSWORD      (-1020)
#define PSN_ERR_PW_MISMATCH         (-1019)
#define PSN_ERR_SUBACCOUNT_DENIED   (-1018)
#define PSN_ERR_NO_MEMORY_CARD      (-1017)

/* what an event listener gives once it is no longer wanted (no name found) */
#define PAF_UI_ERROR_LISTENER_KILLED	static_cast<int32_t>(0x80AF4101)

/* ---- PSN Async Callback Interface ---- */
class PsnAsyncCallback {
public:
	virtual ~PsnAsyncCallback() {}
	virtual void onComplete(SceInt32 result) = 0;
};

class PsnDeactivateCallback {
public:
	virtual ~PsnDeactivateCallback() {}
	virtual void onAuthDone(void) = 0;
	virtual void onFinish(SceInt32 result) = 0;
};

typedef void (*PsnInitStepFn)(PsnAsyncCallback *cb);

/* deleted with its page; nothing makes one */
class PsnPageContext {
public:
	~PsnPageContext();
};

/* ---- PSN Page Handler Base (vtable @ 0x812818b8, 18 slots) ---- */
class PsnPageHandlerBase {
public:
	PsnPageHandlerBase();
	virtual ~PsnPageHandlerBase();                                                      /* [0..1] D1/D0 */
	virtual void onEnter(void) {}                                                       /* [2] +0x08 */
	virtual void onLeave(void) {}                                                       /* [3] +0x0c */
	virtual void onPageInit(void);                                                      /* [4] +0x10 */
	virtual SceInt32 onPreCreate(void) { return 0; }                                    /* [5] +0x14 */
	virtual void onPostInit(void) { popPage(); }                                        /* [6] +0x18 */
	virtual void onPageResume(void) {}                                                  /* [7] +0x1c */
	virtual void onBack(void) {}                                                        /* [8] +0x20 */
	virtual void onPageClose(void) {}                                                   /* [9] +0x24 */
	virtual void onCancel(void) {}                                                      /* [10] +0x28 */
	virtual SceInt32 onCheckVisible(const char *elementId, bool *visible) { (void)elementId; *visible = true; return 0; } /* [11] +0x2c */
	virtual SceInt32 onGetValue(const char *elementId, Element *elem) { (void)elementId; (void)elem; return 0; } /* [12] +0x30 */
	virtual SceInt32 onPostCreate(const char *elementId, paf::ui::Widget *w) { (void)elementId; (void)w; return 0; } /* [13] +0x34 */
	virtual SceInt32 onPress(const char *elementId, const char *value, paf::ui::Widget *w) { (void)elementId; (void)value; (void)w; return 0; } /* [14] +0x38 */
	virtual void onPostEvent(void) {}                                                   /* [15] +0x3c */
	virtual void onTermPage(void);                                                      /* [16] +0x40 */
	virtual void onEvent(SceInt32 button) { (void)button; }                                      /* [17] +0x44 */

	bool isInitialized(void);
	void setInitialized(void);
	bool isRootPage(void);

	/* the page's data fetched, a step after another, then onPreCreate */
	void initSteps(const PsnInitStepFn *steps, SceInt32 count);
	void runNextInitStep(void);

	void popPage(void);
	void backToMainPage(void);
	void openSubPage(const char *xmlName, const char *pageId);
	void signOut(void);
	void onSignedOut(void);
	void openPlusDialog(void);

	void setupTitle(void);
	void setupBackButton(void);
	void applyTitle(void);
	void onTitleTextLayout(void);

	void adjustButtonStyle(const char *elementId, paf::ui::Widget *widget);
	void setStaticText(paf::ui::Widget *widget, SceUInt32 rcoHash, float height, bool showBusy);
	void setNoticeText(paf::ui::Widget *widget, const char *id, SceUInt32 rcoHash, float topMargin,
		float bottomMargin, SceInt32 flags);
	void setFieldHint(paf::ui::Widget *widget, SceUInt32 rcoHash);
	void setupPasswordField(paf::ui::Widget *widget, paf::vector<CommonGuiListDialogItem> *items);
	void formatErrorString(SceInt32 errorCode, paf::wstring *outStr);

	bool m_active;                  /* +0x04 */
	SceInt32 m_pageIndex;           /* +0x08 */
	const char *m_pageId;           /* +0x0c */
	paf::ui::Widget *m_pageWidget;  /* +0x10 */
	paf::ui::Widget *m_titleWidget; /* +0x14 */
	bool m_hasTitle;                /* +0x18 */
	bool m_isOpened;                /* +0x19: activated once */
	bool m_isPopPending;            /* +0x1a: popped before that */
	paf::wstring m_titleText;       /* +0x1c */
	bool m_ready;                   /* +0x28 */
	const PsnInitStepFn *m_initSteps; /* +0x2c */
	SceInt32 m_initStepCount;       /* +0x30 */
	SceInt32 m_initStepIdx;         /* +0x34 */
	bool m_needRefresh;             /* +0x38 */
	PsnPageContext *m_context;      /* +0x3c */
};

/* true for a page still on the stack */
bool psnIsPageOpen(PsnPageHandlerBase *page);

/* a request's end passed on to a method of the page */
class PsnPageAsyncCallback : public PsnAsyncCallback {
public:
	typedef void (PsnPageHandlerBase::*Method)(void);

	PsnPageAsyncCallback(PsnPageHandlerBase *page, Method method) : m_page(page), m_method(method)
	{
	}

	virtual void onComplete(SceInt32 result)
	{
		(void)result;
		if (m_page != NULL && m_method != NULL)
			(m_page->*m_method)();
	}

	PsnPageHandlerBase *m_page;
	Method m_method;
};

/* a request's result passed on to a method of an object */
template <typename T>
class PsnMemberCallback : public PsnAsyncCallback {
public:
	typedef void (T::*Method)(SceInt32 result);

	PsnMemberCallback(T *obj, Method method) : m_obj(obj), m_method(method)
	{
	}

	virtual void onComplete(SceInt32 result)
	{
		if (m_obj != NULL && m_method != NULL)
			(m_obj->*m_method)(result);
	}

	T *m_obj;
	Method m_method;
};

/* a widget's event passed on to a method of the page */
class PsnPageEventListener : public paf::ui::EventListener {
public:
	typedef void (PsnPageHandlerBase::*Method)(void);

	PsnPageEventListener(PsnPageHandlerBase *page, Method method) : m_page(page), m_method(method)
	{
	}

	virtual int32_t Do(int32_t id, paf::ui::Handler *self, paf::ui::Event *event)
	{
		(void)id;
		(void)self;
		(void)event;
		if (m_killed)
			return PAF_UI_ERROR_LISTENER_KILLED;
		(m_page->*m_method)();
		return 0;
	}

	PsnPageHandlerBase *m_page;
	Method m_method;
};

/* a dialog's end passed on to a method of the page, while the page is open */
class PsnPageDialogHandler : public CommonGuiDialogHandler {
public:
	typedef void (PsnPageHandlerBase::*Method)(void);

	PsnPageDialogHandler(PsnPageHandlerBase *page, Method method) : m_page(page), m_method(method)
	{
	}

	/* in psn_page_manager.cpp */
	virtual void operator()(SceInt32 dialogId, SceInt32 button);

	PsnPageHandlerBase *m_page;
	Method m_method;
};

/* ---- PSN Form Page Base (vtable @ 0x81281b5c, 19 slots) ---- */
class PsnFormPageBase : public PsnPageHandlerBase {
public:
	PsnFormPageBase();
	virtual ~PsnFormPageBase() {}
	virtual SceInt32 onSend(void) = 0;                                                   /* [18] +0x48 */

	/* what every form's onPostCreate and onPress start or end with: its buttons */
	SceInt32 setupFormWidget(const char *elementId, paf::ui::Widget *w);
	SceInt32 pressFormButton(const char *elementId);
	void enableSendButton(void);
	void disableSendButton(void);
	void onSendComplete(SceInt32 result, bool forceSignin);
	SceInt32 validateEmail(const paf::wstring &email);
	SceInt32 validatePassword(const paf::wstring &pw, const paf::wstring &signinId);
	static void setLabelValidColor(paf::ui::Widget *label, bool valid);

	bool m_sendEnabled;               /* +0x40 */
	paf::ui::Widget *m_sendButton;    /* +0x44 */
	paf::ui::Widget *m_policiesBtn;   /* +0x48 */
};

/* ---- PSN HTTP Client (0x8107068a..0x81070870) ---- */
class PsnHttpClient;
class PsnHttpJobItem;

class PsnHttpCallback {
public:
	virtual ~PsnHttpCallback() {}
	virtual void onHttpComplete(PsnHttpJobItem *job, SceInt32 result) = 0;
};

/* a request's end passed on to a method of an object, with a value of the caller's */
template <typename T>
class PsnHttpMemberCallback : public PsnHttpCallback {
public:
	typedef void (T::*Method)(PsnHttpJobItem *job, SceInt32 result, void *userdata);

	PsnHttpMemberCallback(T *obj, Method method, void *userdata = NULL)
		: m_obj(obj), m_method(method), m_userdata(userdata)
	{
	}

	virtual void onHttpComplete(PsnHttpJobItem *job, SceInt32 result)
	{
		if (m_obj != NULL && m_method != NULL)
			(m_obj->*m_method)(job, result, m_userdata);
	}

	T *m_obj;
	Method m_method;
	void *m_userdata;
};

class PsnHttpJobItem : public paf::job::JobItem {
public:
	PsnHttpJobItem(PsnHttpClient *owner, const char *url, SceInt32 flags, PsnHttpCallback *cb);
	virtual ~PsnHttpJobItem();

	virtual void Cancel();
	virtual int32_t Run();
	virtual void Finish(int32_t result);
	virtual void notifyCallback(SceInt32 result);

	SceInt32 readChunked(void);
	SceInt32 readFixed(SceSize size);
	SceInt32 executeHttp(void);

	/* what the server sent, a zero after it unless the request's flags say not to */
	paf::common::SharedPtr<paf::Buffer> getBody(void)
	{
		return m_buffer;
	}

	PsnHttpClient *m_owner;                               /* +0x1c */
	paf::memory::HeapAllocator *m_alloc;                  /* +0x20 */
	paf::string m_url;                                    /* +0x24 */
	SceInt32 m_flags;                                     /* +0x30 */
	PsnHttpCallback *m_cb;                                /* +0x34 */
	paf::common::SharedPtr<paf::HttpFile> m_httpFile;     /* +0x38 */
	paf::common::SharedPtr<paf::Buffer> m_buffer;         /* +0x40 */
};

class PsnHttpClient {
public:
	PsnHttpClient(paf::memory::HeapAllocator *alloc, paf::job::JobQueue *queue);
	virtual ~PsnHttpClient();

	void request(const char *url, SceInt32 flags, PsnHttpCallback *cb);
	void cancelAll(void);

	paf::memory::HeapAllocator *m_alloc;                      /* +0x04 */
	paf::job::JobQueue *m_queue;                              /* +0x08 */
	paf::list<paf::common::SharedPtr<paf::job::JobItem> > m_jobs; /* +0x0c */
};

/* ---- Core Plugin & Manager Functions ---- */
paf::Plugin *psnGetPlugin(void);

/* psn_account_manager.cpp */
void psnAccountManagerInit(paf::Plugin *plugin);
void psnAccountManagerStart(void);
void psnAccountManagerStop(void);
void psnAccountManagerExit(void);
SceInt32 psnAccountManagerGetInitResult(void);
bool psnAccountManagerIsBusy(void);
bool psnAccountManagerIsSignedIn(void);
bool psnAccountManagerIsSessionError(SceInt32 err);
bool psnAccountManagerHasSubaccount(void);
SceInt32 psnAccountManagerGetLocale(void);
SceInt32 psnAccountManagerGetAccountType(void);
bool psnAccountManagerIsMasterAccount(void);
SceInt32 psnAccountManagerGetSubaccountCount(void);
SceInt32 psnAccountManagerGetRegionCode(void);
const wchar_t *psnAccountManagerGetMasterSigninId(void);
const wchar_t *psnAccountManagerGetOnlineId(void);
const wchar_t *psnAccountManagerGetSubaccountSigninId(SceInt32 index);
void psnAccountManagerInitSession(PsnAsyncCallback *cb);
void psnAccountManagerAuthenticate(PsnAsyncCallback *cb);
void psnAccountManagerChangePassword(const paf::wstring &newPw, PsnAsyncCallback *cb);
void psnAccountManagerChangeSubaccountPassword(SceInt32 subIdx, const paf::wstring &newPw, PsnAsyncCallback *cb);
void psnAccountManagerQueryFriendPrivacy(PsnAsyncCallback *cb);
SceInt32 psnAccountManagerGetFriendPrivacy(void);
void psnAccountManagerSetFriendPrivacy(SceInt32 level, PsnAsyncCallback *cb);
void psnAccountManagerQueryActivityPrivacy(PsnAsyncCallback *cb);
SceInt32 psnAccountManagerGetActivityPrivacy(void);
void psnAccountManagerSetActivityPrivacy(SceInt32 level, PsnAsyncCallback *cb);
void psnAccountManagerQueryTrophyPrivacy(PsnAsyncCallback *cb);
SceInt32 psnAccountManagerGetTrophyPrivacy(void);
void psnAccountManagerSetTrophyPrivacy(SceInt32 level, PsnAsyncCallback *cb);
bool psnAccountManagerHasTrophyPrivacy(void);
void psnAccountManagerQueryMessageSetting(PsnAsyncCallback *cb);
SceInt32 psnAccountManagerGetFriendRequest(void);
SceInt32 psnAccountManagerGetMessageReceive(void);
void psnAccountManagerSetMessageSetting(SceInt32 friendReq, SceInt32 msgRecv, PsnAsyncCallback *cb);
void psnAccountManagerRefreshLocale(void);
bool psnAccountManagerHasPurchaseLimit(void);
bool psnAccountManagerHasVideoService(void);
bool psnAccountManagerHasVideoService2(void);
bool psnAccountManagerIsAutoUpdateAvailable(void);
void psnAccountManagerFetchNsxVideoXml(PsnAsyncCallback *cb);
bool psnAccountManagerCanRestrictContent(void);
void psnAccountManagerGetPurchaseLimits(SceUInt32 *outCount, const SceInt32 **outLimits);
void psnAccountManagerFormatCurrency(wchar_t *outBuf, SceInt32 maxLen, SceInt32 amount);
struct PsnPanelInfo {
	SceInt32 id;
	SceUInt32 color;
	const char *url;
};
void psnAccountManagerFetchPanelCategories(PsnAsyncCallback *cb);
void psnAccountManagerFetchPanelRange(SceUInt32 catIdx, SceUInt32 startIdx, SceUInt32 endIdx, PsnAsyncCallback *cb);
bool psnAccountManagerHasPanelCategory(SceUInt32 catIdx);
SceInt32 psnAccountManagerGetPanelCount(SceUInt32 catIdx);
SceInt32 psnAccountManagerGetPanelInfo(SceInt32 catIdx, SceInt32 itemIdx, PsnPanelInfo *outInfo);
void psnAccountManagerSetProfilePanel(const paf::wstring *langArr, const paf::wstring *aboutMe, const SceInt32 *avatarId, const SceInt32 *panelId, PsnAsyncCallback *cb);
void psnAccountManagerGetSubaccountControls(SceInt32 subIdx, bool *outContentRestrict, bool *outChatRestrict, SceInt32 *outPurchaseLimit);
void psnAccountManagerSetSubaccountControls(SceInt32 subIdx, bool chatRestrict, bool contentRestrict, SceInt32 limitIdx, PsnAsyncCallback *cb);
void psnAccountManagerSetActivation(SceInt32 contentType, bool activate, PsnAsyncCallback *cb);
bool psnAccountManagerHasAccount(void);
const char *psnAccountManagerGetCountryCode(void);
const char *psnAccountManagerGetAccountLangCode(void);
const char *psnAccountManagerGetLangCode(SceInt32 locale);
void psnAccountManagerSetLocale(SceInt32 locale);
SceInt32 psnAccountManagerGetAvatarId(void);
SceInt32 psnAccountManagerGetPanelId(void);
const char *psnAccountManagerGetPanelUrl(void);
void psnAccountManagerLaunchSignup(void (*cb)(SceInt32), bool isQuick);
struct PsnAvatarCategoryInfo {
	SceInt32 id;
	const char *name;
};
struct PsnAvatarItemInfo {
	SceInt32 id;
	const char *url;
};
void psnAccountManagerFetchAvatarCategories1(PsnAsyncCallback *cb);
void psnAccountManagerFetchAvatarCategories2(PsnAsyncCallback *cb);
void psnAccountManagerFetchAvatarCategories3(PsnAsyncCallback *cb);
SceUInt32 psnAccountManagerGetAvatarCategoryCount(void);
SceInt32 psnAccountManagerGetAvatarCategoryInfo(SceUInt32 idx, PsnAvatarCategoryInfo *outInfo);
bool psnAccountManagerHasAvatarCategory(SceUInt32 idx);
SceInt32 psnAccountManagerGetAvatarCount(SceUInt32 idx);
void psnAccountManagerFetchAvatarRange(SceUInt32 catIdx, SceUInt32 startIdx, SceUInt32 endIdx, PsnAsyncCallback *cb);
SceInt32 psnAccountManagerGetAvatarInfo(SceInt32 catIdx, SceInt32 itemIdx, PsnAvatarItemInfo *outInfo);
bool psnAccountManagerIsTwitterRestricted(void);
void psnAccountManagerFetchTwitterAuth(PsnAsyncCallback *cb);
void psnAccountManagerDeleteTwitterAccount(PsnAsyncCallback *cb);
const wchar_t *psnAccountManagerGetAboutMe(void);
const wchar_t *psnAccountManagerGetDefaultLanguage(void);
const wchar_t *psnAccountManagerGetLanguageName(SceInt32 langId);
const wchar_t *psnAccountManagerGetMyLanguage1(void);
const wchar_t *psnAccountManagerGetMyLanguage2(void);
const wchar_t *psnAccountManagerGetMyLanguage3(void);
const char *psnAccountManagerGetAvatarUrl(void);
SceUInt32 psnAccountManagerGetPanelColor(void);
void psnAccountManagerSetAvatar(SceInt32 avatarId, const char *url, PsnAsyncCallback *cb);
void psnAccountManagerCancelRequest(void);
/* a country's two letters, the first in the upper byte */
enum PsnCountryId {
	PSN_COUNTRY_CA = 0x6361,
	PSN_COUNTRY_HK = 0x686B,
	PSN_COUNTRY_JP = 0x6A70,
	PSN_COUNTRY_KR = 0x6B72,
	PSN_COUNTRY_TW = 0x7477,
	PSN_COUNTRY_US = 0x7573
};
SceInt32 psnAccountManagerGetCountryId(void);
const wchar_t *psnAccountManagerGetCountryName(void);
const wchar_t *psnAccountManagerGetGender(void);
SceInt32 psnAccountManagerGetLocaleFromName(const wchar_t *langName);
const wchar_t *psnAccountManagerGetLanguageDisplayName(SceInt32 locale);
const wchar_t *psnAccountManagerGetCurrentLanguageName(void);
void psnAccountManagerGetAvailableLanguages(SceInt32 *outCount, const SceInt32 **outLocales);
SceInt32 psnAccountManagerGetNameOrder(void);
SceInt32 psnAccountManagerGetAddressFormatType(void);
SceInt32 psnAccountManagerGetPostcodeKeyboardType(void);
bool psnAccountManagerHasPostcodeSearch(void);
bool psnAccountManagerHasOptin(void);
bool psnAccountManagerHasOptinPartner(void);
bool psnAccountManagerIsNameReadOnly(void);
bool psnAccountManagerHasStateList(void);
void psnAccountManagerGetStateList(SceInt32 *outCount, const paf::wstring **outList);
bool psnAccountManagerHasCityList(void);
void psnAccountManagerGetCityList(const paf::wstring *state, SceInt32 *outCount, const paf::wstring **outList);
const wchar_t *psnAccountManagerGetMaskedPassword(void);
const wchar_t *psnAccountManagerGetFirstName(void);
const wchar_t *psnAccountManagerGetLastName(void);
const wchar_t *psnAccountManagerGetAddress1(void);
const wchar_t *psnAccountManagerGetAddress2(void);
const wchar_t *psnAccountManagerGetAddress3(void);
const wchar_t *psnAccountManagerGetCity(void);
const wchar_t *psnAccountManagerGetState(void);
const wchar_t *psnAccountManagerGetPostcode(void);
void psnAccountManagerSearchPostcode(const paf::wstring *postcode, PsnAsyncCallback *cb);
const wchar_t *psnAccountManagerGetSearchAddress1(void);
const wchar_t *psnAccountManagerGetSearchCity(void);
const wchar_t *psnAccountManagerGetSearchState(void);
SceInt32 psnAccountManagerGetOptin(void);
SceInt32 psnAccountManagerGetOptinPartner(void);
bool psnAccountManagerHasEmailVerifyNotice(void);
void psnAccountManagerFetchAccountInfo(PsnAsyncCallback *cb);
void psnAccountManagerFetchLanguageInfo(PsnAsyncCallback *cb);
void psnAccountManagerFetchNameInfo(PsnAsyncCallback *cb);
void psnAccountManagerFetchStateCityList(PsnAsyncCallback *cb);
void psnAccountManagerFetchAddressInfo(PsnAsyncCallback *cb);
void psnAccountManagerFetchOptinInfo(PsnAsyncCallback *cb);
void psnAccountManagerCheckLanguageEula(SceInt32 locale, PsnAsyncCallback *cb);
void psnAccountManagerAcceptLanguageEula(SceInt32 locale, PsnAsyncCallback *cb);
void psnAccountManagerSetLanguage(SceInt32 locale, PsnAsyncCallback *cb);
void psnAccountManagerChangeSigninId(const paf::wstring *newId, PsnAsyncCallback *cb);
static inline void psnAccountManagerChangeAccountPassword(const paf::wstring *newPw, PsnAsyncCallback *cb)
{
	if (newPw != NULL)
		psnAccountManagerChangePassword(*newPw, cb);
}
void psnAccountManagerSetName(const paf::wstring *firstName, const paf::wstring *lastName, PsnAsyncCallback *cb);
void psnAccountManagerSetAddress(const paf::wstring *addr1, const paf::wstring *addr2,
	const paf::wstring *addr3, const paf::wstring *city, const paf::wstring *state,
	const paf::wstring *postcode, PsnAsyncCallback *cb);
void psnAccountManagerSetOptin(SceInt32 optin, SceInt32 optinPartner, PsnAsyncCallback *cb);
void psnAccountManagerFetchSigninResult(PsnAsyncCallback *cb);
SceInt32 psnAccountManagerGetLastServerError(void);
void psnAccountManagerResetCommerce2(void);
bool psnAccountManagerIsCommerce2SessionValid(void);
bool psnAccountManagerIsDialogBusy(void);
void psnAccountManagerDeleteSession(PsnAsyncCallback *cb);
SceInt32 psnAccountManagerGetSigninError(void);
bool psnAccountManagerIsSessionActive(void);
SceInt32 psnAccountManagerVerifyPassword(const paf::string &pw, PsnAsyncCallback *cb);
SceInt32 psnAccountManagerGetDrmResult(void);
void psnAccountManagerRefreshSignInState(void);
bool psnAccountManagerIsAnyJobOrDialogBusy(void);
extern paf::Plugin *g_psnPlugin;

/* psn_commerce_http.cpp */
class PsnCommerce2Request {
public:
	typedef SceInt32 (*CreateReqFn)(SceUInt32 ctxId, SceUInt32 *outReqId);
	typedef SceInt32 (*RecvFn)(SceUInt32 reqId, void *buf, SceSize bufSize, SceSize *outSize);

	PsnCommerce2Request(const char *name, CreateReqFn createFn, RecvFn recvFn)
		: m_name(name), m_refCount(0), m_createFn(createFn), m_recvFn(recvFn) {}
	virtual ~PsnCommerce2Request() {}
	virtual SceInt32 send(SceUInt32 reqId) = 0;

	const char *m_name;
	SceInt32 m_refCount;
	CreateReqFn m_createFn;
	RecvFn m_recvFn;
};

class PsnCommerce2Callback {
public:
	PsnCommerce2Callback() : m_refCount(0) {}
	virtual ~PsnCommerce2Callback() {}
	virtual void onCommerce2Complete(SceInt32 result, PsnCommerce2Request *req,
					 const void *buf, SceSize size) = 0;

	SceInt32 m_refCount;
};

class PsnHttpXmlRequest {
public:
	explicit PsnHttpXmlRequest(const char *name) : m_name(name) {}
	virtual ~PsnHttpXmlRequest() {}
	virtual SceInt32 execute(SceInt32 reqId) = 0;

	const char *m_name;
};

class PsnHttpXmlCallback {
public:
	virtual ~PsnHttpXmlCallback() {}
	virtual void onHttpXmlComplete(SceInt32 result, PsnHttpXmlRequest *req) = 0;
};

void psnCommerce2Init(void);
void psnCommerce2ResetState(void);
void psnCommerce2Abort(void);
void psnCommerce2Term(void);
bool psnCommerce2IsBusy(void);
void psnCommerce2Enqueue(PsnCommerce2Request *req, PsnCommerce2Callback *cb);
SceInt32 psnCommerce2GetSessionInfo(void);
void psnHttpXmlInit(void);
void psnHttpXmlResetState(void);
void psnHttpXmlAbort(void);
void psnHttpXmlTerm(void);
bool psnHttpXmlIsBusy(void);
void psnHttpXmlEnqueue(PsnHttpXmlRequest *req, PsnHttpXmlCallback *cb);
PsnHttpXmlRequest *psnHttpXmlCreateGetAvatarCategories(SceInt32 locale);
void psnHttpXmlGetCategoriesResult(PsnHttpXmlRequest *req, SceUInt32 *outCount, void **outData);
PsnHttpXmlRequest *psnHttpXmlCreateGetAvatarList(SceInt32 catId, SceInt32 locale,
						 SceInt32 startIndex, SceUInt32 maxCount,
						 SceInt32 authReqId, SceInt32 entitlementId);
void psnHttpXmlGetAvatarListResult(PsnHttpXmlRequest *req, SceInt32 *outCatId, SceInt32 *outStart,
				   void **outIds, void **outUrls, SceUInt32 *outMax,
				   SceUInt32 *outCount, SceInt32 *outHasMore);
PsnHttpXmlRequest *psnHttpXmlCreateGetPanelCategories(SceInt32 locale);
PsnHttpXmlRequest *psnHttpXmlCreateGetPanelList(SceInt32 catId, SceInt32 locale,
						SceInt32 startIndex, SceUInt32 maxCount);
void psnHttpXmlGetPanelListResult(PsnHttpXmlRequest *req, SceInt32 *outCatId, SceInt32 *outStart,
				  void **outIds, void **outUrls, void **outColors,
				  SceUInt32 *outMax, SceUInt32 *outCount);
PsnHttpXmlRequest *psnHttpXmlCreateGetProfile(SceInt32 flags);
void psnHttpXmlGetProfileResult(PsnHttpXmlRequest *req, void **outProfile);
PsnHttpXmlRequest *psnHttpXmlCreateUpdateProfile(const char *aboutMe, const SceInt32 *langIds,
						 const char *statusMsg, const SceInt32 *avatarId,
						 const void *panelColor, SceInt32 platformType,
						 const SceInt32 *panelId);
void psnHttpXmlGetUpdateProfileResult(PsnHttpXmlRequest *req, void **outProfile);
PsnHttpXmlRequest *psnHttpXmlCreateSetAvatar(SceInt32 avatarId, const char *url,
					     SceInt32 platformType, SceInt32 authReqId,
					     SceInt32 entitlementId);
void psnHttpXmlGetSetAvatarResult(PsnHttpXmlRequest *req, SceInt32 *outAvatarId,
				  const char **outUrl);
void psnNetCtlInit(void);
void psnNetCtlTerm(void);
SceInt32 psnNetCtlGetInitResult(void);
void psnCloseBusyDialog(void);
void psnLaunchSigninPlugin(SceInt32 priority);
void psnOnSigninComplete(SceInt32 result, void *arg);
void psnBeginInitSequence(bool showWaitDialog, PsnDeactivateCallback *cb);
void psnDeactivateAllSystems(PsnDeactivateCallback *cb);
void psnAbortAllJobs(void);

/* psn_page_manager.cpp */
void psnPageManagerInit(paf::Plugin *plugin);
void psnPageManagerStart(void);
void psnPageManagerStop(void);
void psnPageManagerExit(void);
void psnPageManagerOnPageOpen(const char *pageId, SceInt32 mode, paf::ui::Widget *pageWidget);
void psnPageManagerOnPageActivate(const char *pageId, SceInt32 mode);
void psnPageManagerOnPageDeactivate(const char *pageId, SceInt32 mode);
SceInt32 psnPageManagerOnCheckVisible(const char *elementId, bool *visible);
SceInt32 psnPageManagerOnGetValue(const char *elementId, Element *elem);
SceInt32 psnPageManagerOnPostCreate(const char *elementId, paf::ui::Widget *widget);
SceInt32 psnPageManagerOnPress(const char *elementId, const char *value, paf::ui::Widget *widget);
SceInt32 psnPageManagerOnEvent(void *event);
void psnPageManagerOpenPolicies(void);
void psnSetButtonSound(paf::ui::Widget *widget, SceUInt32 soundHash);
void psnOpenBusyDialog(void);
/* the text and the marks of the dialog for the error in type */
void psnFillErrorDialogParam(CommonGuiMessageDialogParam *param);
void psnShowErrorDialog(SceInt32 err, CommonGuiDialogHandler *handler);
void psnShowValidationError(SceInt32 flags);
bool psnIsVitaTv(void);
void psnSetChangeSubaccountTarget(SceInt32 index);
void psnSetChangePasswordTarget(SceInt32 target);
void psnReloadPage(void);
void psnClosePlusDialog(void);
void psnLockInput(void);
SceInt32 psnOpenPasswordPrompt(void (*cb)(SceInt32, void *), void *userdata);
void psnShowErrorDialogModal(SceInt32 errorCode);
paf::cache::CacheManager *psnPageManagerGetImageCache(void);
extern PsnHttpClient *g_psnPageHttpClient;
extern void *g_psnImageCache;

typedef void (*PsnPanelSelectCallback)(SceInt32 panelId, const char *url, SceUInt32 color);
void psnSetPanelSelectCallback(PsnPanelSelectCallback cb);
typedef void (*PsnAvatarSelectCallback)(SceInt32 avatarId, const char *url);
void psnSetAvatarSelectCallback(PsnAvatarSelectCallback cb);
typedef void (*PsnEulaCallback)(bool accepted);
void psnSetEulaLocale(SceInt32 locale);
void psnSetEulaCallback(PsnEulaCallback cb);

/* Page factories (Wave 14.2a, 14.2b, 14.2c) */
PsnPageHandlerBase *psnCreateFacebookPage(void);
PsnPageHandlerBase *psnCreatePoliciesPage(void);
PsnPageHandlerBase *psnCreateSubaccountPage(void);
PsnPageHandlerBase *psnCreatePrivacyPage(void);
PsnPageHandlerBase *psnCreateChangePasswordPage(void);
PsnPageHandlerBase *psnCreateActivationPage(void);
PsnPageHandlerBase *psnCreateAutoUpdatePage(void);
PsnPageHandlerBase *psnCreateChangeSubaccountPage(void);
PsnPageHandlerBase *psnCreatePanelPage(void);
PsnPageHandlerBase *psnCreateAvatarPage(void);
PsnPageHandlerBase *psnCreateEulaPage(void);
PsnPageHandlerBase *psnCreateMainPage(void);
PsnPageHandlerBase *psnCreatePolicyViewPage(void);
void psnTwitterInit(void);
void psnTwitterExit(void);
PsnPageHandlerBase *psnCreateTwitterPage(void);
PsnPageHandlerBase *psnCreateTwitterDeletePage(void);
PsnPageHandlerBase *psnCreateProfilePage(void);
PsnPageHandlerBase *psnCreateAccountInfoPage(void);

/* PsnAddressInfo (0x81088730..0x81088a96) */
class PsnAddressInfo {
public:
	explicit PsnAddressInfo(const char *prefix);
	bool isFieldVisible(const char *elementId) const;
	void reorderFields(void) const;

	paf::string m_prefix;
	const char *const *m_fields;
	SceUInt32 m_fieldCount;
};

/* the text's letters in lower or upper case */
static inline paf::string psnToLower(paf::string text)
{
	paf::string ret(text);
	for (SceSize i = 0; i < ret.size(); ++i) {
		if (ret[i] >= 'A' && ret[i] <= 'Z')
			ret[i] += 'a' - 'A';
	}
	return ret;
}

static inline paf::string psnToUpper(paf::string text)
{
	paf::string ret(text);
	for (SceSize i = 0; i < ret.size(); ++i) {
		if (ret[i] >= 'a' && ret[i] <= 'z')
			ret[i] -= 'a' - 'A';
	}
	return ret;
}

/* psn_ui_util.cpp */
/* how the pages load an image: from a file, or through what opens it */
class PsnImageOption : public paf::cache::CacheImage::Option {
public:
	PsnImageOption(paf::cache::CacheBase::OpenFunc openFunc = NULL)
	{
		auto_delete = true;
		retry = true;
		retry_count = -1;
		reserved = true;
		read_size = 0;
		read_offset = 0;
		max_size_kb = 0;
		open_func = openFunc;
		open_userdata = NULL;
		sub_rect = paf::image::ImageRect(0, 0, 0, 0);
		scale.w = 0;
		scale.h = 0;
		resize_type = static_cast<paf::image::ImageResizeType>(0);
		direct_load = true;
		image_order = static_cast<ImageOrder>(0);
		image_order_param = -1;
		check_image = NULL;
		check_image_userdata = NULL;
		surface_flag = false;
	}
};

struct PsnImageCacheParam {
	const char *name;
	SceSize memSize;
	SceSize poolSize;
	SceSize maxItems;
	SceSize totalSize;
};
struct PsnGridListViewParam {
	paf::Plugin *plugin;
	paf::ui::ListView *listView;
	SceInt32 type;
	paf::cache::CacheManager *cacheHandle;
	SceUInt32 itemTemplateHash;
	SceInt32 itemCount;
	paf::math::v2 cellSize;
	SceInt32 columns;
	SceInt32 (*getInfoFn)(SceInt32 idx, const char **outUrl, SceUInt32 *outColor);
	void (*requestRangeFn)(SceInt32 startIdx, PsnAsyncCallback *cb);
	void (*onSelectFn)(SceInt32 idx);
	void (*onErrorFn)(SceInt32 err);
};
class PsnImageCacheCallback {
public:
	virtual ~PsnImageCacheCallback() {}
	virtual void onCacheFinish(SceInt32 result, const paf::string &path) = 0;
};

template <typename T>
class PsnImageCacheMemberCallback : public PsnImageCacheCallback {
public:
	typedef void (T::*Callback)(SceInt32 result, const paf::string &path);
	PsnImageCacheMemberCallback(T *obj, Callback fn) : m_obj(obj), m_fn(fn) {}
	virtual ~PsnImageCacheMemberCallback() {}
	virtual void onCacheFinish(SceInt32 result, const paf::string &path)
	{
		if (m_obj != NULL && m_fn != NULL)
			(m_obj->*m_fn)(result, path);
	}
	T *m_obj;
	Callback m_fn;
};

template <typename T>
class PsnMemberEventListener : public paf::ui::EventListener {
public:
	typedef void (T::*Callback)(paf::ui::Event *e);
	PsnMemberEventListener(T *obj, Callback fn) : m_obj(obj), m_fn(fn) {}
	virtual ~PsnMemberEventListener() {}
	virtual int32_t Do(int32_t, paf::ui::Handler *, paf::ui::Event *e)
	{
		(m_obj->*m_fn)(e);
		return 0;
	}
	T *m_obj;
	Callback m_fn;
	void *m_userdata;	/* never set nor read */
};

void *psnImageCacheCreate(const PsnImageCacheParam *param);
void psnImageCacheDestroy(void *cache);
paf::cache::CacheManager *psnImageCacheGetHandle(void *cache);
void psnImageCacheSetCallback(void *cache, PsnImageCacheCallback *cb);
void psnImageCacheSetDestroyCallback(void *cache, void (*cb)(void));
void psnImageCacheClear(void *cache);
void psnSetupImageGridListView(const PsnGridListViewParam *param);
void psnTermImageGridListView(void);

static inline paf::math::v4 psnUnpackColor(uint32_t rgba)
{
	uint16x8_t wide = vmovl_u8(vreinterpret_u8_u32(vdup_n_u32(rgba)));
	return paf::math::v4(sce::Vectormath::Simd::Aos::Vector4(
		vmulq_f32(vcvtq_f32_u32(vmovl_u16(vget_low_u16(wide))),
			  vdupq_n_f32(1.0f / 255.0f))));
}

#endif /* VSH_APP_SETTINGS_PSN_SETTINGS_INTERNAL_H */
