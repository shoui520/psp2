/*
 * SceTwitterDialogPlugin (vs0:sys/external/libcdlg_twitter.suprx): module entry,
 * TwitterDialogBase, TwitterDialogApp, TweetPage, TwitterSession, and CommonDialogMain
 * slot 20 integration.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <common_dialog.h>
#include <libkernel/libkernel.h>
#include <std/stdio.h>
#include <std/string.h>
#include <std/string>
#include <math/ngp/v4.h>
#include <plugin.h>
#include <module/module.h>
#include <common/main_thread_call_list.h>
#include <common/string_util.h>
#include <file/localfile.h>
#include <image/image.h>
#include <timer/timer.h>
#include <graphics/surface/surface.h>
#include <graphics/text/text_style.h>
#include <graphics/drawobj/plane_obj.h>
#include <graphics/drawobj/text_obj.h>
#include <widget/core/widget.h>
#include <widget/w_text.h>
#include <widget/w_text_box.h>
#include <widget/w_button.h>
#include <widget/w_composite_drawer.h>
#include <widget/core/event.h>
#include "../tw_login_dialog/tw_lx.h"
#include "../tw_login_dialog/tw_lx_oauth.h"
#include "../tw_login_dialog/tw_dialog_common.h"
#include "tw_lx_json.h"
#include "tw_lx_multipart.h"
#include "tw_lx_api.h"

using namespace paf;

/* Common dialog slot index for Twitter dialog */
#define COMMON_DIALOG_TYPE_TWITTER	20

/* Twitter dialog modes and page IDs */
#define TWITTER_MODE_TWEET		1
#define TWITTER_MODE_LOGIN_ONLY		2

#define TW_PAGE_LOGIN_SUB_ID		0xC1C7F4D0U
#define TW_PAGE_TWEET_ID		0xD722952EU

/* TweetPage widget IDParam hashes */
#define TW_WIDGET_GUIDE_TEXT_ID		0xD7A384E6U
#define TW_WIDGET_BG_PLANE_ID		0x932FA325U
#define TW_WIDGET_CONTENT_ROOT_ID	0x19BA830DU
#define TW_WIDGET_HEADER_BOX_ID		0x5D5029BAU
#define TW_WIDGET_BG_DRAWER_ID		0x611527BBU
#define TW_WIDGET_PREVIEW_IMG_ID	0xDB8715B9U
#define TW_WIDGET_REMOVE_BTN_ID		0x3EA4AC50U
#define TW_WIDGET_PHOTO_BTN_ID		0x4F55FC9DU
#define TW_WIDGET_TWEET_BTN_ID		0x6B9D0452U
#define TW_WIDGET_CANCEL_BTN_ID		0x48F44A71U
#define TW_WIDGET_TEXTBOX_ID		0x1A7EF348U
#define TW_TEX_FACEICON_DEFAULT_ID	0x54275C50U
#define TW_TEX_FACEICON_BASE_ID		0xAFDFC5A0U
#define TW_TEX_FACEICON_MASK_ID		0xD563B437U
#define TW_TEX_BAR_NORMAL_ID		0x997654D9U
#define TW_TEX_BAR_OVER_ID		0xBFC02E7AU
#define TW_TEX_BAR_BG_ID		0xB8ECA6A8U
#define TW_TEX_CARD_BG_ID		0x6019BE0AU
#define TW_STR_WAIT_LOADING_ID		0x632B9313U
#define TW_STR_WAIT_POSTING_ID		0xB6084D32U

#define TW_EV_BUTTON_DECIDE		0x10000008
#define TW_EV_TEXTBOX_EDIT_BEGIN	0x10000007
#define TW_EV_TEXTBOX_EDIT_END		0x10000008
#define TW_EV_TEXTBOX_ENTER		0x1000000B
#define TW_EV_TEXTBOX_CHANGE		0x1000000C
#define TW_EV_TEXTBOX_IME_SIZE		0x20100004

#define TW_ERROR_NOT_ALLOWED		((SceInt32)0x80106094)
#define TW_ERROR_PERMISSION_DENIED	((SceInt32)0x80106095)
#define TW_ERROR_GENERIC_FAIL		((SceInt32)0x800201FF)
#define TW_ERROR_AUTH_RETRY		((SceInt32)0xA0000305)
#define TW_ERROR_CANCELED		((SceInt32)0xA0000304)
#define TW_ERROR_ABORTED		((SceInt32)0xA0000704)

#define TW_MAX_TWEET_CHARS		140

/* CommonDialog work memory layout for Twitter dialog */
struct TwitterDialogParam {
	SceUInt32 sdkVersion;
	SceCommonDialogParam commonParam;
	SceInt32 mode;
	SceChar8 titleOrInitialText[12];
	SceCommonDialogColor textColor;
	SceInt32 colorFlag;
	SceInt32 disablePhotoImport;
	SceInt32 requireText;
	SceInt32 requirePhoto;
	SceInt32 hideRemoveButton;
	SceInt32 photoFilter;
	SceChar8 reserved[1160];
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

/* External imports */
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

void *SceShellSvc_B31E7F1C(void);
void SceShellSvc_A0B067AC(void *asyncCtx, SceInt32 eventFlag);
SceInt32 SceShellSvc_8D4F9F2E(SceInt32 eventFlag, SceUInt32 *outPattern);
void _ZN3paf12MallocBuffer8AllocateEj(paf::common::SharedPtr<LxPafBuffer> *outBuf, SceSize size);

void __cxa_finalize(void *dsoHandle);
extern void (*__start__Zinit_array[])(void);
extern void (*__stop__Zinit_array[])(void);
void *__dso_handle = &__dso_handle;
}

/* Plugin interface table registered via paf::Module::SetInterface */
struct TwitterPluginInterface {
	void (*OnBoot)();
	void (*OnLoad)(Plugin *plugin);
	void (*OnStart)();
	void (*OnStop)();
	void (*OnUnload)();
};

/* Forward declarations */
class TwitterDialogBase;
class TwitterDialogApp;
SceInt32 TwLoadImageSurface(intrusive_ptr<graph::Surface> &outSurface, const char *pathOrUrl,
			    graph::Surface::LoadOption *option, LxAbortCondition *abortCond,
			    graph::SurfacePool *pool);

static const graph::DrawStyle s_twDrawStyle(0x41U);

/* TextObj creation parameters matching 0x8100620c / 0x810062e4 / 0x81006370 */
struct TwTextObjSpec {
	float fontSize;
	bool adjustX;
	bool adjustY;
	bool wordWrap;
	bool ellipsis;
	bool bold;
	bool shadow;
	SceInt32 alignX;
	SceInt32 alignY;
	SceInt32 textAlign;
	math::v4 fontColor;
	math::v4 shadowColor;
};

static graph::TextObj *CreateTextObjWithSpec(const TwTextObjSpec &spec)
{
	graph::TextObj *obj = new graph::TextObj(s_twDrawStyle);

	if (obj == NULL)
		return NULL;
	obj->SetLayoutAttribute(graph::TextLayoutAttribute_AlignX, spec.alignX);
	obj->SetLayoutAttribute(graph::TextLayoutAttribute_AlignY, spec.alignY);
	obj->SetLayoutAttribute(graph::TextLayoutAttribute_TextAlign, spec.textAlign);
	obj->SetLayoutAttribute(graph::TextLayoutAttribute_AdjustX, spec.adjustX);
	obj->SetLayoutAttribute(graph::TextLayoutAttribute_AdjustY, spec.adjustY);
	obj->SetLayoutAttribute(graph::TextLayoutAttribute_WordWrap, spec.wordWrap);
	obj->SetLayoutAttribute(graph::TextLayoutAttribute_Ellipsis, spec.ellipsis);

	graph::TextStyle style;

	style.SetStyleAttribute(graph::TextStyleAttribute_Point, spec.fontSize);
	style.SetStyleAttribute(graph::TextStyleAttribute_Color, spec.fontColor);
	style.SetStyleAttribute(graph::TextStyleAttribute_ShadowColor, spec.shadowColor);
	style.SetStyleAttribute(graph::TextStyleAttribute_Bold, spec.bold);
	style.SetStyleAttribute(graph::TextStyleAttribute_Shadow, spec.shadow);
	obj->SetStyle(0, 0, style);
	return obj;
}

static graph::TextObj *CreateCounterTextObj()
{
	static TwTextObjSpec s_counterSpec;
	static bool s_inited = false;

	if (!s_inited) {
		s_counterSpec.fontSize = 20.0f;
		s_counterSpec.adjustX = false;
		s_counterSpec.adjustY = true;
		s_counterSpec.wordWrap = false;
		s_counterSpec.ellipsis = false;
		s_counterSpec.bold = true;
		s_counterSpec.shadow = false;
		s_counterSpec.alignX = 2;
		s_counterSpec.alignY = 2;
		s_counterSpec.textAlign = 2;
		s_counterSpec.fontColor = math::v4(1.0f, 1.0f, 1.0f, 1.0f);
		s_counterSpec.shadowColor = math::v4(0.0f, 0.0f, 0.0f, 0.25f);
		s_inited = true;
	}
	return CreateTextObjWithSpec(s_counterSpec);
}

static graph::TextObj *CreateScreenNameTextObj()
{
	static TwTextObjSpec s_nameSpec;
	static bool s_inited = false;

	if (!s_inited) {
		s_nameSpec.fontSize = 20.0f;
		s_nameSpec.adjustX = false;
		s_nameSpec.adjustY = true;
		s_nameSpec.wordWrap = false;
		s_nameSpec.ellipsis = false;
		s_nameSpec.bold = true;
		s_nameSpec.shadow = false;
		s_nameSpec.alignX = 0;
		s_nameSpec.alignY = 0;
		s_nameSpec.textAlign = 0;
		s_nameSpec.fontColor = math::v4(1.0f, 1.0f, 1.0f, 1.0f);
		s_nameSpec.shadowColor = math::v4(0.0f, 0.0f, 0.0f, 0.25f);
		s_inited = true;
	}
	return CreateTextObjWithSpec(s_nameSpec);
}

/* SceShellSvc IPC helpers for application Twitter permission (0x8100fbb8..0x8101002c) */
struct TwAppInfoValue {
	TwAppInfoValue() : type(0), intValue(0), strValue(NULL) {}
	~TwAppInfoValue()
	{
		if (type == 1 && strValue != NULL) {
			delete strValue;
			strValue = NULL;
		}
	}

	SceInt32 type;
	SceUInt64 intValue;
	string *strValue;
};

struct TwIpcIoVec {
	const void *buf;
	SceSize size;
};

struct TwIpcOutVec {
	void *buf;
	SceSize size;
	SceSize outSize;
};

struct TwShellSvcVtable {
	void *fnDtor;
	void *fnQuery;
	void *fnAddRef;
	void *fnRelease;
	void *fnConnect;
	void *fnDisconnect;
	void *fnCancel;
	SceInt32 (*SendAsync)(void *svc, SceUInt32 cmd, const TwIpcIoVec *iov, SceUInt32 count,
			      SceInt32 *outReqId, void *asyncCtx, SceUInt32 extra);
	void *fnPoll;
	SceInt32 (*RecvAsync)(void *svc, SceUInt32 cmd, SceInt32 reqId, SceInt32 *outStatus,
			      TwIpcOutVec *iov, SceUInt32 count);
};

struct TwShellSvcClient {
	TwShellSvcVtable *vtbl;
};

static SceInt32 TwSendAppInfoGet(void *svc, SceInt32 *outReqId, void *asyncCtx,
				 const char *titleId, SceUInt32 keyId)
{
	TwIpcIoVec iov[2];
	SceUInt32 keyVal = keyId;
	SceSize titleLen = 0;

	while (titleId[titleLen] != '\0')
		++titleLen;
	iov[0].buf = &keyVal;
	iov[0].size = sizeof(keyVal);
	iov[1].buf = titleId;
	iov[1].size = titleLen + 1;

	TwShellSvcClient *client = (TwShellSvcClient *)svc;

	return client->vtbl->SendAsync(svc, 0x90000U, iov, 2, outReqId, asyncCtx, keyId);
}

static SceInt32 TwRecvAppInfoGet(void *svc, SceInt32 reqId, SceInt32 *outType,
				 SceUInt64 *outIntVal, char *outStrBuf)
{
	SceInt32 status = 0;
	TwIpcOutVec iov[3];

	iov[0].buf = outType;
	iov[0].size = sizeof(*outType);
	iov[0].outSize = 0;
	iov[1].buf = outIntVal;
	iov[1].size = sizeof(*outIntVal);
	iov[1].outSize = 0;
	iov[2].buf = outStrBuf;
	iov[2].size = 2048;
	iov[2].outSize = 0;

	TwShellSvcClient *client = (TwShellSvcClient *)svc;
	SceInt32 ret = client->vtbl->RecvAsync(svc, 0x90001U, reqId, &status, iov, 3);

	return (ret == 0) ? status : ret;
}

static SceInt32 TwSendAppInfoSet(void *svc, SceInt32 *outReqId, void *asyncCtx,
				 const char *titleId, SceUInt32 keyId, SceInt32 valType,
				 SceUInt64 intVal, const char *strVal)
{
	struct SetHeader {
		SceUInt32 keyId;
		SceInt32 valType;
		SceUInt64 intVal;
		SceUInt64 reserved;
	} hdr;

	hdr.keyId = keyId;
	hdr.valType = valType;
	hdr.intVal = intVal;
	hdr.reserved = 0;

	SceSize titleLen = 0;

	while (titleId[titleLen] != '\0')
		++titleLen;
	SceSize strLen = 0;

	while (strVal[strLen] != '\0')
		++strLen;

	TwIpcIoVec iov[3];

	iov[0].buf = &hdr;
	iov[0].size = sizeof(hdr);
	iov[1].buf = titleId;
	iov[1].size = titleLen + 1;
	iov[2].buf = strVal;
	iov[2].size = strLen + 1;

	TwShellSvcClient *client = (TwShellSvcClient *)svc;

	return client->vtbl->SendAsync(svc, 0x90004U, iov, 3, outReqId, asyncCtx, keyId);
}

static SceInt32 TwRecvAppInfoSet(void *svc, SceInt32 reqId)
{
	SceInt32 status = 0;
	TwShellSvcClient *client = (TwShellSvcClient *)svc;
	SceInt32 ret = client->vtbl->RecvAsync(svc, 0x90005U, reqId, &status, NULL, 0);

	return (ret == 0) ? status : ret;
}

static SceInt32 TwGetAppInfoValue(const string &titleId, SceUInt32 keyId, TwAppInfoValue &outVal)
{
	SceInt32 reqId = -1;
	SceInt32 valType = 0;
	SceUInt64 intVal = 0;
	char asyncCtx[12];
	common::SharedPtr<LxPafBuffer> strBuf;

	_ZN3paf12MallocBuffer8AllocateEj(&strBuf, 2049);
	char *bufPtr = (char *)strBuf->GetAddr();

	bufPtr[2048] = '\0';
	void *svc = SceShellSvc_B31E7F1C();

	SceShellSvc_A0B067AC(asyncCtx, 2);
	SceInt32 ret = TwSendAppInfoGet(svc, &reqId, asyncCtx, titleId.c_str(), keyId);

	if (ret == 0) {
		ret = SceShellSvc_8D4F9F2E(2, NULL);
		if (ret == 0) {
			svc = SceShellSvc_B31E7F1C();
			ret = TwRecvAppInfoGet(svc, reqId, &valType, &intVal, bufPtr);
			if (ret == 0) {
				if (valType == 0) {
					if (outVal.type == 1 && outVal.strValue != NULL) {
						delete outVal.strValue;
						outVal.strValue = NULL;
					}
					outVal.intValue = intVal;
					outVal.type = 0;
				} else if (valType == 1) {
					if (outVal.type == 1 && outVal.strValue != NULL) {
						outVal.strValue->assign(bufPtr,
									sce_paf_strlen(bufPtr));
					} else {
						outVal.strValue = new string(bufPtr);
					}
					outVal.type = 1;
				}
			}
		}
	}
	return ret;
}

static SceInt32 TwSetAppInfoValue(const string &titleId, SceUInt32 keyId,
				  const TwAppInfoValue &val)
{
	SceInt32 reqId = -1;
	char asyncCtx[12];
	void *svc = SceShellSvc_B31E7F1C();

	SceShellSvc_A0B067AC(asyncCtx, 2);
	SceUInt64 intVal = (val.type == 0) ? val.intValue : 0;
	const char *strVal = (val.type == 1 && val.strValue != NULL) ? val.strValue->c_str() : "";
	SceInt32 ret =
		TwSendAppInfoSet(svc, &reqId, asyncCtx, titleId.c_str(), keyId, val.type, intVal,
				 strVal);

	if (ret == 0) {
		ret = SceShellSvc_8D4F9F2E(2, NULL);
		if (ret == 0) {
			svc = SceShellSvc_B31E7F1C();
			ret = TwRecvAppInfoSet(svc, reqId);
		}
	}
	return ret;
}

/* Page table for TwPageManager */
static TwPageHandlerEntry s_twitterPageEntries[] = {
	{ TW_PAGE_LOGIN_SUB_ID, NULL, 0 },
	{ TW_PAGE_TWEET_ID, NULL, 0 },
	{ 0, NULL, 0 },
};

/* Helper: abort condition backed by TwJobItem::IsCanceled() */
class TwitterJobAbortCondition : public LxAbortCondition {
public:
	explicit TwitterJobAbortCondition(TwJobItem *job) : m_job(job) {}
	virtual ~TwitterJobAbortCondition() {}
	virtual int IsAborted() { return (m_job != NULL) ? (int)m_job->IsCanceled() : 0; }

	TwJobItem *m_job;
};

/* Helper: wide substring search using sce_paf_wcschr + sce_paf_wcsncmp */
static const wchar_t *FindWideSubstr(const wchar_t *haystack, const wchar_t *needle)
{
	if (haystack == NULL || needle == NULL)
		return NULL;
	SceSize needleLen = sce_paf_wcslen(needle);

	if (needleLen == 0)
		return haystack;
	for (const wchar_t *p = haystack; (p = sce_paf_wcschr(p, needle[0])) != NULL; ++p) {
		if (sce_paf_wcsncmp(p, needle, needleLen) == 0)
			return p;
	}
	return NULL;
}

/* Helper: check whether Twitter OAuth access tokens exist in registry */
static bool HasTwitterOAuthTokens()
{
	LxRegistry reg;
	LxString token = reg.ReadSystemParam(1);
	LxString secret = reg.ReadSystemParam(2);

	return !token.Empty() && !secret.Empty();
}

/* Twitter REST session wrapper held by TwitterDialogBase */
class TwitterSession {
public:
	TwitterSession();
	~TwitterSession();

	void Init(Plugin *plugin);
	void Term();

	LxString ReplaceNormalWithBigger(const LxString &url) const;
	SceInt32 VerifyAccount(TwJobItem *job, LxString &outErrorMsg);
	SceInt32 GetMediaConfig(TwJobItem *job, SceInt32 *outCharsPerMedia,
				SceInt32 *outShortUrlLen, SceInt32 *outShortUrlHttpsLen,
				LxString &outErrorMsg);
	SceInt32 DownloadFaceIcon(TwJobItem *job,
				  intrusive_ptr<graph::Surface> &outSurface,
				  LxString &outErrorMsg);
	SceInt32 PostStatus(TwJobItem *job, const char *statusText,
			    const char *mediaPath, LxString &outErrorMsg);

	const char *GetScreenName() const { return m_screenName.CStr(); }

	LxString m_profileImageUrl;
	LxString m_screenName;
};

/* Sub-dialog launcher for Twitter login when tokens are missing or expired */
class TwitterLoginSubPage {
public:
	TwitterLoginSubPage()
		: m_owner(NULL), m_pageWidget(NULL), m_mode(0),
		  m_colorFlag(0), m_dimHeader(0)
	{
		sce_paf_memset(&m_bgColor, 0, sizeof(m_bgColor));
		sce_paf_memset(&m_textColor, 0, sizeof(m_textColor));
	}

	void Launch(ui::Widget *pageWidget);
	void OnFinished();
	void OnFailed(SceInt32 resultCode);

	TwitterDialogBase *m_owner;
	ui::Widget *m_pageWidget;
	SceInt32 m_mode;
	SceCommonDialogColor m_bgColor;
	SceCommonDialogColor m_textColor;
	SceInt32 m_colorFlag;
	SceInt32 m_dimHeader;
};

/* Tweet composition page controller */
class TweetPage : public TwJobController {
public:
	TweetPage();
	virtual ~TweetPage();

	void SetParams(const TwitterDialogParam &param);
	void OnPageInit(ui::Widget *pageWidget);
	void UpdateLayout();
	void UpdateScrollPosition();
	void UpdateCharCounter(SceUInt32 charCount, bool disableTweetBtn);
	SceUInt32 ComputeTweetLength(const LxWString &text) const;
	void RefreshTextState();
	void LaunchPhotoImport();
	void HideAttachedPreview();
	void OnPhotoImportFinished(const PhotoImportSubResult &result);
	void StartJob(TweetJobId jobId, const char *jobName);

	SceInt32 LoadAttachedImage(TwJobItem *job);
	SceInt32 OnFaceIconLoaded(TwJobItem *job,
				  intrusive_ptr<graph::Surface> &surface,
				  const char *screenName);
	SceInt32 OnConfigLoaded(TwJobItem *job, SceInt32 charsPerMedia,
				SceInt32 shortUrlLen, SceInt32 shortUrlHttpsLen);
	void OnImageJobDone(SceInt32 result);
	void OnTweetJobDone(SceInt32 result);

	const char *GetTweetText() const { return m_tweetUtf8.CStr(); }
	const char *GetMediaPath() const { return m_mediaPath.c_str(); }

	static void OnCancelClick(int event, ui::Handler *handler, ui::Event *ev, void *userData);
	static void OnTweetClick(int event, ui::Handler *handler, ui::Event *ev, void *userData);
	static void OnPhotoBtnClick(int event, ui::Handler *handler, ui::Event *ev, void *userData);
	static void OnRemoveMediaClick(int event, ui::Handler *handler, ui::Event *ev, void *userData);
	static void OnTextBoxEditBegin(int event, ui::Handler *handler, ui::Event *ev, void *userData);
	static void OnTextBoxEditEnd(int event, ui::Handler *handler, ui::Event *ev, void *userData);
	static void OnTextBoxChange(int event, ui::Handler *handler, ui::Event *ev, void *userData);

	TwitterDialogBase *m_owner;
	ui::Widget *m_pageWidget;
	wstring m_initialText;
	string m_initialMediaPath;
	SceCommonDialogColor m_bgColor;
	SceCommonDialogColor m_textColor;
	SceInt32 m_colorFlag;
	SceInt32 m_disablePhotoImport;
	SceInt32 m_requireText;
	SceInt32 m_requirePhoto;
	SceInt32 m_hideRemoveButton;
	SceInt32 m_photoFilter;
	ui::Widget *m_contentRoot;
	ui::TextBox *m_textBox;
	ui::CompositeDrawer *m_headerBox;
	ui::CompositeDrawer *m_bgDrawer;
	ui::Widget *m_previewImage;
	ui::Widget *m_removeBtn;
	ui::ButtonBase *m_photoBtn;
	ui::Widget *m_cancelBtn;
	graph::PlaneObj *m_charBarObj;
	SceInt32 m_charsPerMedia;
	SceInt32 m_shortUrlLen;
	SceInt32 m_shortUrlHttpsLen;
	SceUInt32 m_lastCharCount;
	float m_previewWidth;
	float m_previewHeight;
	string m_mediaPath;
	LxString m_tweetUtf8;
	char m_importedPhotoPath[1024];
};

/* Base Twitter dialog application */
class TwitterDialogBase {
public:
	TwitterDialogBase();
	virtual ~TwitterDialogBase();

	virtual void FinishDialog(SceInt32 resultCode);
	virtual void OpenPage(uint32_t pageIdHash) { m_pageMgr.OpenPage(pageIdHash); }
	virtual void ClosePage(uint32_t pageIdHash) { m_pageMgr.ClosePage(pageIdHash); }
	virtual void OpenPageWithEffect(uint32_t pageIdHash, float dur, int type)
	{
		m_pageMgr.OpenPageWithEffect(pageIdHash, dur, type);
	}
	virtual void ClosePageWithEffect(uint32_t pageIdHash, float dur, int type)
	{
		m_pageMgr.ClosePageWithEffect(pageIdHash, dur, type);
	}
	virtual void OpenPageWithAnim(uint32_t pageIdHash, int type)
	{
		m_pageMgr.OpenPageWithAnim(pageIdHash, type);
	}
	virtual void ClosePageWithAnim(uint32_t pageIdHash, int type)
	{
		m_pageMgr.ClosePageWithAnim(pageIdHash, type);
	}
	virtual intrusive_ptr<graph::Surface> GetTexture(uint32_t texIdHash);
	virtual const wchar_t *GetString(const IDParam &id);
	virtual void OnPhotoImportStart();
	virtual void OnPhotoImportDone();
	virtual void MarkTweetPending() { m_tweetSubmitted = true; }
	virtual bool IsTweetPending() const { return m_tweetSubmitted; }

	void OnLoad(Plugin *plugin);
	void OnStart();
	void OnStop();
	void OnUnload();
	void ShowConfirmDialog(const wchar_t *message, void (*cb)(int, void *), void *userData);
	void OpenLoginSubPage() { OpenPage(TW_PAGE_LOGIN_SUB_ID); }
	void OnPermissionAccepted();

	static void OnUpdate(void *arg);
	static void OnCancelJobsDone(void *arg);
	static void OnSubaccountErrorClosed(int buttonId, void *userData);
	static void OnNoBindConfirmClosed(int buttonId, void *userData);

	TwPageManager m_pageMgr;
	TwitterSession m_session;
	TwitterLoginSubPage m_loginSubPage;
	TwPageHandler m_loginSubHandler;
	TwPageHandler m_tweetPageHandler;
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
	SceInt32 CheckAppPermission(TwJobItem *job, LxString &outErrorMsg);
	SceInt32 GrantAppPermission();

	void HandleJobStart(SceInt32 jobId);
	SceInt32 HandleJobRun(SceInt32 jobId, TwJobItem *job);
	void HandleJobComplete(SceInt32 jobId, SceInt32 result);

	static void OnJobStart(void *userData, void *ctx);
	static int OnJobRun(void *userData, TwJobItem *job, void *ctx);
	static void OnJobComplete(int result, void *userData, void *ctx);
	static void OnJobCancel(int result, void *userData, void *ctx, bool force);
	static void OnErrorCloseToCancel(int buttonId, void *userData);
	static void OnPermissionConfirmClosed(int buttonId, void *userData);
	static void OnWaitCancel(int buttonId, void *userData);
	static void OnNotAllowedErrorClosed(int buttonId, void *userData);

	SceInt32 m_waitRefCount;
	string m_titleId;
	bool m_appAuthorized;
	SceInt32 m_authRetryCount;
};

/* Singleton instance */
static TwitterDialogApp s_twitterApp;
static TwitterPluginInterface s_pluginInterface;

/* Page init callback forwarders */
static void OnLoginSubPageInit(ui::Widget *pageWidget, void *userData)
{
	TwitterLoginSubPage *subPage = (TwitterLoginSubPage *)userData;

	if (subPage != NULL)
		subPage->Launch(pageWidget);
}

static void OnTweetPageInit(ui::Widget *pageWidget, void *userData)
{
	TweetPage *tweetPage = (TweetPage *)userData;

	if (tweetPage != NULL)
		tweetPage->OnPageInit(pageWidget);
}

/* TwitterSession */
TwitterSession::TwitterSession()
	: m_profileImageUrl(), m_screenName()
{
	LxLoginSession::InitHeap();
}

TwitterSession::~TwitterSession()
{
	m_profileImageUrl.Assign(NULL, 0);
	m_screenName.Assign(NULL, 0);
	LxLoginSession::TermHeap();
}

void TwitterSession::Init(Plugin *plugin)
{
	LxLoginSession::Init(plugin);
}

void TwitterSession::Term()
{
	LxLoginSession::Term();
}

LxString TwitterSession::ReplaceNormalWithBigger(const LxString &url) const
{
	const char *str = url.CStr();
	const char *pos = NULL;

	if (str != NULL) {
		for (const char *p = str; (p = sce_paf_strchr(p, '_')) != NULL; ++p) {
			if (sce_paf_strncmp(p, "_normal", 7) == 0) {
				pos = p;
				break;
			}
		}
	}
	if (pos == NULL)
		return url;
	SceSize prefixLen = (SceSize)(pos - str);
	LxString out(str, prefixLen);

	out.Append("_bigger", 7);
	out.Append(pos + 7, url.Length() - prefixLen - 7);
	return out;
}

SceInt32 TwitterSession::VerifyAccount(TwJobItem *job, LxString &outErrorMsg)
{
	TwitterJobAbortCondition abortCond(job);
	LxOAuthConfig config(&abortCond, 0);
	LxTwitterApiClient client(config);
	LxVariant json;
	SceInt32 ret = client.VerifyCredentials(json);

	if (ret >= 0) {
		const LxVariant &imgUrl = LxVariantGetMember(json, LxString("profile_image_url"));

		if (imgUrl.m_type == LxVariant::TYPE_STRING && imgUrl.m_value.strVal != NULL)
			m_profileImageUrl = ReplaceNormalWithBigger(*imgUrl.m_value.strVal);

		const LxVariant &name = LxVariantGetMember(json, LxString("screen_name"));

		if (name.m_type == LxVariant::TYPE_STRING && name.m_value.strVal != NULL)
			m_screenName = *name.m_value.strVal;
	} else {
		SceInt32 httpStatus = 0;

		LxTwitterApiClient::ExtractHttpError(json, &httpStatus, outErrorMsg);
	}
	return ret;
}

SceInt32 TwitterSession::GetMediaConfig(TwJobItem *job, SceInt32 *outCharsPerMedia,
					SceInt32 *outShortUrlLen,
					SceInt32 *outShortUrlHttpsLen,
					LxString &outErrorMsg)
{
	TwitterJobAbortCondition abortCond(job);
	LxOAuthConfig config(&abortCond, 0);
	LxTwitterApiClient client(config);
	LxVariant json;
	SceInt32 ret = client.GetConfiguration(json);

	if (ret == 0) {
		const LxVariant &media = LxVariantGetMember(
			json, LxString("characters_reserved_per_media"));
		const LxVariant &httpLen = LxVariantGetMember(json, LxString("short_url_length"));
		const LxVariant &httpsLen = LxVariantGetMember(
			json, LxString("short_url_length_https"));

		*outCharsPerMedia = (SceInt32)media.m_value.intVal;
		*outShortUrlLen = (SceInt32)httpLen.m_value.intVal;
		*outShortUrlHttpsLen = (SceInt32)httpsLen.m_value.intVal;
	} else {
		SceInt32 httpStatus = 0;

		LxTwitterApiClient::ExtractHttpError(json, &httpStatus, outErrorMsg);
	}
	return ret;
}

__attribute__((noinline)) SceInt32
TwitterSession::DownloadFaceIcon(TwJobItem *job, intrusive_ptr<graph::Surface> &outSurface,
				 LxString &outErrorMsg)
{
	(void)outErrorMsg;
	if (m_profileImageUrl.Empty())
		return 0;

	TwitterJobAbortCondition abortCond(job);
	graph::Surface::LoadOption opt;

	sce_paf_memset(&opt, 0, sizeof(opt));
	opt.scale.w = 78;
	opt.scale.h = 78;
	opt.keep_aspect = true;
	opt.resize_type = image::ImageResizeType_Linear;
	opt.image_order = (ImageOrder)-1;

	return TwLoadImageSurface(outSurface, m_profileImageUrl.CStr(), &opt, &abortCond, NULL);
}

SceInt32 TwitterSession::PostStatus(TwJobItem *job, const char *statusText,
				    const char *mediaPath, LxString &outErrorMsg)
{
	TwitterJobAbortCondition abortCond(job);
	LxOAuthConfig config(&abortCond, 0);
	LxTwitterApiClient client(config);
	LxVariant json;
	LxTweetOptions opts;

	if (mediaPath != NULL && mediaPath[0] != '\0')
		opts.mediaPath.Assign(mediaPath, sce_paf_strlen(mediaPath));

	SceInt32 ret = client.PostTweet(json, statusText, opts);

	if (ret < 0) {
		SceInt32 httpStatus = 0;

		LxTwitterApiClient::ExtractHttpError(json, &httpStatus, outErrorMsg);
	}
	return ret;
}

/* TwitterLoginSubPage */
void TwitterLoginSubPage::Launch(ui::Widget *pageWidget)
{
	m_pageWidget = pageWidget;

	TwLoginSubParam param;

	sceClibMemset(&param, 0, sizeof(param));
	param.sdkVersion = 0x03650011U;
	param.commonParam.magic = SCE_COMMON_DIALOG_MAGIC_NUMBER + (SceUInt32)(uintptr_t)&param.commonParam;
	param.mode = m_mode;
	param.textColor = m_textColor;
	param.colorFlag = m_colorFlag;
	param.dimHeader = m_dimHeader;
	SceCommonDialog_463DB9ED(&param);
}

void TwitterLoginSubPage::OnFinished()
{
	sceTwLoginDialogTerm();
	if (m_owner != NULL)
		m_owner->ClosePage(TW_PAGE_LOGIN_SUB_ID);
}

void TwitterLoginSubPage::OnFailed(SceInt32 resultCode)
{
	sceTwLoginDialogTerm();
	if (m_owner != NULL) {
		m_owner->ClosePage(TW_PAGE_LOGIN_SUB_ID);
		m_owner->FinishDialog(resultCode);
	}
}

/* TweetPage */
TweetPage::TweetPage()
	: m_owner(NULL), m_pageWidget(NULL), m_initialText(), m_initialMediaPath(),
	  m_colorFlag(0), m_disablePhotoImport(0), m_requireText(0), m_requirePhoto(0),
	  m_hideRemoveButton(0), m_photoFilter(0), m_contentRoot(NULL), m_textBox(NULL),
	  m_headerBox(NULL), m_bgDrawer(NULL), m_previewImage(NULL), m_removeBtn(NULL),
	  m_photoBtn(NULL), m_cancelBtn(NULL), m_charBarObj(NULL), m_charsPerMedia(21),
	  m_shortUrlLen(22), m_shortUrlHttpsLen(23), m_lastCharCount(0),
	  m_previewWidth(0.0f), m_previewHeight(0.0f), m_mediaPath(), m_tweetUtf8()
{
	sce_paf_memset(&m_bgColor, 0, sizeof(m_bgColor));
	sce_paf_memset(&m_textColor, 0, sizeof(m_textColor));
	sce_paf_memset(m_importedPhotoPath, 0, sizeof(m_importedPhotoPath));
}

TweetPage::~TweetPage()
{
	m_contentRoot = NULL;
	m_previewImage = NULL;
	m_removeBtn = NULL;
}

void TweetPage::SetParams(const TwitterDialogParam &param)
{
	if (param.commonParam.bgColor != NULL) {
		m_bgColor.r = param.commonParam.bgColor->r;
		m_bgColor.g = param.commonParam.bgColor->g;
		m_bgColor.b = param.commonParam.bgColor->b;
		m_bgColor.a = 0xFF;
	}
	m_textColor = param.textColor;
	m_textColor.a = 0xFF;
	m_colorFlag = param.colorFlag;
	m_disablePhotoImport = param.disablePhotoImport;
	m_requireText = param.requireText;
	m_requirePhoto = param.requirePhoto;
	m_hideRemoveButton = param.hideRemoveButton;
	m_photoFilter = param.photoFilter;
}

SceUInt32 TweetPage::ComputeTweetLength(const LxWString &text) const
{
	static const LxWString s_httpPrefix(L"http", 4);
	static const LxWString s_httpScheme(L"http://", 7);
	static const LxWString s_httpsScheme(L"https://", 8);
	static const wchar_t s_invalidPrevChars[] = L"!\"#$%&'()*+,-./:;<=>?@[\\]^_`{|}~";

	const wchar_t *str = text.CStr();
	SceSize len = text.Length();
	SceUInt32 effectiveLen = (SceUInt32)len;
	SceSize pos = 0;

	while (pos < len) {
		const wchar_t *found = FindWideSubstr(str + pos, s_httpPrefix.CStr());

		if (found == NULL)
			break;
		SceSize idx = (SceSize)(found - str);

		pos += s_httpPrefix.Length();
		if (idx > 0) {
			wchar_t prev = str[idx - 1];

			if ((prev >= L'0' && prev <= L'9') ||
			    (prev >= L'a' && prev <= L'z') ||
			    (prev >= L'A' && prev <= L'Z') ||
			    (prev >= 0x202A && prev <= 0x202E) ||
			    sce_paf_wcschr(s_invalidPrevChars, prev) != NULL)
				continue;
		}

		SceUInt32 shortLen = 0;
		SceSize schemeLen = 0;
		LxWString candidateHttp(str + idx,
					(idx + s_httpScheme.Length() <= len)
						? s_httpScheme.Length()
						: (len - idx));

		if (sce_paf_wcscmp(candidateHttp.CStr(), s_httpScheme.CStr()) == 0) {
			shortLen = (SceUInt32)m_shortUrlLen;
			schemeLen = s_httpScheme.Length();
		} else {
			LxWString candidateHttps(str + idx,
						 (idx + s_httpsScheme.Length() <= len)
							 ? s_httpsScheme.Length()
							 : (len - idx));

			if (sce_paf_wcscmp(candidateHttps.CStr(), s_httpsScheme.CStr()) != 0)
				continue;
			shortLen = (SceUInt32)m_shortUrlHttpsLen;
			schemeLen = s_httpsScheme.Length();
		}

		pos = idx + schemeLen;
		while (pos < len) {
			wchar_t ch = str[pos];
			bool isUrlChar = (ch >= 0x23 && ch <= 0x3B) ||
					 (ch >= 0x3F && ch <= 0x5D) ||
					 (ch >= 0x61 && ch <= 0x7A) ||
					 ch == L'!' || ch == L'=' || ch == L'_' || ch == L'~';

			if (!isUrlChar)
				break;
			pos++;
		}
		SceUInt32 urlLen = (SceUInt32)(pos - idx);

		if (urlLen > shortLen)
			effectiveLen -= (urlLen - shortLen);
	}
	return effectiveLen;
}

/* Widget lookup-and-cast helper matching Sony's paf::ui pattern (evaluates FindChild 3x) */
#define TW_FIND_WIDGET(root, idHash, Type) \
	(((root)->FindChild(IDParam("", (idHash)), 0) != NULL && \
	  (root)->FindChild(IDParam("", (idHash)), 0)->IsInherit(Type::TypeName())) \
		 ? (Type *)(root)->FindChild(IDParam("", (idHash)), 0) \
		 : (Type *)NULL)

static inline ui::TextBox *FindTwTextBox(ui::Widget *root, uint32_t idHash)
{
	return (ui::TextBox *)root->FindChild(IDParam("", idHash), 0);
}

static inline ui::Button *FindTwButton(ui::Widget *root, uint32_t idHash)
{
	return TW_FIND_WIDGET(root, idHash, ui::Button);
}

static inline ui::Widget *FindTwText(ui::Widget *root, uint32_t idHash)
{
	return root->FindChild(IDParam("", idHash), 0);
}

/* Image decode / transform / surface loader matching 0x81010dc2 */
SceInt32 TwLoadImageSurface(intrusive_ptr<graph::Surface> &outSurface, const char *pathOrUrl,
			    graph::Surface::LoadOption *option, LxAbortCondition *abortCond,
			    graph::SurfacePool *pool)
{
	if (pathOrUrl == NULL || option == NULL)
		return (SceInt32)0x8010400D;

	memory::HeapAllocator *alloc = LxGetHeapAllocator();
	common::SharedPtr<image::Image> curImg;
	common::SharedPtr<LxPafBuffer> httpBuf;
	SceInt32 err = 0;

	if (sce_paf_strncmp(pathOrUrl, "http://", 7) == 0 ||
	    sce_paf_strncmp(pathOrUrl, "https://", 8) == 0) {
		SceInt32 dlRet = -1;

		for (int attempt = 1; attempt >= 0; --attempt) {
			dlRet = LxHttpDownloadUrl(pathOrUrl, alloc, httpBuf, abortCond, 5000000);
			if (dlRet >= 0)
				break;
			if (dlRet == (SceInt32)0xA000030D)
				return dlRet;
			if (attempt != 0)
				thread::Sleep(2000);
		}
		if (dlRet < 0)
			return dlRet;
		common::SharedPtr<Buffer> rawBuf;

		curImg = image::Image::Open(rawBuf, alloc, image::ImageFormat_None);
	} else {
		common::SharedPtr<File> fp = LocalFile::Open(pathOrUrl, 1, 0, &err);

		if (fp.get() == NULL)
			return (err < 0) ? err : (SceInt32)0x8010400D;
		image::ImageFormat fmt = image::Image::DetectFormat(fp, 0, 0);

		if (fmt != image::ImageFormat_Jpg && fmt != image::ImageFormat_Png)
			return (SceInt32)0x80104010;
		curImg = image::Image::Open(fp, alloc, fmt, 0, 0);
	}

	if (curImg.get() == NULL)
		return (SceInt32)0x8010400D;

	common::SharedPtr<image::Image> preConvertImg;
	if (option->scale.w > 0 && option->scale.h > 0 &&
	    (uint32_t)option->resize_type >= 2U) {
		preConvertImg = curImg;
		curImg = curImg->ConvertMode(ImageMode_RGBA8888,
					     image::ImageConvertModeType_Default);
	}

	image::ImageExtent ext = curImg->GetExtent();

	if (ext.w > 1980 || ext.h > 1080)
		return (SceInt32)0x80104012;

	image::ImageRect subRect;

	subRect.origin.x = 0;
	subRect.origin.y = 0;
	subRect.extent.w = ext.w;
	subRect.extent.h = ext.h;
	if (option->sub_rect.extent.w > 0 && option->sub_rect.extent.h > 0) {
		if (option->sub_rect.origin.x > subRect.origin.x)
			subRect.origin.x = option->sub_rect.origin.x;
		if (option->sub_rect.origin.y > subRect.origin.y)
			subRect.origin.y = option->sub_rect.origin.y;
		if (subRect.origin.x + option->sub_rect.extent.w < ext.w)
			subRect.extent.w = option->sub_rect.extent.w;
		else
			subRect.extent.w = ext.w - subRect.origin.x;
		if (subRect.origin.y + option->sub_rect.extent.h < ext.h)
			subRect.extent.h = option->sub_rect.extent.h;
		else
			subRect.extent.h = ext.h - subRect.origin.y;
		if (subRect.extent.w <= 0 || subRect.extent.h <= 0)
			return err;
		curImg->SetDecSubRect(subRect);
		ext.w = subRect.extent.w;
		ext.h = subRect.extent.h;
	}

	common::SharedPtr<image::Image> preResizeImg;
	if (option->scale.w > 0 && option->scale.h > 0) {
		int32_t targetW = option->scale.w;
		int32_t targetH = option->scale.h;

		if (option->keep_aspect) {
			float srcAspect = (float)ext.w / (float)ext.h;
			float dstAspect = (float)targetW / (float)targetH;

			if (dstAspect <= srcAspect) {
				float scaledH = (float)targetW / srcAspect;

				if (scaledH < 1.0f)
					scaledH = 1.0f;
				targetH = (int32_t)scaledH;
			} else {
				float scaledW = srcAspect * (float)targetH;

				if (scaledW < 1.0f)
					scaledW = 1.0f;
				targetW = (int32_t)scaledW;
			}
		}
		image::ImageExtent dstExt;

		dstExt.w = targetW;
		dstExt.h = targetH;
		if (preConvertImg.get() != NULL) {
			preResizeImg = curImg;
			curImg = curImg->Resize(dstExt, option->resize_type);
		} else {
			curImg->SetDecExtent(dstExt, option->resize_type);
		}
	}

	common::SharedPtr<image::Image> preRotateImg;
	if (option->rotate_type != 0) {
		preRotateImg = curImg;
		curImg = curImg->Rotate((image::ImageRotateType)option->rotate_type);
	}

	common::SharedPtr<image::Image> preFlipImg;
	if (option->flip_type != 0) {
		preFlipImg = curImg;
		curImg = curImg->Flip((image::ImageFlipType)option->flip_type);
	}

	common::SharedPtr<image::Image> preOrderImg;
	if ((int32_t)option->image_order != -1) {
		preOrderImg = curImg;
		curImg = curImg->ConvertMode((ImageMode)option->image_order,
					     (image::ImageConvertModeType)option->image_order_param);
	}

	common::SharedPtr<image::Image> preEdgeImg;
	if (option->extlines != 0) {
		preEdgeImg = curImg;
		curImg = curImg->CopyWithEdge(option->extlines);
	}

	ImageOrder order = curImg->GetOrder();

	if (order == ImageOrder_Linear && option->surface_order == ImageOrder_Tiled)
		order = ImageOrder_Tiled;

	image::ImageExtent finalExt = curImg->GetExtent();
	image::ImagePoint arrSize = curImg->GetArraySize();
	int32_t numPages = (arrSize.x > 1) ? arrSize.x : 1;

	intrusive_ptr<graph::Surface> surf(new graph::Surface(
		pool, finalExt.w, finalExt.h, curImg->GetMode(), order, arrSize.y, 0, 0, numPages,
		false));

	outSurface = surf;
	if (outSurface.get() == NULL)
		return (SceInt32)0x8010400E;

	for (int32_t page = 0; page < numPages; ++page) {
		image::ImagePoint pt;

		pt.x = page;
		pt.y = 0;
		curImg->SetArrayPos(pt);
		image::ImageBuffer imgBuf = curImg->ToBuffer(true);

		if (imgBuf.buff == NULL)
			return (SceInt32)0x8010400D;
		void *dst = outSurface->Lock(page);

		if (dst != NULL) {
			size_t copyBytes = curImg->GetMemPitch(0) * (size_t)finalExt.h;

			sce_paf_memcpy(dst, imgBuf.buff, copyBytes);
			outSurface->Unlock();
		}
	}
	return 0;
}

void TweetPage::UpdateLayout()
{
	if (m_contentRoot == NULL || m_textBox == NULL)
		return;

	bool hasMedia = !m_mediaPath.empty();
	float textHeight = 120.0f;

	if (hasMedia) {
		if (textHeight < 44.0f)
			textHeight = 44.0f;
		if (textHeight > 120.0f)
			textHeight = 120.0f;
	} else {
		if (textHeight < 120.0f)
			textHeight = 120.0f;
		if (textHeight > 144.0f)
			textHeight = 144.0f;
	}

	float boxHeight = textHeight;

	if (hasMedia) {
		boxHeight = textHeight + 22.0f + 26.0f + 160.0f;
		if (boxHeight < 192.0f)
			boxHeight = 192.0f;
		if (boxHeight > 354.0f)
			boxHeight = 354.0f;
	} else {
		if (boxHeight < 116.0f)
			boxHeight = 116.0f;
		if (boxHeight > 154.0f)
			boxHeight = 154.0f;
	}

	math::v4 boxSize = *m_contentRoot->GetSize(1);
	math::v4 textSize = *m_textBox->GetSize(1);
	float deltaBox = boxSize.extract_y() - boxHeight;

	if (deltaBox != 0.0f) {
		math::v4 newBoxSize(boxSize.extract_x(), boxHeight, boxSize.extract_z(),
				    boxSize.extract_w());
		Timer *tBox = new Timer(21.0f, Timer::FUNC_LINEAR, Timer::REPEAT_NONE, NULL);

		m_contentRoot->SetSize(newBoxSize, tBox, 0x10004, 2, 0.0f, NULL, NULL);
		if (m_headerBox != NULL) {
			Timer *tHdr =
				new Timer(21.0f, Timer::FUNC_LINEAR, Timer::REPEAT_NONE, NULL);

			m_headerBox->SetSize(newBoxSize, tHdr, 0x10004, 0, 0.0f, NULL, NULL);
		}
	}

	float deltaText = textSize.extract_y() - textHeight;

	if (deltaText != 0.0f) {
		math::v4 newTextSize(textSize.extract_x(), textHeight, textSize.extract_z(),
				     textSize.extract_w());

		m_textBox->SetSize(newTextSize, NULL, 0x10004, 0, 0.0f, NULL, NULL);
	}

	if (deltaBox != 0.0f || deltaText != 0.0f) {
		math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
		math::v4 tbPos = m_textBox->GetPos(0, NULL, zero);
		math::v4 tbSize = *m_textBox->GetSize(0);
		float previewY = tbPos.extract_y() - tbSize.extract_y() - 26.0f;

		if (m_previewImage != NULL) {
			math::v4 prevPos = m_previewImage->GetPos(0, NULL, zero);

			if (prevPos.extract_y() != previewY) {
				math::v4 targetPrev(prevPos.extract_x(), previewY,
						    prevPos.extract_z(), prevPos.extract_w());
				Timer *tPrev = new Timer(21.0f, Timer::FUNC_LINEAR,
							 Timer::REPEAT_NONE, NULL);

				m_previewImage->SetPos(targetPrev, tPrev, 0x10000, 0, 0.0f, NULL,
						       NULL);
				if (m_removeBtn != NULL) {
					math::v4 remPos = m_removeBtn->GetPos(0, NULL, zero);
					math::v4 targetRem(targetPrev.extract_x() - 8.0f,
							   targetPrev.extract_y() + 8.0f,
							   remPos.extract_z(),
							   remPos.extract_w());
					Timer *tRem = new Timer(21.0f, Timer::FUNC_LINEAR,
								Timer::REPEAT_NONE, NULL);

					m_removeBtn->SetPos(targetRem, tRem, 0x10000, 0, 0.0f,
							    NULL, NULL);
				}
			}
		}
		UpdateCharCounter(m_lastCharCount, false);
	}
}

void TweetPage::UpdateScrollPosition()
{
	if (m_contentRoot == NULL || m_bgDrawer == NULL || m_textBox == NULL)
		return;

	float offsetY = 32.0f;

	if (!m_mediaPath.empty()) {
		float drawerH = m_bgDrawer->GetSize(1)->extract_y();

		if (drawerH > 270.0f)
			offsetY = (drawerH + 32.0f) - 270.0f;
	}

	math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
	math::v4 curPos = m_contentRoot->GetPos(1, NULL, zero);
	float dur = 25.0f;
	float drawerH = m_bgDrawer->GetSize(1)->extract_y();
	float overflow = 0.0f;

	if (m_textBox->IsEditing()) {
		offsetY = (drawerH + 64.0f) - 16.0f;
		if (!m_mediaPath.empty())
			offsetY -= (m_previewHeight + 16.0f);
		overflow = (drawerH - offsetY) - 266.0f;
		dur = 32.0f;

		ui::Widget *guideText =
			m_contentRoot->FindChild(IDParam("", TW_WIDGET_GUIDE_TEXT_ID), 0);

		if (guideText != NULL) {
			math::v4 dimColor(0.35f, 0.35f, 0.35f, 0.0f);
			Timer *tCol = new Timer(0.0f, Timer::FUNC_LINEAR, Timer::REPEAT_NONE, -1,
						NULL);

			guideText->SetColor(dimColor, tCol, 0x10001, 2, 0.0f, NULL, NULL);
		}
	} else {
		uint32_t textLen = 0;

		m_textBox->GetLength(textLen);
		overflow = (drawerH - offsetY) - 266.0f;

		ui::Widget *guideText =
			m_contentRoot->FindChild(IDParam("", TW_WIDGET_GUIDE_TEXT_ID), 2);

		if (guideText != NULL) {
			if (textLen != 0) {
				math::v4 hiddenColor(0.35f, 0.35f, 0.35f, 0.0f);
				Timer *tCol = new Timer(0.0f, Timer::FUNC_LINEAR,
							Timer::REPEAT_NONE, -1, NULL);

				guideText->SetColor(hiddenColor, tCol, 0x10001, 2, 0.0f, NULL,
						    NULL);
			} else {
				math::v4 visColor(0.35f, 0.35f, 0.35f, 1.0f);
				Timer *tCol = new Timer(0.0f, Timer::FUNC_LINEAR,
							Timer::REPEAT_NONE, -1, NULL);

				guideText->SetColor(visColor, tCol, 0x10001, 2, 0.0f, NULL, NULL);
			}
		}
	}

	if (overflow > 0.0f)
		offsetY += overflow;
	if (curPos.extract_y() != offsetY) {
		if ((offsetY + 55.0f) + 40.0f > 256.0f)
			offsetY = 161.0f;
		m_contentRoot->KillAnim(0x10000);
		math::v4 targetPos(0.0f, offsetY, 0.0f, 0.0f);
		Timer *tPos = new Timer(dur, Timer::FUNC_LINEAR, Timer::REPEAT_NONE, -1, NULL);

		m_contentRoot->SetPos(targetPos, tPos, 0x10000, 2, 0.0f, NULL, NULL);
	}
}

void TweetPage::UpdateCharCounter(SceUInt32 charCount, bool disableTweetBtn)
{
	math::v4 overColor(0.9f, 0.25f, 0.22f, 1.0f);

	if (m_contentRoot != NULL) {
		ui::Widget *tweetBtn =
			m_contentRoot->FindChild(IDParam("", TW_WIDGET_TWEET_BTN_ID), 0);

		if (tweetBtn != NULL) {
			if (!disableTweetBtn && charCount != 0 && charCount <= TW_MAX_TWEET_CHARS)
				((ui::ButtonBase *)tweetBtn)->Enable(false);
			else
				((ui::ButtonBase *)tweetBtn)->Disable(false);
		}
	}

	if (m_charBarObj != NULL && m_owner != NULL) {
		if (charCount <= TW_MAX_TWEET_CHARS) {
			intrusive_ptr<graph::Surface> tex =
				m_owner->GetTexture(TW_TEX_BAR_NORMAL_ID);

			m_charBarObj->SetTexture(tex, 0);
		} else {
			intrusive_ptr<graph::Surface> tex = m_owner->GetTexture(TW_TEX_BAR_OVER_ID);

			m_charBarObj->SetTexture(tex, 0);
		}
	}

	if (m_headerBox != NULL) {
		float ratio = (float)charCount / 140.0f;

		if (ratio > 1.0f)
			ratio = 1.0f;
		float barW = (ratio * 418.0f) - 4.0f;

		if (barW < 0.0f)
			barW = 0.0f;

		math::v4 barSize(barW, 10.0f, 0.0f, 0.0f);
		Timer *tSize = new Timer(0.0f, Timer::FUNC_LINEAR, Timer::REPEAT_NONE, -1, NULL);

		m_headerBox->SetObjAnim(2, 0x20200, barSize, tSize, 2);

		math::v4 barPos((barW * 0.5f) + 102.0f, 1.0f, 0.0f, 0.0f);
		Timer *tPos = new Timer(0.0f, Timer::FUNC_LINEAR, Timer::REPEAT_NONE, -1, NULL);

		m_headerBox->SetObjAnim(2, 0x20100, barPos, tPos, 2);

		graph::TextObj *counterObj = (graph::TextObj *)m_headerBox->GetDrawObj(4);

		if (counterObj != NULL) {
			SceInt32 remaining = (SceInt32)TW_MAX_TWEET_CHARS - (SceInt32)charCount;

			if (remaining >= 0) {
				math::v4 normalColor((float)m_textColor.r / 255.0f,
						     (float)m_textColor.g / 255.0f,
						     (float)m_textColor.b / 255.0f,
						     (float)m_textColor.a / 255.0f);
				Timer *tCol = new Timer(0.0f, Timer::FUNC_LINEAR,
							Timer::REPEAT_NONE, -1, NULL);

				m_headerBox->SetObjAnim(4, 0x20300, normalColor, tCol, 2);
			} else {
				Timer *tCol = new Timer(0.0f, Timer::FUNC_LINEAR,
							Timer::REPEAT_NONE, -1, NULL);

				m_headerBox->SetObjAnim(4, 0x20300, overColor, tCol, 2);
			}

			char numBuf[32];

			sce_paf_snprintf(numBuf, sizeof(numBuf), "%d", remaining);
			LxString numUtf8(numBuf);
			LxWString numWide;

			LxUtf8ToWString(numWide, numUtf8);
			wstring numStr(numWide.CStr(), numWide.Length());

			counterObj->SetString(numStr);
		}
	}
	m_lastCharCount = charCount;
}

void TweetPage::RefreshTextState()
{
	if (m_contentRoot == NULL || m_textBox == NULL)
		return;
	wstring text;

	m_textBox->GetString(text);
	LxWString lxText(text.c_str(), text.length());
	SceUInt32 charCount = ComputeTweetLength(lxText);

	if (!m_mediaPath.empty())
		charCount += (SceUInt32)m_charsPerMedia;

	bool allSpaces = true;

	for (SceSize i = 0; i < text.length(); ++i) {
		if (text.c_str()[i] != L' ') {
			allSpaces = false;
			break;
		}
	}

	bool disableBtn = false;

	if (m_requireText != 0)
		disableBtn = allSpaces;
	else if (m_mediaPath.empty())
		disableBtn = allSpaces;
	if (m_requirePhoto != 0 && m_mediaPath.empty())
		disableBtn = true;

	UpdateCharCounter(charCount, disableBtn);
}

void TweetPage::OnPageInit(ui::Widget *pageWidget)
{
	m_pageWidget = pageWidget;
	if (pageWidget == NULL)
		return;

	math::v4 textColor((float)m_textColor.r / 255.0f, (float)m_textColor.g / 255.0f,
			   (float)m_textColor.b / 255.0f, (float)m_textColor.a / 255.0f);

	ui::Widget *guideText = pageWidget->FindChild(IDParam("", TW_WIDGET_GUIDE_TEXT_ID), 0);

	if (guideText != NULL && (sceKernelGetModelForCDialog() & 0x20000) != 0 &&
	    m_owner != NULL) {
		IDParam tvGuideId("msg_twi_tweet_guide_tv");
		const wchar_t *tvGuideStr = m_owner->GetString(tvGuideId);

		if (tvGuideStr != NULL) {
			wstring ws(tvGuideStr);

			guideText->SetString(ws);
		}
	}

	m_mediaPath = m_initialMediaPath;

	ui::Widget *bgPlane = pageWidget->FindChild(IDParam("", TW_WIDGET_BG_PLANE_ID), 0);

	if (bgPlane != NULL) {
		math::v4 bgColor((float)m_bgColor.r / 255.0f, (float)m_bgColor.g / 255.0f,
				 (float)m_bgColor.b / 255.0f, (float)m_bgColor.a / 255.0f);

		bgPlane->SetColor(bgColor, NULL, 0x10001, 0, 0.0f, NULL, NULL);
	}

	m_contentRoot = pageWidget->FindChild(IDParam("", TW_WIDGET_CONTENT_ROOT_ID), 0);
	if (m_contentRoot != NULL) {
		math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);

		m_contentRoot->SetColor(zero, NULL, 0x10001, 0, 0.0f, NULL, NULL);
		m_headerBox = (ui::CompositeDrawer *)m_contentRoot->FindChild(
			IDParam("", TW_WIDGET_HEADER_BOX_ID), 0);

		ui::Widget *prevWidget =
			m_contentRoot->FindChild(IDParam("", TW_WIDGET_PREVIEW_IMG_ID), 2);

		if (prevWidget != NULL) {
			math::v4 hiddenWhite(1.0f, 1.0f, 1.0f, 0.0f);
			math::v4 prevPos(-328.0f, -57.0f, 0.0f, 0.0f);

			prevWidget->SetColor(hiddenWhite, NULL, 0x10001, 0, 0.0f, NULL, NULL);
			prevWidget->SetSize(zero, NULL, 0x10004, 0, 0.0f, NULL, NULL);
			prevWidget->SetPos(prevPos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
			m_previewImage = prevWidget;
		}

		ui::Widget *remWidget =
			m_contentRoot->FindChild(IDParam("", TW_WIDGET_REMOVE_BTN_ID), 2);

		if (remWidget != NULL) {
			math::v4 hiddenWhite(1.0f, 1.0f, 1.0f, 0.0f);
			math::v4 remPos(-336.0f, -41.0f, 0.0f, 0.0f);

			remWidget->SetColor(hiddenWhite, NULL, 0x10001, 0, 0.0f, NULL, NULL);
			remWidget->SetSize(zero, NULL, 0x10004, 0, 0.0f, NULL, NULL);
			remWidget->SetPos(remPos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
			remWidget->AddEventCallback(TW_EV_BUTTON_DECIDE, OnRemoveMediaClick, this);
			if (m_hideRemoveButton != 0)
				((ui::ButtonBase *)remWidget)->Disable(false);
			m_removeBtn = remWidget;
		}

		if (!m_mediaPath.empty())
			StartJob(TWEET_JOB_IMAGE, "TweetPageJob_Image");

		ui::Widget *photoWidget =
			m_contentRoot->FindChild(IDParam("", TW_WIDGET_PHOTO_BTN_ID), 0);

		if (photoWidget != NULL) {
			if (m_disablePhotoImport != 0) {
				photoWidget->SetColor(zero, NULL, 0x10001, 0, 0.0f, NULL, NULL);
				photoWidget->SetSize(zero, NULL, 0x10004, 0, 0.0f, NULL, NULL);
				((ui::ButtonBase *)photoWidget)->Disable(false);
				m_photoBtn = NULL;
			} else {
				photoWidget->AddEventCallback(TW_EV_BUTTON_DECIDE, OnPhotoBtnClick,
							      this);
				m_photoBtn = (ui::ButtonBase *)photoWidget;
				if (m_colorFlag != 0) {
					graph::DrawObj *drawObj = photoWidget->GetDrawObj(0);

					if (drawObj != NULL)
						drawObj->SetColor(textColor);
				}
				if (!m_mediaPath.empty())
					m_photoBtn->Disable(false);
				else
					m_photoBtn->Enable(false);
			}
		}

		if (m_headerBox != NULL && m_owner != NULL) {
			graph::PlaneObj *faceDefault = new graph::PlaneObj(s_twDrawStyle);

			if (faceDefault != NULL) {
				faceDefault->SetSize(math::v3(80.0f, 80.0f, 0.0f));
				faceDefault->SetPos(math::v3(40.0f, 0.0f, 0.0f));
				intrusive_ptr<graph::Surface> defTex =
					m_owner->GetTexture(TW_TEX_FACEICON_DEFAULT_ID);

				faceDefault->SetTexture(defTex, 0);
				common::SharedPtr<graph::DrawObj> obj(faceDefault);

				m_headerBox->InsertDrawObj(obj, 1, false);
			}

			StartJob(TWEET_JOB_FACEICON, "TweetPageJob_Faceicon");

			m_charBarObj = new graph::PlaneObj(s_twDrawStyle);
			if (m_charBarObj != NULL) {
				m_charBarObj->SetSize(math::v3(0.0f, 0.0f, 0.0f));
				m_charBarObj->SetPos(math::v3(100.0f, 1.0f, 0.0f));
				intrusive_ptr<graph::Surface> barTex =
					m_owner->GetTexture(TW_TEX_BAR_NORMAL_ID);

				m_charBarObj->SetTexture(barTex, 0);
				common::SharedPtr<graph::DrawObj> obj(m_charBarObj);

				m_headerBox->InsertDrawObj(obj, 2, false);
			}

			graph::PlaneObj *barBg = new graph::PlaneObj(s_twDrawStyle);

			if (barBg != NULL) {
				barBg->SetSize(math::v3(418.0f, 14.0f, 0.0f));
				barBg->SetPos(math::v3(309.0f, 1.0f, 0.0f));
				intrusive_ptr<graph::Surface> bgTex =
					m_owner->GetTexture(TW_TEX_BAR_BG_ID);

				barBg->SetTexture(bgTex, 0);
				common::SharedPtr<graph::DrawObj> obj(barBg);

				m_headerBox->InsertDrawObj(obj, 3, false);
			}

			graph::TextObj *counterObj = CreateCounterTextObj();

			if (counterObj != NULL) {
				counterObj->SetPos(math::v3(488.0f, -26.0f, 0.0f));
				counterObj->SetSize(math::v3(60.0f, 0.0f, 0.0f));
				counterObj->SetLayoutAttribute(graph::TextLayoutAttribute_AlignX,
							       0);
				counterObj->SetStyleAttribute(graph::TextStyleAttribute_Bold, 0, 0,
							      true);
				counterObj->SetStyleAttribute(graph::TextStyleAttribute_ShadowColor,
							      0, 0,
							      math::v4(0.0f, 0.0f, 0.0f, 0.14f));
				counterObj->SetStyleAttribute(graph::TextStyleAttribute_Shadow, 0,
							      0, true);
				common::SharedPtr<graph::DrawObj> obj(counterObj);

				m_headerBox->InsertDrawObj(obj, 4, false);
			}
		}

		m_bgDrawer = (ui::CompositeDrawer *)m_contentRoot->FindChild(
			IDParam("", TW_WIDGET_BG_DRAWER_ID), 0);
		if (m_bgDrawer != NULL && m_owner != NULL) {
			graph::PlaneObj *cardBg = new graph::PlaneObj(s_twDrawStyle);

			if (cardBg != NULL) {
				intrusive_ptr<graph::Surface> cardTex =
					m_owner->GetTexture(TW_TEX_CARD_BG_ID);

				cardBg->SetTexture(cardTex, 0);
				cardBg->SetSize(math::v3(706.0f, 89.0f, 0.0f));
				cardBg->SetDivCenterPos(-44.0f);
				common::SharedPtr<graph::DrawObj> obj(cardBg);

				m_bgDrawer->InsertDrawObj(obj, 1, false);
			}
		}

		m_textBox = FindTwTextBox(m_contentRoot, TW_WIDGET_TEXTBOX_ID);
		if (m_textBox != NULL) {
			if (m_requireText != 0)
				m_textBox->SetEditMode(false);
			m_textBox->AddEventCallback(TW_EV_TEXTBOX_EDIT_BEGIN, OnTextBoxEditBegin,
						    this);
			m_textBox->AddEventCallback(TW_EV_TEXTBOX_EDIT_END, OnTextBoxEditEnd, this);
			m_textBox->AddEventCallback(TW_EV_TEXTBOX_CHANGE, OnTextBoxChange, this);
			m_textBox->AddEventCallback(TW_EV_TEXTBOX_ENTER, OnTextBoxChange, this);
			m_textBox->AddEventCallback(TW_EV_TEXTBOX_IME_SIZE, OnTextBoxChange, this);
			m_textBox->SetString(m_initialText);
		}

		ui::Widget *tweetBtn =
			pageWidget->FindChild(IDParam("", TW_WIDGET_TWEET_BTN_ID), 0);

		if (tweetBtn != NULL) {
			tweetBtn->AddEventCallback(TW_EV_BUTTON_DECIDE, OnTweetClick, this);
			if (m_colorFlag != 0) {
				graph::DrawObj *drawObj = tweetBtn->GetDrawObj(0);

				if (drawObj != NULL)
					drawObj->SetColor(textColor);
			}
		}

		m_cancelBtn = pageWidget->FindChild(IDParam("", TW_WIDGET_CANCEL_BTN_ID), 0);
		if (m_cancelBtn != NULL) {
			m_cancelBtn->AddEventCallback(TW_EV_BUTTON_DECIDE, OnCancelClick, this);
			if (m_colorFlag != 0) {
				graph::DrawObj *drawObj = m_cancelBtn->GetDrawObj(0);

				if (drawObj != NULL)
					drawObj->SetColor(textColor);
			}
		}
	}

	UpdateScrollPosition();
	RefreshTextState();
	UpdateLayout();
}

void TweetPage::LaunchPhotoImport()
{
	PhotoImportSubParam param;
	PhotoImportFileData fileData;

	sceClibMemset(&param, 0, sizeof(param));
	param.sdkVersion = 0xFFFFFFFFU;
	param.commonParam.magic = SCE_COMMON_DIALOG_MAGIC_NUMBER + (SceUInt32)(uintptr_t)&param.commonParam;
	param.mode = 0;
	param.visibleCategory = (m_photoFilter != 0) ? 4 : 7;
	param.itemCount = 1;

	sceClibMemset(&fileData, 0, sizeof(fileData));
	fileData.maxCount = 60;
	SceCommonDialog_FCDA2F0D(&param, &fileData);
}

void TweetPage::HideAttachedPreview()
{
	if (m_previewImage != NULL) {
		math::v4 fadeOut(1.0f, 1.0f, 1.0f, 0.0f);
		Timer *tCol = new Timer(0.0f, Timer::FUNC_LINEAR, Timer::REPEAT_NONE, -1, NULL);

		m_previewImage->SetColor(fadeOut, tCol, 0x10001, 0, 0.0f, NULL, NULL);

		math::v4 zeroSize(0.0f, 0.0f, 0.0f, 0.0f);
		Timer *tSize = new Timer(21.0f, Timer::FUNC_QUAD_OUT, Timer::REPEAT_NONE, -1, NULL);

		m_previewImage->SetSize(zeroSize, tSize, 0x10004, 0, 0.0f, NULL, NULL);
	}
	if (m_removeBtn != NULL) {
		math::v4 fadeOut(1.0f, 1.0f, 1.0f, 0.0f);
		Timer *tCol = new Timer(0.0f, Timer::FUNC_LINEAR, Timer::REPEAT_NONE, -1, NULL);

		m_removeBtn->SetColor(fadeOut, tCol, 0x10001, 0, 0.0f, NULL, NULL);

		math::v4 zeroSize(0.0f, 0.0f, 0.0f, 0.0f);
		Timer *tSize = new Timer(21.0f, Timer::FUNC_QUAD_OUT, Timer::REPEAT_NONE, -1, NULL);

		m_removeBtn->SetSize(zeroSize, tSize, 0x10004, 0, 0.0f, NULL, NULL);
	}
}

void TweetPage::OnPhotoImportFinished(const PhotoImportSubResult &result)
{
	if (result.result == 0) {
		m_mediaPath = m_importedPhotoPath;
		StartJob(TWEET_JOB_IMAGE, "TweetPageJob_Image");
	}
	if (m_mediaPath.empty())
		HideAttachedPreview();
	RefreshTextState();
	if (m_photoBtn != NULL) {
		if (!m_mediaPath.empty())
			m_photoBtn->Disable(false);
		else
			m_photoBtn->Enable(false);
	}
}

void TweetPage::StartJob(TweetJobId jobId, const char *jobName)
{
	new TwJobItem((void *)(intptr_t)jobId, this, this, jobName);
}

SceInt32 TweetPage::LoadAttachedImage(TwJobItem *job)
{
	(void)job;
	if (m_previewImage == NULL || m_mediaPath.empty())
		return 0;

	graph::DrawObj *drawObj = m_previewImage->GetDrawObj(0);

	if (drawObj == NULL)
		return 0;

	graph::Surface::LoadOption opt;

	sce_paf_memset(&opt, 0, sizeof(opt));
	opt.scale.w = 194;
	opt.scale.h = 194;
	opt.keep_aspect = true;
	opt.resize_type = image::ImageResizeType_Linear;
	opt.image_order = (ImageOrder)-1;

	intrusive_ptr<graph::Surface> surf;
	SceInt32 ret = TwLoadImageSurface(surf, m_mediaPath.c_str(), &opt, NULL, NULL);

	if (ret >= 0 && surf.get() != NULL) {
		m_previewWidth = (float)surf->GetWidth();
		m_previewHeight = (float)surf->GetHeight();
		m_previewImage->SetTexture(surf);

		math::v4 sz(m_previewWidth, m_previewHeight, 0.0f, 0.0f);
		Timer *tPrevSize =
			new Timer(21.0f, Timer::FUNC_QUAD_OUT, Timer::REPEAT_NONE, -1, NULL);

		m_previewImage->SetSize(sz, tPrevSize, 0x10004, 0, 0.0f, NULL, NULL);

		math::v4 opaque(1.0f, 1.0f, 1.0f, 1.0f);
		Timer *tPrevCol =
			new Timer(0.0f, Timer::FUNC_LINEAR, Timer::REPEAT_NONE, -1, NULL);

		m_previewImage->SetColor(opaque, tPrevCol, 0x10001, 0, 0.0f, NULL, NULL);
	}
	if (m_removeBtn != NULL && ret >= 0 && surf.get() != NULL) {
		if (m_hideRemoveButton == 0 ||
		    sce_paf_strcmp(m_mediaPath.c_str(), m_initialMediaPath.c_str()) != 0) {
			math::v4 btnSize(46.0f, 46.0f, 0.0f, 0.0f);
			Timer *tRemSize = new Timer(21.0f, Timer::FUNC_QUAD_OUT, Timer::REPEAT_NONE,
						    -1, NULL);

			m_removeBtn->SetSize(btnSize, tRemSize, 0x10004, 0, 0.0f, NULL, NULL);

			math::v4 opaque(1.0f, 1.0f, 1.0f, 1.0f);
			Timer *tRemCol =
				new Timer(0.0f, Timer::FUNC_LINEAR, Timer::REPEAT_NONE, -1, NULL);

			m_removeBtn->SetColor(opaque, tRemCol, 0x10001, 0, 0.0f, NULL, NULL);
			((ui::ButtonBase *)m_removeBtn)->Enable(false);
		} else {
			((ui::ButtonBase *)m_removeBtn)->Disable(false);
		}
	}
	return ret;
}

SceInt32 TweetPage::OnFaceIconLoaded(TwJobItem *job,
				     intrusive_ptr<graph::Surface> &surface,
				     const char *screenName)
{
	(void)job;
	if (m_headerBox != NULL && m_owner != NULL) {
		graph::PlaneObj *faceObj = new graph::PlaneObj(s_twDrawStyle);

		if (faceObj != NULL) {
			faceObj->SetSize(math::v3(78.0f, 78.0f, 0.0f));
			faceObj->SetPos(math::v3(40.0f, 0.0f, 0.0f));
			intrusive_ptr<graph::Surface> baseTex =
				m_owner->GetTexture(TW_TEX_FACEICON_BASE_ID);

			faceObj->SetTexture(baseTex, 0);
			intrusive_ptr<graph::Surface> maskTex =
				m_owner->GetTexture(TW_TEX_FACEICON_MASK_ID);

			faceObj->SetTexture(maskTex, 1);
			faceObj->SetAlign(graph::PlaneObj::ALIGN_CENTER,
					  graph::PlaneObj::ALIGN_CENTER);
			if (surface.get() != NULL)
				faceObj->SetTexture(surface, 0);
			common::SharedPtr<graph::DrawObj> obj(faceObj);

			m_headerBox->InsertDrawObj(obj, 0, false);
		}
	}
	if (screenName != NULL && m_headerBox != NULL) {
		graph::TextObj *nameObj = CreateScreenNameTextObj();

		if (nameObj != NULL) {
			nameObj->SetPos(math::v3(309.0f, 26.0f, 0.0f));
			nameObj->SetSize(math::v3(418.0f, 0.0f, 0.0f));
			nameObj->SetLayoutAttribute(graph::TextLayoutAttribute_AlignX, 0);
			nameObj->SetStyleAttribute(graph::TextStyleAttribute_Bold, 0, 0, true);
			nameObj->SetStyleAttribute(graph::TextStyleAttribute_ShadowColor, 0, 0,
						   math::v4(0.0f, 0.0f, 0.0f, 0.14f));
			nameObj->SetStyleAttribute(graph::TextStyleAttribute_Shadow, 0, 0, true);
			common::SharedPtr<graph::DrawObj> obj(nameObj);

			m_headerBox->InsertDrawObj(obj, 5, false);

			LxString nameUtf8(screenName);
			LxWString nameWide;

			LxUtf8ToWString(nameWide, nameUtf8);
			wstring displayName(nameWide.CStr(), nameWide.Length());

			nameObj->SetString(displayName);
			math::v4 textColor((float)m_textColor.r / 255.0f,
					   (float)m_textColor.g / 255.0f,
					   (float)m_textColor.b / 255.0f,
					   (float)m_textColor.a / 255.0f);

			nameObj->SetColor(textColor);
		}
	}
	return 0;
}

SceInt32 TweetPage::OnConfigLoaded(TwJobItem *job, SceInt32 charsPerMedia,
				   SceInt32 shortUrlLen, SceInt32 shortUrlHttpsLen)
{
	(void)job;
	m_charsPerMedia = charsPerMedia;
	m_shortUrlLen = shortUrlLen;
	m_shortUrlHttpsLen = shortUrlHttpsLen;
	return 0;
}

void TweetPage::OnImageJobDone(SceInt32 result)
{
	(void)result;
	if (m_photoBtn != NULL) {
		if (!m_mediaPath.empty())
			m_photoBtn->Disable(false);
		else
			m_photoBtn->Enable(false);
	}
	RefreshTextState();
}

void TweetPage::OnTweetJobDone(SceInt32 result)
{
	if (result == 0 && m_owner != NULL) {
		TwInfobar::Hide();
		m_owner->ClosePage(TW_PAGE_TWEET_ID);
		m_owner->FinishDialog(0);
	}
}

void TweetPage::OnCancelClick(int event, ui::Handler *handler, ui::Event *ev, void *userData)
{
	(void)event;
	(void)handler;
	(void)ev;
	TweetPage *self = (TweetPage *)userData;

	if (self != NULL && self->m_owner != NULL) {
		TwInfobar::Hide();
		self->m_owner->ClosePage(TW_PAGE_TWEET_ID);
		self->m_owner->FinishDialog(1);
	}
}

void TweetPage::OnTweetClick(int event, ui::Handler *handler, ui::Event *ev, void *userData)
{
	(void)event;
	(void)handler;
	(void)ev;
	TweetPage *self = (TweetPage *)userData;

	if (self == NULL || self->m_lastCharCount == 0 ||
	    self->m_lastCharCount > TW_MAX_TWEET_CHARS)
		return;
	if (self->m_textBox != NULL) {
		self->m_textBox->EndEdit();
		wstring text;

		self->m_textBox->GetString(text);
		string utf8;

		common::Utf16ToUtf8(text.c_str(), &utf8);
		self->m_tweetUtf8.Assign(utf8.c_str(), utf8.length());
	}
	if (self->m_owner != NULL)
		self->m_owner->MarkTweetPending();
	self->StartJob(TWEET_JOB_APPINFO_GET, "TweetPageJob_AppInfoGet");
}

void TweetPage::OnPhotoBtnClick(int event, ui::Handler *handler, ui::Event *ev, void *userData)
{
	(void)event;
	(void)handler;
	(void)ev;
	TweetPage *self = (TweetPage *)userData;

	if (self != NULL && self->m_owner != NULL)
		self->m_owner->OnPhotoImportStart();
}

void TweetPage::OnRemoveMediaClick(int event, ui::Handler *handler, ui::Event *ev,
				   void *userData)
{
	(void)event;
	(void)handler;
	(void)ev;
	TweetPage *self = (TweetPage *)userData;

	if (self == NULL)
		return;
	self->m_mediaPath.clear();
	self->HideAttachedPreview();
	self->RefreshTextState();
	if (self->m_photoBtn != NULL)
		self->m_photoBtn->Enable(false);
}

void TweetPage::OnTextBoxEditBegin(int event, ui::Handler *handler, ui::Event *ev, void *userData)
{
	(void)event;
	(void)handler;
	(void)ev;
	TweetPage *self = (TweetPage *)userData;

	if (self != NULL && self->m_contentRoot != NULL) {
		self->UpdateScrollPosition();
		if (self->m_bgDrawer != NULL)
			((ui::ButtonBase *)self->m_bgDrawer)->Disable(false);
	}
}

void TweetPage::OnTextBoxEditEnd(int event, ui::Handler *handler, ui::Event *ev, void *userData)
{
	(void)event;
	(void)handler;
	(void)ev;
	TweetPage *self = (TweetPage *)userData;

	if (self != NULL) {
		self->UpdateScrollPosition();
		if (self->m_bgDrawer != NULL)
			((ui::ButtonBase *)self->m_bgDrawer)->Enable(false);
	}
}

void TweetPage::OnTextBoxChange(int event, ui::Handler *handler, ui::Event *ev, void *userData)
{
	(void)event;
	(void)handler;
	(void)ev;
	TweetPage *self = (TweetPage *)userData;

	if (self != NULL) {
		if (self->m_contentRoot != NULL && self->m_textBox != NULL) {
			graph::TextObj *textObj = (graph::TextObj *)self->m_textBox->GetDrawObj(0);

			if (textObj != NULL) {
				uint32_t lineCount = 0;

				textObj->GetLineCount(lineCount);
				(void)lineCount;
			}
		}
		self->RefreshTextState();
		self->UpdateLayout();
	}
}

/* TwitterDialogBase */
TwitterDialogBase::TwitterDialogBase()
	: m_pageMgr(), m_session(), m_loginSubPage(), m_loginSubHandler(),
	  m_tweetPageHandler(), m_tweetPage(), m_waitDialog(), m_errorDialog(),
	  m_tweetSubmitted(false), m_subDialogActive(false)
{
	m_pageMgr.m_entries = s_twitterPageEntries;
	m_loginSubPage.m_owner = this;
	m_tweetPage.m_owner = this;
	m_loginSubHandler.m_onPageInit = OnLoginSubPageInit;
	m_loginSubHandler.m_userData = &m_loginSubPage;
	m_tweetPageHandler.m_onPageInit = OnTweetPageInit;
	m_tweetPageHandler.m_userData = &m_tweetPage;
	m_pageMgr.RegisterHandler(TW_PAGE_LOGIN_SUB_ID, &m_loginSubHandler);
	m_pageMgr.RegisterHandler(TW_PAGE_TWEET_ID, &m_tweetPageHandler);
}

TwitterDialogBase::~TwitterDialogBase()
{
	m_pageMgr.UnregisterHandler(TW_PAGE_TWEET_ID);
	m_pageMgr.UnregisterHandler(TW_PAGE_LOGIN_SUB_ID);
}

void TwitterDialogBase::OnLoad(Plugin *plugin)
{
	m_pageMgr.Init(plugin);
	TwInitPluginContext(plugin);
	m_session.Init(plugin);
	m_errorDialog.Init(plugin);
}

void TwitterDialogBase::OnUnload()
{
	m_session.Term();
	m_pageMgr.Term();
}

void TwitterDialogBase::ShowConfirmDialog(const wchar_t *message, void (*cb)(int, void *),
					  void *userData)
{
	wstring msg(message != NULL ? message : L"");

	m_waitDialog.Open(m_pageMgr.m_plugin, msg, 2, cb, userData);
}

void TwitterDialogBase::OnPermissionAccepted()
{
	m_waitDialog.Close();
	m_tweetPage.StartJob(TWEET_JOB_APPINFO_UPDATE, "TweetPageJob_AppinfoUpdate");
}

void TwitterDialogBase::OnStart()
{
	common::MainThreadCallList::Register(OnUpdate, this);
	if (SceCommonDialogMain_B9D0E5A8(COMMON_DIALOG_TYPE_TWITTER) != 0)
		return;
	CommonDialogTwitterParam *work = SceCommonDialogMain_DD2CAC30(COMMON_DIALOG_TYPE_TWITTER);

	if (work == NULL) {
		SceCommonDialogMain_5739BC42(COMMON_DIALOG_TYPE_TWITTER);
		return;
	}
	sce_paf_strncpy(work->apiName, "Start", sizeof(work->apiName));
	work->apiName[sizeof(work->apiName) - 1] = '\0';

	m_loginSubPage.m_mode = work->param.mode;
	if (work->param.commonParam.bgColor != NULL)
		m_loginSubPage.m_bgColor = *work->param.commonParam.bgColor;
	m_loginSubPage.m_textColor = work->param.textColor;
	m_loginSubPage.m_colorFlag = work->param.colorFlag;
	m_loginSubPage.m_dimHeader = work->param.disablePhotoImport;

	if (work->param.mode == TWITTER_MODE_LOGIN_ONLY) {
		if (HasTwitterOAuthTokens()) {
			OpenPage(TW_PAGE_LOGIN_SUB_ID);
		} else {
			IDParam noBindId("msg_twi_no_bind");
			const wchar_t *msg = GetString(noBindId);

			ShowConfirmDialog(msg, OnNoBindConfirmClosed, this);
		}
	} else {
		SceInt32 chatRestricted = 0;

		if (sceNpManagerGetChatRestrictionFlag(&chatRestricted) != 0 ||
		    chatRestricted != 0) {
			IDParam subId("msg_error_use_this_service_subaccount");
			const wchar_t *msg = GetString(subId);
			LxString empty;

			m_errorDialog.SetError(0, empty);
			(void)msg;
			m_errorDialog.Show(OnSubaccountErrorClosed, this, 1, 0);
		} else {
			m_tweetPage.SetParams(work->param);
			if (HasTwitterOAuthTokens()) {
				m_tweetPage.StartJob(TWEET_JOB_APPINFO_GET,
						     "TweetPageJob_AppinfoGet");
			} else {
				IDParam noBindId("msg_twi_no_bind");
				const wchar_t *msg = GetString(noBindId);

				ShowConfirmDialog(msg, OnNoBindConfirmClosed, this);
			}
		}
	}

	if (sce_paf_strncmp(work->apiName, "Start", sizeof(work->apiName)) == 0) {
		sce_paf_memset(work->apiName, 0, sizeof(work->apiName));
		SceCommonDialogMain_5739BC42(COMMON_DIALOG_TYPE_TWITTER);
	}
}

void TwitterDialogBase::OnStop()
{
	common::MainThreadCallList::Unregister(OnUpdate, this);
	m_pageMgr.CloseAll();
}

void TwitterDialogBase::FinishDialog(SceInt32 resultCode)
{
	if (SceCommonDialogMain_B9D0E5A8(COMMON_DIALOG_TYPE_TWITTER) != 0)
		return;
	CommonDialogTwitterParam *work = SceCommonDialogMain_DD2CAC30(COMMON_DIALOG_TYPE_TWITTER);

	if (work == NULL) {
		SceCommonDialogMain_5739BC42(COMMON_DIALOG_TYPE_TWITTER);
		return;
	}
	sce_paf_strncpy(work->apiName, "Term", sizeof(work->apiName));
	work->apiName[sizeof(work->apiName) - 1] = '\0';

	sce_paf_memset(&work->result, 0, sizeof(work->result));
	work->result.result = 1;
	if (SceCommonDialogMain_75F10F83(COMMON_DIALOG_TYPE_TWITTER) != 0) {
		work->result.errorCode = 2;
	} else if (resultCode >= 0 || resultCode == (SceInt32)0x80106001) {
		work->result.errorCode = resultCode;
	} else {
		work->result.errorCode = TW_ERROR_GENERIC_FAIL;
	}

	if (m_subDialogActive) {
		work->subDialogState = 3;
	} else {
		work->subDialogState = 0;
		common::MainThreadCallList::Unregister(OnUpdate, NULL);
		SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_TWITTER);
	}

	if (sce_paf_strncmp(work->apiName, "Term", sizeof(work->apiName)) == 0) {
		sce_paf_memset(work->apiName, 0, sizeof(work->apiName));
		SceCommonDialogMain_5739BC42(COMMON_DIALOG_TYPE_TWITTER);
	}
}

intrusive_ptr<graph::Surface> TwitterDialogBase::GetTexture(uint32_t texIdHash)
{
	IDParam id(texIdHash);

	return m_pageMgr.m_plugin->GetTexture(id);
}

const wchar_t *TwitterDialogBase::GetString(const IDParam &id)
{
	return m_pageMgr.m_plugin->GetString(id);
}

void TwitterDialogBase::OnPhotoImportStart()
{
	m_subDialogActive = true;
	m_tweetPage.LaunchPhotoImport();
}

void TwitterDialogBase::OnPhotoImportDone()
{
	PhotoImportSubResult res;

	sce_paf_memset(&res, 0, sizeof(res));
	scePhotoImportDialogGetResult(&res);
	scePhotoImportDialogTerm();
	m_subDialogActive = false;
	m_tweetPage.OnPhotoImportFinished(res);
}

void TwitterDialogBase::OnSubaccountErrorClosed(int buttonId, void *userData)
{
	(void)buttonId;
	TwitterDialogBase *self = (TwitterDialogBase *)userData;

	if (self != NULL)
		self->FinishDialog(3);
}

void TwitterDialogBase::OnNoBindConfirmClosed(int buttonId, void *userData)
{
	TwitterDialogBase *self = (TwitterDialogBase *)userData;

	if (self == NULL)
		return;
	if (buttonId == 4)
		self->OpenPage(TW_PAGE_LOGIN_SUB_ID);
	else
		self->FinishDialog(1);
}

void TwitterDialogBase::OnCancelJobsDone(void *arg)
{
	(void)arg;
	SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_TWITTER);
}

void TwitterDialogBase::OnUpdate(void *arg)
{
	TwitterDialogBase *self = (TwitterDialogBase *)arg;

	if (SceCommonDialogMain_B9D0E5A8(COMMON_DIALOG_TYPE_TWITTER) != 0) {
		self->m_errorDialog.Close();
		self->m_waitDialog.Close();
		common::MainThreadCallList::Unregister(OnUpdate, self);
		self->m_pageMgr.CloseAll();
		if (self->m_tweetPage.CancelAll(OnCancelJobsDone, self, true) <= 0)
			SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_TWITTER);
		return;
	}
	CommonDialogTwitterParam *work = SceCommonDialogMain_DD2CAC30(COMMON_DIALOG_TYPE_TWITTER);

	if (work == NULL) {
		SceCommonDialogMain_5739BC42(COMMON_DIALOG_TYPE_TWITTER);
		self->m_errorDialog.Close();
		self->m_waitDialog.Close();
		common::MainThreadCallList::Unregister(OnUpdate, self);
		self->m_pageMgr.CloseAll();
		if (self->m_tweetPage.CancelAll(OnCancelJobsDone, self, true) <= 0)
			SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_TWITTER);
		return;
	}

	sce_paf_strncpy(work->apiName, "OnUpdate", sizeof(work->apiName));
	work->apiName[sizeof(work->apiName) - 1] = '\0';

	if (work->subDialogState == 2) {
		if (sceTwLoginDialogGetStatus() == 2) {
			sceTwLoginDialogTerm();
			self->m_errorDialog.Close();
			self->m_waitDialog.Close();
			common::MainThreadCallList::Unregister(OnUpdate, self);
			self->m_pageMgr.CloseAll();
			if (self->m_tweetPage.CancelAll(OnCancelJobsDone, self, true) <= 0)
				SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_TWITTER);
		}
		if (scePhotoImportDialogGetStatus() == 2) {
			scePhotoImportDialogTerm();
			self->m_errorDialog.Close();
			self->m_waitDialog.Close();
			common::MainThreadCallList::Unregister(OnUpdate, self);
			self->m_pageMgr.CloseAll();
			if (self->m_tweetPage.CancelAll(OnCancelJobsDone, self, true) <= 0)
				SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_TWITTER);
		}
	} else if (work->subDialogState == 4) {
		if (sceTwLoginDialogGetStatus() == 2) {
			sceTwLoginDialogTerm();
			work->subDialogState = 5;
		}
		if (scePhotoImportDialogGetStatus() == 2) {
			scePhotoImportDialogTerm();
			work->subDialogState = 5;
		}
	} else if (work->subDialogState == 3) {
		if (sceTwLoginDialogGetStatus() == 1)
			sceTwLoginDialogAbort();
		if (scePhotoImportDialogGetStatus() == 1)
			scePhotoImportDialogAbort();
		work->subDialogState = 4;
	} else if (self->m_subDialogActive && scePhotoImportDialogGetStatus() == 2) {
		self->OnPhotoImportDone();
	} else if (sceTwLoginDialogGetStatus() == 2) {
		self->m_loginSubPage.OnFinished();
	}

	if (sce_paf_strncmp(work->apiName, "OnUpdate", sizeof(work->apiName)) == 0) {
		sce_paf_memset(work->apiName, 0, sizeof(work->apiName));
		SceCommonDialogMain_5739BC42(COMMON_DIALOG_TYPE_TWITTER);
	}
}

/* TwitterDialogApp */
TwitterDialogApp::TwitterDialogApp()
	: TwitterDialogBase(), m_waitRefCount(0), m_titleId(), m_appAuthorized(false),
	  m_authRetryCount(0)
{
	m_tweetPage.m_startFn = OnJobStart;
	m_tweetPage.m_startCtx = this;
	m_tweetPage.m_runFn = OnJobRun;
	m_tweetPage.m_runCtx = this;
	m_tweetPage.m_completeFn = OnJobComplete;
	m_tweetPage.m_completeCtx = this;
	m_tweetPage.m_cancelFn = OnJobCancel;
	m_tweetPage.m_cancelCtx = this;
}

TwitterDialogApp::~TwitterDialogApp()
{
}

void TwitterDialogApp::PushWaitDialog()
{
	if (m_waitRefCount == 0) {
		IDParam waitStrId(TW_STR_WAIT_LOADING_ID);
		const wchar_t *msg = GetString(waitStrId);
		wstring ws(msg != NULL ? msg : L"");

		m_waitDialog.Open(m_pageMgr.m_plugin, ws, 3, NULL, NULL);
	}
	m_waitRefCount++;
}

void TwitterDialogApp::PopWaitDialog()
{
	if (m_waitRefCount > 0) {
		m_waitRefCount--;
		if (m_waitRefCount == 0)
			m_waitDialog.Close();
	}
}

SceInt32 TwitterDialogApp::CheckAppPermission(TwJobItem *job, LxString &outErrorMsg)
{
	(void)job;
	m_appAuthorized = false;
	outErrorMsg.Assign(NULL, 0);
	m_titleId.clear();

	char titleIdBuf[16];
	SceInt32 ret = sceAppMgrAppParamGetString(0, 12, titleIdBuf, 10);

	if (ret != 0)
		return ret;
	m_titleId.assign(titleIdBuf, sce_paf_strlen(titleIdBuf));

	TwAppInfoValue val;

	ret = TwGetAppInfoValue(m_titleId, 0x5142006BU, val);
	if (ret == (SceInt32)0x80100005) {
		m_appAuthorized = true;
		return 0;
	}
	if (ret != 0)
		return ret;
	if (val.type == 0 && (val.intValue & 0x20ULL) != 0) {
		if ((val.intValue & 0x40ULL) != 0 && (val.intValue & 0x80ULL) != 0)
			m_appAuthorized = true;
		return 0;
	}
	return 1;
}

SceInt32 TwitterDialogApp::GrantAppPermission()
{
	if (m_titleId.empty()) {
		char titleIdBuf[16];
		SceInt32 ret = sceAppMgrAppParamGetString(0, 12, titleIdBuf, 10);

		if (ret != 0)
			return ret;
		m_titleId.assign(titleIdBuf, sce_paf_strlen(titleIdBuf));
	}

	TwAppInfoValue val;
	SceInt32 ret = TwGetAppInfoValue(m_titleId, 0x5142006BU, val);

	if (ret == 0 && val.type == 0) {
		val.intValue |= 0xE0ULL;
		ret = TwSetAppInfoValue(m_titleId, 0x5142006BU, val);
	}
	if (ret == 0)
		m_appAuthorized = true;
	return ret;
}

void TwitterDialogApp::HandleJobStart(SceInt32 jobId)
{
	m_errorDialog.Init(m_pageMgr.m_plugin);
	switch (jobId) {
	case TWEET_JOB_APPINFO_GET:
	case TWEET_JOB_APPINFO_UPDATE:
	case TWEET_JOB_TOKEN:
	case TWEET_JOB_MEDIA_CONFIG:
	case TWEET_JOB_FACEICON:
	case TWEET_JOB_IMAGE:
		PushWaitDialog();
		break;
	case TWEET_JOB_TWEET: {
		IDParam postStrId(TW_STR_WAIT_POSTING_ID);
		const wchar_t *msg = GetString(postStrId);
		wstring ws(msg != NULL ? msg : L"");

		m_waitDialog.Open(m_pageMgr.m_plugin, ws, 4, OnWaitCancel, this);
		m_waitDialog.AttachCancelButton();
		break;
	}
	default:
		break;
	}
}

SceInt32 TwitterDialogApp::HandleJobRun(SceInt32 jobId, TwJobItem *job)
{
	LxString errorMsg;
	SceInt32 ret = -1;

	switch (jobId) {
	case TWEET_JOB_APPINFO_GET:
		ret = CheckAppPermission(job, errorMsg);
		if (ret == 1) {
			m_errorDialog.SetError(TW_ERROR_NOT_ALLOWED, errorMsg);
			m_errorDialog.Show(OnNotAllowedErrorClosed, this, 2, (SceInt16)jobId);
		}
		break;
	case TWEET_JOB_APPINFO_UPDATE:
		ret = GrantAppPermission();
		break;
	case TWEET_JOB_TOKEN:
		ret = m_session.VerifyAccount(job, errorMsg);
		break;
	case TWEET_JOB_MEDIA_CONFIG: {
		SceInt32 charsPerMedia = 0;
		SceInt32 shortUrlLen = 0;
		SceInt32 shortUrlHttpsLen = 0;

		ret = m_session.GetMediaConfig(job, &charsPerMedia, &shortUrlLen,
					       &shortUrlHttpsLen, errorMsg);
		if (ret == 0 && !job->IsCanceled()) {
			ret = m_tweetPage.OnConfigLoaded(job, charsPerMedia, shortUrlLen,
							 shortUrlHttpsLen);
		}
		break;
	}
	case TWEET_JOB_FACEICON: {
		intrusive_ptr<graph::Surface> surface;

		ret = m_session.DownloadFaceIcon(job, surface, errorMsg);
		if (ret == 0 && !job->IsCanceled()) {
			ret = m_tweetPage.OnFaceIconLoaded(job, surface,
							   m_session.GetScreenName());
		}
		break;
	}
	case TWEET_JOB_IMAGE:
		ret = m_tweetPage.LoadAttachedImage(job);
		break;
	case TWEET_JOB_TWEET:
		ret = m_session.PostStatus(job, m_tweetPage.GetTweetText(),
					   m_tweetPage.GetMediaPath(), errorMsg);
		break;
	default:
		break;
	}

	if (ret < 0)
		m_errorDialog.SetError(ret, errorMsg);
	return ret;
}

void TwitterDialogApp::HandleJobComplete(SceInt32 jobId, SceInt32 result)
{
	void (*errorCb)(int, void *) = NULL;
	bool skipErrorDialog = false;

	switch (jobId) {
	case TWEET_JOB_APPINFO_GET:
		PopWaitDialog();
		if (result != 0) {
			errorCb = OnErrorCloseToCancel;
		} else if (m_appAuthorized) {
			if (IsTweetPending())
				m_tweetPage.StartJob(TWEET_JOB_TWEET, "TweetPageJob_Tweet");
			else
				m_tweetPage.StartJob(TWEET_JOB_TOKEN, "TweetPageJob_Token");
		} else if (IsTweetPending()) {
			LxString empty;

			m_errorDialog.SetError(TW_ERROR_PERMISSION_DENIED, empty);
			m_errorDialog.Show(NULL, this, 2, (SceInt16)jobId);
		} else {
			IDParam confId("msg_twi_allow_access_from_this_application_conf");
			IDParam guideId("msg_twi_change_this_setting_later_guide");
			const wchar_t *confStr = GetString(confId);
			const wchar_t *guideStr = GetString(guideId);
			wstring fullMsg(confStr != NULL ? confStr : L"");

			fullMsg.append(L"\n");
			if (guideStr != NULL)
				fullMsg.append(guideStr);
			ShowConfirmDialog(fullMsg.c_str(), OnPermissionConfirmClosed, this);
		}
		break;
	case TWEET_JOB_APPINFO_UPDATE:
		PopWaitDialog();
		if (result != 0) {
			errorCb = OnErrorCloseToCancel;
		} else if (IsTweetPending()) {
			m_tweetPage.StartJob(TWEET_JOB_TWEET, "TweetPageJob_Tweet");
		} else {
			m_tweetPage.StartJob(TWEET_JOB_TOKEN, "TweetPageJob_Token");
		}
		break;
	case TWEET_JOB_TOKEN:
		PopWaitDialog();
		if (result < 0) {
			if (result == TW_ERROR_AUTH_RETRY) {
				m_authRetryCount++;
				if (m_authRetryCount <= 1) {
					OpenLoginSubPage();
					skipErrorDialog = true;
				} else {
					LxString empty;

					m_errorDialog.SetError(TW_ERROR_AUTH_RETRY, empty);
					errorCb = OnErrorCloseToCancel;
					m_authRetryCount = 0;
				}
			} else {
				errorCb = OnErrorCloseToCancel;
			}
		} else {
			m_tweetPage.StartJob(TWEET_JOB_MEDIA_CONFIG, "TweetPageJob_Media");
		}
		break;
	case TWEET_JOB_MEDIA_CONFIG:
		PopWaitDialog();
		OpenPage(TW_PAGE_TWEET_ID);
		break;
	case TWEET_JOB_FACEICON:
		PopWaitDialog();
		break;
	case TWEET_JOB_IMAGE:
		PopWaitDialog();
		m_tweetPage.OnImageJobDone(result);
		break;
	case TWEET_JOB_TWEET:
		m_waitDialog.Close();
		m_tweetPage.OnTweetJobDone(result);
		m_tweetSubmitted = false;
		break;
	default:
		break;
	}

	if (m_waitRefCount == 0 && !skipErrorDialog && errorCb != NULL)
		m_errorDialog.Show(errorCb, this, 2, (SceInt16)jobId);
}

void TwitterDialogApp::OnJobStart(void *userData, void *ctx)
{
	TwitterDialogApp *self = (TwitterDialogApp *)ctx;

	self->HandleJobStart((SceInt32)(intptr_t)userData);
}

int TwitterDialogApp::OnJobRun(void *userData, TwJobItem *job, void *ctx)
{
	TwitterDialogApp *self = (TwitterDialogApp *)ctx;

	return self->HandleJobRun((SceInt32)(intptr_t)userData, job);
}

void TwitterDialogApp::OnJobComplete(int result, void *userData, void *ctx)
{
	TwitterDialogApp *self = (TwitterDialogApp *)ctx;

	self->HandleJobComplete((SceInt32)(intptr_t)userData, result);
}

void TwitterDialogApp::OnJobCancel(int result, void *userData, void *ctx, bool force)
{
	(void)force;
	TwitterDialogApp *self = (TwitterDialogApp *)ctx;
	SceInt32 jobId = (SceInt32)(intptr_t)userData;

	if (jobId == TWEET_JOB_TWEET && result != TW_ERROR_CANCELED &&
	    result != TW_ERROR_ABORTED) {
		self->m_tweetPage.OnTweetJobDone(result);
		self->m_waitDialog.Close();
		self->m_errorDialog.Show(OnErrorCloseToCancel, self, 2, TWEET_JOB_TWEET);
	}
}

void TwitterDialogApp::OnErrorCloseToCancel(int buttonId, void *userData)
{
	(void)buttonId;
	TwitterDialogApp *self = (TwitterDialogApp *)userData;

	if (self != NULL)
		self->FinishDialog(4);
}

void TwitterDialogApp::OnPermissionConfirmClosed(int buttonId, void *userData)
{
	TwitterDialogApp *self = (TwitterDialogApp *)userData;

	if (self == NULL)
		return;
	if (buttonId == 4)
		self->OnPermissionAccepted();
	else
		self->FinishDialog(1);
}

void TwitterDialogApp::OnWaitCancel(int buttonId, void *userData)
{
	(void)buttonId;
	TwitterDialogApp *self = (TwitterDialogApp *)userData;

	if (self != NULL)
		self->m_tweetPage.CancelAll(NULL, NULL, false);
}

void TwitterDialogApp::OnNotAllowedErrorClosed(int buttonId, void *userData)
{
	(void)buttonId;
	TwitterDialogApp *self = (TwitterDialogApp *)userData;

	if (self != NULL)
		self->FinishDialog(3);
}

/* PAF plugin callbacks */
static void TwitterPluginOnBoot()
{
}

static void TwitterPluginOnLoad(Plugin *plugin)
{
	s_twitterApp.OnLoad(plugin);
}

static void TwitterPluginOnStart()
{
	s_twitterApp.OnStart();
}

static void TwitterPluginOnStop()
{
	s_twitterApp.OnStop();
}

static void TwitterPluginOnUnload()
{
	s_twitterApp.OnUnload();
}

/* Module entry points */
extern "C" int module_start(SceSize args, const void *argp)
{
	(void)args;
	sceClibPrintf("[TwitterDialogPlugin] Module Start!\n");

	for (void (**fn)(void) = __start__Zinit_array; fn < __stop__Zinit_array; ++fn) {
		if (*fn != NULL)
			(*fn)();
	}

	s_pluginInterface.OnBoot = TwitterPluginOnBoot;
	s_pluginInterface.OnLoad = TwitterPluginOnLoad;
	s_pluginInterface.OnStart = TwitterPluginOnStart;
	s_pluginInterface.OnStop = TwitterPluginOnStop;
	s_pluginInterface.OnUnload = TwitterPluginOnUnload;

	if (argp != NULL) {
		Module *mod = *(Module *const *)argp;

		if (mod != NULL)
			mod->SetInterface(1, &s_pluginInterface);
	}
	return 0;
}

extern "C" int module_stop(SceSize args, const void *argp)
{
	(void)args;
	(void)argp;
	sceClibPrintf("[TwitterDialogPlugin] Module Stop!\n");
	__cxa_finalize(__dso_handle);
	return 0;
}
