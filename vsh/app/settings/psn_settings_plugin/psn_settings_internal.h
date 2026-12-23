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
int32_t SceNpCommon_F585C86C(void);
int32_t sceNpCommerce2Init(void);
int32_t sceNpCommerce2Term(void);
int32_t sceNpCommerce2AbortReq(SceUInt32 reqId);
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

/* Shared settings helper */
paf::memory::HeapAllocator *GetGlobalHeapAllocator(void);
}

void endTextFieldEdit(void);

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

/* ---- PSN Async Callback Interface ---- */
class PsnAsyncCallback {
public:
	virtual ~PsnAsyncCallback() {}
	virtual void onComplete(SceInt32 result) = 0;
};

/* ---- PSN Page Handler Base (vtable @ 0x812818b8, 18 slots) ---- */
class PsnPageHandlerBase {
public:
	PsnPageHandlerBase();
	virtual ~PsnPageHandlerBase();                                                      /* [0..1] D1/D0 */
	virtual void onEnter(void) {}                                                       /* [2] +0x08 */
	virtual void onLeave(void) {}                                                       /* [3] +0x0c */
	virtual void onPageInit(void);                                                      /* [4] +0x10 */
	virtual void onPreCreate(void);                                                     /* [5] +0x14 */
	virtual void onPostInit(void) {}                                                    /* [6] +0x18 */
	virtual void onPageResume(void) {}                                                  /* [7] +0x1c */
	virtual void onBack(void) {}                                                        /* [8] +0x20 */
	virtual void onPageClose(void) {}                                                   /* [9] +0x24 */
	virtual void onCancel(void) {}                                                      /* [10] +0x28 */
	virtual SceInt32 onCheckVisible(const char *elementId, bool *visible) { (void)elementId; *visible = true; return 0; } /* [11] +0x2c */
	virtual SceInt32 onGetValue(const char *elementId, Element *elem) { (void)elementId; (void)elem; return 0; } /* [12] +0x30 */
	virtual void onPostCreate(const char *elementId, paf::ui::Widget *w) { (void)elementId; (void)w; } /* [13] +0x34 */
	virtual SceInt32 onPress(const char *elementId, const char *value, paf::ui::Widget *w) { (void)elementId; (void)value; (void)w; return 0; } /* [14] +0x38 */
	virtual void onPostEvent(void) {}                                                   /* [15] +0x3c */
	virtual void onTermPage(void);                                                      /* [16] +0x40 */
	virtual SceInt32 onEvent(void *) { return 0; }                                      /* [17] +0x44 */

	bool isInitialized(void) const { return m_ready; }
	void setInitialized(void) { m_ready = true; }

	bool m_active;                  /* +0x04 */
	SceInt32 m_pageIndex;           /* +0x08 */
	const char *m_pageId;           /* +0x0c */
	paf::ui::Widget *m_pageWidget;  /* +0x10 */
	paf::ui::Widget *m_titleWidget; /* +0x14 */
	bool m_hasTitle;                /* +0x18 */
	bool m_isClosing;               /* +0x19 */
	bool m_isBusy;                  /* +0x1a */
	paf::wstring m_titleText;       /* +0x1c */
	bool m_ready;                   /* +0x28 */
	void *m_initSteps;              /* +0x2c */
	SceInt32 m_initStepCount;       /* +0x30 */
	SceInt32 m_initStepIdx;         /* +0x34 */
	bool m_needRefresh;             /* +0x38 */
	SceInt32 m_pageState;           /* +0x3c */
};

typedef void (*PsnInitStepFn)(PsnAsyncCallback *cb);

/* ---- PSN Form Page Base (vtable @ 0x81281b5c, 19 slots) ---- */
class PsnFormPageBase : public PsnPageHandlerBase {
public:
	PsnFormPageBase();
	virtual ~PsnFormPageBase() {}
	virtual void onPostCreate(const char *elementId, paf::ui::Widget *w);
	virtual SceInt32 onPress(const char *elementId, const char *value, paf::ui::Widget *w);
	virtual SceInt32 onSend(void) { return 0; }                                         /* [18] +0x48 */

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
class PsnHttpCallback {
public:
	virtual ~PsnHttpCallback() {}
	virtual void onHttpComplete(SceInt32 result, const void *data, SceSize size) = 0;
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
void psnAccountManagerSetProfilePanel(const SceInt32 *langArr, const wchar_t *aboutMe, SceInt32 avatarId, const SceInt32 *panelId, PsnAsyncCallback *cb);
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
void psnAccountManagerChangeAccountPassword(const paf::wstring *newPw, PsnAsyncCallback *cb);
void psnAccountManagerSetName(const paf::wstring *firstName, const paf::wstring *lastName, PsnAsyncCallback *cb);
void psnAccountManagerSetAddress(const paf::wstring *addr1, const paf::wstring *addr2,
	const paf::wstring *addr3, const paf::wstring *city, const paf::wstring *state,
	const paf::wstring *postcode, PsnAsyncCallback *cb);
void psnAccountManagerSetOptin(SceInt32 optin, SceInt32 optinPartner, PsnAsyncCallback *cb);
void psnAccountManagerFetchSigninResult(PsnAsyncCallback *cb);
SceInt32 psnAccountManagerGetLastServerError(void);
extern paf::Plugin *g_psnPlugin;

/* psn_commerce_http.cpp */
void psnCommerce2Init(void);
void psnCommerce2ResetState(void);
void psnCommerce2Abort(void);
void psnCommerce2Term(void);
bool psnCommerce2IsBusy(void);
void psnHttpXmlInit(void);
void psnHttpXmlAbort(void);
void psnHttpXmlTerm(void);
bool psnHttpXmlIsBusy(void);
void psnNetCtlInit(void);
void psnNetCtlTerm(void);
SceInt32 psnNetCtlGetInitResult(void);
void psnCloseBusyDialog(void);
void psnLaunchSigninPlugin(void (*notifyCb)(SceInt32, void *));
void psnBeginInitSequence(bool showWaitDialog, PsnAsyncCallback *cb);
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
void psnPageInitSteps(PsnPageHandlerBase *page, const PsnInitStepFn *steps, SceInt32 count);
void psnSetButtonSound(paf::ui::Widget *widget, SceUInt32 soundHash);
void psnOpenBusyDialog(void);
void psnShowErrorDialog(SceInt32 err, void *cb);
void psnShowValidationError(SceInt32 flags);
void psnPopPage(PsnPageHandlerBase *page);
void psnForceSignin(PsnPageHandlerBase *page);
bool psnIsVitaTv(void);
void psnAdjustButtonStyle(PsnPageHandlerBase *page, const char *elementId, paf::ui::Widget *widget);
void psnSetStaticText(PsnPageHandlerBase *page, paf::ui::Widget *widget, SceUInt32 rcoHash, SceInt32 flags);
void psnSetNoticeText(PsnPageHandlerBase *page, paf::ui::Widget *widget, const char *id, SceUInt32 rcoHash, SceInt32 flags);
void psnSetFieldHint(PsnPageHandlerBase *page, paf::ui::Widget *widget, SceUInt32 rcoHash);
void psnSetupPasswordField(PsnPageHandlerBase *page, paf::ui::Widget *widget, void *outData);
void psnSetChangeSubaccountTarget(SceInt32 index);
void psnSetChangePasswordTarget(SceInt32 target);
void psnReloadPage(void);
void psnLaunchPsStore(void);
void psnClearSubaccountFocus(void);
bool psnIsAccountDataReady(void);
bool psnIsCurrentPageTop(void);
bool psnIsProfileEditPending(void);
void psnNotifyProfilePanelChanged(void);
void psnMarkInitDone(void);
void psnSignOut(PsnPageHandlerBase *page);
void psnOpenSubPage(PsnPageHandlerBase *page, const char *xmlName, SceInt32 flags);
void psnOpenPasswordPrompt(void (*cb)(SceInt32, void *), void *userdata);
void *psnPageManagerGetImageCache(void);
extern PsnHttpClient *g_psnPageHttpClient;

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

/* psn_ui_util.cpp */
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
	void *cacheHandle;
	SceUInt32 itemTemplateHash;
	SceInt32 itemCount;
	float cellWidth;
	float cellHeight;
	SceInt32 columns;
	SceInt32 (*getInfoFn)(SceInt32 idx, const char **outUrl, SceUInt32 *outColor);
	void (*requestRangeFn)(SceInt32 startIdx, PsnAsyncCallback *cb);
	void (*onSelectFn)(SceInt32 idx);
	void (*onErrorFn)(SceInt32 err);
};
void *psnImageCacheCreate(const PsnImageCacheParam *param);
void psnImageCacheDestroy(void *cache);
void *psnImageCacheGetHandle(void *cache);
void psnImageCacheClear(void *cache);
void psnSetupImageGridListView(const PsnGridListViewParam *param);
void psnTermImageGridListView(void);

#endif /* VSH_APP_SETTINGS_PSN_SETTINGS_INTERNAL_H */
