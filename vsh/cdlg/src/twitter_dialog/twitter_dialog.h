/*
 * SceTwitterDialogPlugin (vs0:sys/external/libcdlg_twitter.suprx): shared internal dialog
 * classes (TwDialogInterface, TwitterSession, TwitterLoginSubPage, TweetPage,
 * TwitterDialogBase, TwitterDialogApp).
 */
#ifndef TWITTER_DIALOG_H
#define TWITTER_DIALOG_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <common_dialog.h>
#include <std/string>
#include <math/using_vectormath/v4.h>
#include <plugin.h>
#include <graphics/surface/surface.h>
#include <graphics/drawobj/plane_obj.h>
#include <widget/core/widget.h>
#include <widget/w_text_box.h>
#include <widget/w_button.h>
#include "../tw_login_dialog/tw_lx.h"
#include "../tw_login_dialog/tw_lx_oauth.h"
#include "../tw_login_dialog/tw_dialog_common.h"

/* Common dialog slot index for Twitter dialog */
#define COMMON_DIALOG_TYPE_TWITTER	20

/* Twitter dialog modes and page IDs */
#define TWITTER_MODE_TWEET		1
#define TWITTER_MODE_LOGIN_ONLY		2

#define TW_PAGE_LOGIN_SUB_ID		0xC1C7F250U
#define TW_PAGE_TWEET_ID		0xD722A12EU

/* TweetPage widget IDParam hashes */
#define TW_WIDGET_GUIDE_TEXT_ID		0xD7A38546U
#define TW_WIDGET_BG_PLANE_ID		0x932F81F5U
#define TW_WIDGET_CONTENT_ROOT_ID	0x19BA934DU
#define TW_WIDGET_HEADER_BOX_ID		0x5D4FD3FAU
#define TW_WIDGET_SCROLL_BOX_ID		0x6116340BU
#define TW_WIDGET_SCROLL_OVERLAY_ID	0x159ED158U
#define TW_WIDGET_PREVIEW_IMG_ID	0xDB873E69U
#define TW_WIDGET_REMOVE_BTN_ID		0x3EA48310U
#define TW_WIDGET_PHOTO_BTN_ID		0x4F558D9DU
#define TW_WIDGET_TWEET_BTN_ID		0x6B9CF3A2U
#define TW_WIDGET_CANCEL_BTN_ID		0x48F498F1U
#define TW_WIDGET_TEXTBOX_ID		0x1A7EF408U
#define TW_TEX_FACEICON_DEFAULT_ID	0xAFDEF9D0U
#define TW_TEX_FACEICON_FRAME_ID	0xD5640137U
#define TW_TEX_FACEICON_BG_ID		0x5427A5D0U
#define TW_TEX_BAR_NORMAL_ID		0x997721D9U
#define TW_TEX_BAR_OVER_ID		0xBFBFC9DAU
#define TW_TEX_BAR_FRAME_ID		0xB8EC0668U
#define TW_TEX_SCROLL_FRAME_ID		0x6019B9EAU
#define TW_STR_WAIT_LOADING_ID		0x632B6733U
#define TW_STR_WAIT_POSTING_ID		0xB608AFF2U

#define TW_EV_BUTTON_DECIDE		0x10000008
#define TW_EV_TEXTBOX_CHANGE		0x1000000B

#define TW_ERROR_NOT_ALLOWED		((SceInt32)0x80107D94)
#define TW_ERROR_PERMISSION_DENIED	((SceInt32)0x80107D95)
#define TW_ERROR_GENERIC_FAIL		((SceInt32)0x8002047F)
#define TW_ERROR_AUTH_RETRY		((SceInt32)0xA0000205)
#define TW_ERROR_CANCELED		((SceInt32)0xA0000204)
#define TW_ERROR_ABORTED		((SceInt32)0xA0000704)

#define TW_APPINFO_KEY_TWITTER_PERM	0x5142196BU
#define TW_APPINFO_ERR_NOT_FOUND	((SceInt32)0x80101005)

#define TW_MAX_TWEET_CHARS		140

/* CommonDialog work memory layout for Twitter dialog */
struct TwitterDialogParam {
	SceUInt32 sdkVersion;
	SceCommonDialogParam commonParam;
	SceInt32 mode;
	const char *initialText;
	const char *initialMediaPath;
	SceCommonDialogColor textColor;
	SceInt32 colorFlag;
	SceInt32 dimHeader;
	SceInt32 disablePhotoImport;
	SceInt32 requireText;
	SceInt32 requirePhoto;
	SceInt32 hideRemoveButton;
	SceInt32 photoFilter;
	SceInt32 reservedFlag;
	SceChar8 reserved[1156];
};

struct TwitterDialogResult {
	SceInt32 result;
	SceInt32 errorCode;
	SceChar8 reserved[32];
};

struct CommonDialogTwitterParam {
	SceInt32 state;
	SceUInt32 flags;
	SceInt32 subDialogState;
	SceInt32 abortRequested;
	TwitterDialogParam param;
	TwitterDialogResult result;
	char apiName[64];
};

/* Photo import and Twitter login sub-dialog structs */
struct PhotoImportSubResult {
	SceInt32 result;
	SceChar8 reserved[36];
};

struct PhotoImportSubParam {
	SceUInt32 sdkVersion;
	SceCommonDialogParam commonParam;
	SceInt32 mode;
	SceInt32 visibleCategory;
	SceInt32 itemCount;
	SceChar8 reserved[32];
};

struct PhotoImportFileData {
	SceUInt32 maxCount;
	SceChar8 reserved[32];
};

struct TwLoginSubParam {
	SceUInt32 sdkVersion;
	SceCommonDialogParam commonParam;
	SceInt32 mode;
	SceCommonDialogColor textColor;
	SceInt32 colorFlag;
	SceInt32 dimHeader;
	SceChar8 reserved[32];
};

/* Job identifiers for TweetPageJob_* */
enum TweetJobId {
	TWEET_JOB_APPINFO_GET = 0,
	TWEET_JOB_APPINFO_UPDATE = 1,
	TWEET_JOB_TOKEN = 2,
	TWEET_JOB_MEDIA_CONFIG = 3,
	TWEET_JOB_FACEICON = 4,
	TWEET_JOB_IMAGE = 5,
	TWEET_JOB_TWEET = 6
};

/* External imports shared across Twitter dialog TUs */
extern "C" {
int SceCommonDialogMain_05EFC635(int dialogType);
int SceCommonDialogMain_5739BC42(int dialogType);
int SceCommonDialogMain_75F10F83(int dialogType);
int SceCommonDialogMain_B9D0E5A8(int dialogType);
CommonDialogTwitterParam *SceCommonDialogMain_DD2CAC30(int dialogType);

SceInt32 sceNpManagerGetChatRestrictionFlag(SceInt32 *flag);
SceInt32 sceAppMgrAppParamGetString(SceUID pid, SceInt32 param, char *str, SceSize len);
SceInt32 sceKernelGetModelForCDialog(void);

SceInt32 sceTwLoginDialogGetStatus(void);
SceInt32 sceTwLoginDialogTerm(void);
SceInt32 sceTwLoginDialogAbort(void);
SceInt32 SceCommonDialog_463DB9ED(const TwLoginSubParam *param);

SceInt32 scePhotoImportDialogGetStatus(void);
SceInt32 scePhotoImportDialogGetResult(PhotoImportSubResult *result);
SceInt32 scePhotoImportDialogTerm(void);
SceInt32 scePhotoImportDialogAbort(void);
SceInt32 SceCommonDialog_FCDA2F0D(const PhotoImportSubParam *param,
				  const PhotoImportFileData *fileData);
}

/* Dialog host interface implemented by TwitterDialogBase */
class TwDialogInterface {
public:
	virtual void FinishDialog(SceInt32 resultCode) = 0;
	virtual void OpenPage(uint32_t pageIdHash) = 0;
	virtual void ClosePage(uint32_t pageIdHash) = 0;
	virtual void OpenPageWithEffect(uint32_t pageIdHash, float dur, int type) = 0;
	virtual void ClosePageWithEffect(uint32_t pageIdHash, float dur, int type) = 0;
	virtual void OpenPageWithAnim(uint32_t pageIdHash, int type) = 0;
	virtual void ClosePageWithAnim(uint32_t pageIdHash, int type) = 0;
	virtual paf::intrusive_ptr<paf::graph::Surface> GetTexture(uint32_t texIdHash) = 0;
	virtual const wchar_t *GetString(const paf::IDParam &id) = 0;
	virtual void OnPhotoImportStart() = 0;
	virtual void OnPhotoImportDone() = 0;
	virtual void MarkTweetPending() = 0;
	virtual bool IsTweetPending() const = 0;
	virtual ~TwDialogInterface() {}
};

class TwitterDialogBase;

/* User JSON wrapper used by TwitterSession::VerifyAccount */
class LxTwitterUser {
public:
	explicit LxTwitterUser(const LxVariant *variant);
	const LxString &GetProfileImageUrl() const;

	const LxVariant *m_variant;
};

/* Twitter REST session wrapper held by TwitterDialogBase */
class TwitterSession {
public:
	TwitterSession();
	~TwitterSession();

	void Init(paf::Plugin *plugin);
	void Term();

	LxString ReplaceNormalWithBigger(const LxString &url) const;
	SceInt32 VerifyAccount(TwJobItem *job, LxString &outProfileUrl, LxString &outScreenName,
			       LxString &outErrorMsg);
	SceInt32 VerifyAccount(TwJobItem *job, LxString &outErrorMsg);
	SceInt32 GetMediaConfig(TwJobItem *job, SceInt32 *outCharsPerMedia,
				SceInt32 *outShortUrlLen, SceInt32 *outShortUrlHttpsLen,
				LxString &outErrorMsg);
	SceInt32 DownloadFaceIcon(TwJobItem *job,
				  paf::intrusive_ptr<paf::graph::Surface> &outSurface,
				  LxString &outErrorMsg);
	SceInt32 PostStatus(TwJobItem *job, const char *statusText,
			    const char *mediaPath, LxString &outErrorMsg);

	const char *GetScreenName() const;

	LxString m_profileImageUrl;
	LxString m_screenName;
};

/* Sub-dialog launcher for Twitter login when tokens are missing or expired */
class TwitterLoginSubPage : public TwPageHandlerBase {
public:
	TwitterLoginSubPage();
	virtual ~TwitterLoginSubPage();
	virtual void OnPageInit(paf::ui::Widget *pageWidget);

	void OnFinished();
	void OnFailed(SceInt32 resultCode);

	TwitterDialogBase *m_owner;
	paf::ui::Widget *m_pageWidget;
	SceInt32 m_mode;
	SceCommonDialogColor m_bgColor;
	SceCommonDialogColor m_textColor;
	SceInt32 m_colorFlag;
	SceInt32 m_dimHeader;
};

/* Tweet composition page controller */
class TweetPage : public TwJobController, public TwPageHandlerBase {
public:
	TweetPage();
	virtual ~TweetPage();

	virtual void OnPageInit(paf::ui::Widget *pageWidget);

	void SetParams(const TwitterDialogParam &param);
	void UpdateScrollPosition();
	void UpdateLayout();
	void UpdateCharCounter(SceUInt32 charCount, bool disableTweetBtn);
	SceUInt32 ComputeTweetLength(const LxWString &text) const;
	void RefreshTextState();
	void LaunchPhotoImport();
	void HideAttachedPreview();
	void OnPhotoImportFinished(const PhotoImportSubResult &result);
	void OnInitDialog();
	void OnFaceIconJobDone(SceInt32 result);
	void OnPhotoImportEnd();

	TwJobItem *StartAppinfoGetJob();
	TwJobItem *StartAppinfoUpdateJob();
	TwJobItem *StartTokenJob();
	TwJobItem *StartMediaConfigJob();
	TwJobItem *StartTweetJob();

	SceInt32 LoadAttachedImage(TwJobItem *job);
	SceInt32 OnFaceIconLoaded(TwJobItem *job,
				  paf::intrusive_ptr<paf::graph::Surface> &surface,
				  const char *screenName);
	SceInt32 OnConfigLoaded(TwJobItem *job, SceInt32 charsPerMedia,
				SceInt32 shortUrlLen, SceInt32 shortUrlHttpsLen);
	void OnImageJobDone(SceInt32 result);
	void OnTweetJobDone(SceInt32 result);

	const char *GetTweetText() const;
	const char *GetMediaPath() const;

	void OnTextBoxFocusIn();
	void OnTextBoxImeOpen();
	void OnTextBoxImeClose();
	void EndTextBoxEdit();
	void OnTextBoxLineChange();
	void OnPhotoBtnFocus();
	void OnTweetClick();
	void OnRemoveMediaClick();

	static void OnCancelClick(int event, paf::ui::Handler *handler, paf::ui::Event *ev,
				  void *userData);

	TwitterDialogBase *m_owner;
	paf::ui::Widget *m_pageWidget;
	paf::wstring m_initialText;
	paf::string m_initialMediaPath;
	SceCommonDialogColor m_bgColor;
	SceCommonDialogColor m_textColor;
	SceInt32 m_colorFlag;
	SceInt32 m_disablePhotoImport;
	SceInt32 m_requireText;
	SceInt32 m_requirePhoto;
	SceInt32 m_hideRemoveButton;
	SceInt32 m_photoFilter;
	SceInt32 m_reservedFlag;
	paf::ui::Widget *m_rootSlot;
	paf::ui::Widget *m_contentRoot;
	paf::ui::TextBox *m_textBox;
	paf::ui::Widget *m_headerBox;
	paf::ui::Widget *m_scrollBox;
	paf::ui::Widget *m_scrollOverlay;
	paf::ui::Widget *m_previewImage;
	paf::ui::Widget *m_removeBtn;
	paf::ui::ButtonBase *m_photoBtn;
	paf::ui::Widget *m_cancelBtn;
	paf::graph::PlaneObj *m_charGaugeObj;
	SceInt32 m_charsPerMedia;
	SceInt32 m_shortUrlLen;
	SceInt32 m_shortUrlHttpsLen;
	SceUInt32 m_lastCharCount;
	SceUInt32 m_textLineCount;
	float m_textBoxHeight;
	paf::string m_mediaPath;
	float m_previewWidth;
	float m_previewHeight;
	SceInt32 m_previewPad[3];
	LxString m_tweetUtf8;
	char m_importedPhotoPath[1392];
};

/* Base Twitter dialog application */
class TwitterDialogBase : public TwDialogInterface {
public:
	TwitterDialogBase();
	virtual ~TwitterDialogBase();

	virtual void FinishDialog(SceInt32 resultCode);
	virtual void OpenPage(uint32_t pageIdHash);
	virtual void ClosePage(uint32_t pageIdHash);
	virtual void OpenPageWithEffect(uint32_t pageIdHash, float dur, int type);
	virtual void ClosePageWithEffect(uint32_t pageIdHash, float dur, int type);
	virtual void OpenPageWithAnim(uint32_t pageIdHash, int type);
	virtual void ClosePageWithAnim(uint32_t pageIdHash, int type);
	virtual paf::intrusive_ptr<paf::graph::Surface> GetTexture(uint32_t texIdHash);
	virtual const wchar_t *GetString(const paf::IDParam &id);
	virtual void OnPhotoImportStart();
	virtual void OnPhotoImportDone();
	virtual void MarkTweetPending();
	virtual bool IsTweetPending() const;

	void ClearTweetPending();
	void OnLoad(paf::Plugin *plugin);
	void OnStart();
	void OnStop();
	void OnUnload();
	void ShowConfirmDialog(const wchar_t *message, void (*cb)(int, void *), void *userData);
	void OpenLoginSubPage();
	void OnPermissionAccepted();

	static void OnUpdate(void *arg);
	static void OnCancelJobsDone(void *arg);
	static void OnSubaccountErrorClosed(int buttonId, void *userData);
	static void OnNoBindConfirmClosed(int buttonId, void *userData);

	TwPageManager m_pageMgr;
	TwitterSession m_session;
	TwitterLoginSubPage m_loginSubPage;
	TweetPage m_tweetPage;
	TwWaitDialog m_waitDialog;
	TwErrorDialog m_errorDialog;
	bool m_tweetSubmitted;
	bool m_subDialogActive;
};

/* Concrete Twitter dialog application */
class TwitterDialogApp : public TwitterDialogBase {
public:
	TwitterDialogApp();
	virtual ~TwitterDialogApp();

	void PushWaitDialog();
	void PopWaitDialog();
	SceInt32 GrantAppPermission();
	SceInt32 CheckAppPermission(TwJobItem *job, LxString &outErrorMsg);

	void HandleJobStart(SceInt32 jobId);
	SceInt32 HandleJobRun(SceInt32 jobId, TwJobItem *job);
	void HandleJobComplete(SceInt32 jobId, SceInt32 result);

	static void OnJobStart(void *userData, void *ctx);
	static int OnJobRun(void *userData, TwJobItem *job, void *ctx);
	static void OnJobComplete(int result, void *userData, void *ctx);
	static void OnJobCancel(int result, void *userData, void *ctx, bool force);
	static void OnErrorCloseToCancel(int buttonId, void *userData);
	static void OnTokenErrorClose(int buttonId, void *userData);
	static void OnPermissionConfirmClosed(int buttonId, void *userData);
	static void OnWaitCancel(int buttonId, void *userData);
	static void OnNotAllowedErrorClosed(int buttonId, void *userData);
	static void OnErrorDialogDismissed(int buttonId, void *userData);

	SceInt32 m_waitRefCount;
	paf::string m_titleId;
	bool m_appAuthorized;
	SceInt32 m_authRetryCount;
};

#endif /* TWITTER_DIALOG_H */
