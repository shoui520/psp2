/*
 * SceGriefReportDialog general plugin lifecycle, UI pages (caution, input,
 * confirm-block, send-success), reason picker popup list, and block-player
 * confirmation dialog (0x810004b8..0x81004a17).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/new>
#include <std/string>
#include <std/vector>
#include <std/string.h>
#include <framework.h>
#include <plugin.h>
#include <math/math.h>
#include <job/job.h>
#include <common/string_util.h>
#include <common/main_thread_call_list.h>
#include <versatileparam/idparam.h>
#include <graphics/surface/surface.h>
#include <graphics/text/text_style.h>
#include <widget/core/widget.h>
#include <widget/core/handler.h>
#include <widget/core/layouter.h>
#include <widget/w_text.h>
#include <widget/w_button.h>
#include <widget/w_image_button.h>
#include <widget/w_plane.h>
#include <widget/w_rich_text.h>
#include <widget/w_scene.h>
#include <widget/w_scroll_view_base.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "grief_report_dialog.h"
#include "popup_list_view.h"
#include "../common/src/locale_format/locale_format.h"

extern "C" {
int sceNpCheckCallback(void);
}

using namespace paf;

namespace {

/* Resource ID hashes (pages, widgets, strings, templates) */
enum {
	/* Pages */
	HASH_PAGE_BG			= 0x0894CF7Bu,	/* 143970171 */
	HASH_PAGE_CAUTION		= 0x367463CFu,	/* 913597391 */
	HASH_PAGE_INPUT			= 0x85A531ABu,	/* -2052771413 */
	HASH_PAGE_CONFIRM_BLOCK		= 0xE479C46Fu,	/* -461781905 */
	HASH_PAGE_SEND_SUCCESS		= 0xAB30AA80u,	/* -1422873984 */

	/* Caution page widgets & strings */
	HASH_WIDGET_TERMS_LINK		= 0x2673B97Au,	/* 645118330 */
	HASH_WIDGET_CAUTION_RICHTEXT	= 0x3CDC5064u,	/* 1021071460 */
	HASH_WIDGET_BTN_NEXT		= 0xEC8B979Au,	/* -326396006 */
	HASH_WIDGET_BTN_CANCEL		= 0x22E15AC7u,	/* 585194183 */
	HASH_STR_CAUTION_BODY_1		= 0x7ADF35E4u,	/* 2061448676 */
	HASH_STR_CAUTION_BODY_2		= 0xB332D6A7u,	/* -1288513881 */

	/* Input page widgets & strings */
	HASH_WIDGET_TARGET_ID_TEXT	= 0x8ABDF525u,	/* -1967262427 */
	HASH_WIDGET_ATTACH_NOTICE	= 0x2940FCFBu,	/* 692124923 */
	HASH_WIDGET_REASON_PICKER	= 0x15A50D35u,	/* 363138357 */
	HASH_WIDGET_INPUT_CANCEL	= 0x68C6F4DCu,	/* 1757869276 */
	HASH_WIDGET_INPUT_SEND		= 0x1A5510AEu,	/* 441782446 */
	HASH_WIDGET_REASON_LABEL	= 0x7799ADE5u,	/* 2006560229 */
	HASH_STR_REASON_TITLE		= 0x77E106CAu,	/* 2011236042 */
	HASH_STR_REASON_SELECT_DEFAULT	= 0xB6B8BFBBu,	/* -1229406277 */

	/* Confirm-block / Send-success page widgets & strings */
	HASH_WIDGET_CONFIRM_TEXT	= 0xDFBE1414u,	/* -541191148 */
	HASH_WIDGET_BTN_CLOSE		= 0x4C58D361u,	/* 1280889697 */
	HASH_WIDGET_BTN_BLOCK		= 0xF86BA6ABu,	/* -127162709 */
	HASH_STR_CONFIRM_BLOCK_FMT	= 0x130C411Bu,	/* 319570203 */
	HASH_STR_SEND_SUCCESS		= 0xDDA742F6u,	/* -576240906 */

	/* Block confirm dialog widgets, template & strings */
	HASH_TMPL_BLOCK_USER_INFO	= 0x99DB021Au,	/* -1713700326 */
	HASH_WIDGET_BLOCK_ONLINE_ID	= 0x6E968B47u,	/* 1855359815 */
	HASH_WIDGET_BLOCK_AVATAR	= 0xC381323Bu,	/* -1014943173 */
	HASH_STR_BLOCK_FRIEND_CONFIRM	= 0x0CF0F42Cu,	/* 217117740 */
	HASH_STR_BLOCK_USER_CONFIRM	= 0x8E721668u,	/* -1905125784 */

	/* Sign-out dialog string */
	HASH_STR_SIGNED_OUT		= 0xDB2420F4u	/* -618389260 */
};

/* Global plugin state */
struct GriefJobQueueHolder {
	~GriefJobQueueHolder()
	{
	}

	job::JobQueue *queue;
};

struct GriefUiController {
	~GriefUiController()
	{
		activeWidget = NULL;
	}

	Plugin *plugin;			/* +0x00 */
	bool cautionScrolledBottom;	/* +0x04 */
	bool reservedFlag;		/* +0x05 */
	ui::Widget *activeWidget;	/* +0x08 */
	int blockConfirmDialogId;	/* +0x0C */
};

GriefJobQueueHolder *s_jobQueueHolder = NULL;
GriefUiController *s_uiController = NULL;
IDParam s_unusedIdParam[1] = { IDParam(0u) };

/* the child with this hash, when it is a T */
#define FIND_TYPED_CHILD(T, parent, hash)                                              \
	((parent)->FindChild(IDParam(s_empty_name, (hash)), 0) != NULL &&                \
	 (parent)->FindChild(IDParam(s_empty_name, (hash)), 0)->IsInherit(T::TypeName()) \
	 ? (T *)(parent)->FindChild(IDParam(s_empty_name, (hash)), 0)                    \
	 : NULL)

/* Scroll observer attached to the caution RichText to enable Next once scrolled to bottom */
class CautionScrollObserver : public ui::ScrollViewOverScroll {
public:
	explicit CautionScrollObserver(bool *reachedBottomFlag)
		: m_basePos(0.0f, 0.0f), m_reachedBottomFlag(reachedBottomFlag)
	{
	}

	virtual ~CautionScrollObserver()
	{
	}

	virtual void Update()
	{
		if (m_view == NULL)
			return;
		ui::Widget *parent = m_view->m_parent;
		if (parent == NULL || parent->m_prepare_count != 0)
			return;

		ui::RichText *richText =
			FIND_TYPED_CHILD(ui::RichText, parent, HASH_WIDGET_CAUTION_RICHTEXT);
		if (richText == NULL)
			return;

		float contentHeight = richText->m_content_height;
		if (contentHeight == 0.0f)
			return;

		if (m_basePos.extract_y() == 0.0f) {
			math::v4 pos = m_view->m_view_parent->GetPos(
				0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
			m_basePos.set_x(pos.extract_x());
			m_basePos.set_y(pos.extract_y());
		}

		math::v4 viewSize = *m_view->GetSize(0);
		math::v4 curPos = m_view->m_view_parent->GetPos(
			0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		if (viewSize.extract_y() + curPos.extract_y() >= contentHeight) {
			ui::Widget *grandParent = parent->m_parent;
			if (grandParent != NULL) {
				ui::Button *nextBtn = FIND_TYPED_CHILD(ui::Button, grandParent, HASH_WIDGET_BTN_NEXT);
				if (nextBtn != NULL) {
					nextBtn->Enable(false);
					*m_reachedBottomFlag = true;
				}
				if (parent->IsInherit(ui::ScrollViewBase::TypeName()))
					((ui::ScrollViewBase *)parent)->SetOverScroll(NULL);
			}
		}
	}

	math::v2 m_basePos;
	bool *m_reachedBottomFlag;
};

/* Forward declarations */
void onPageCautionInit(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);
void onPageInputInit(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);
void onPageConfirmBlockInit(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);
void onPageSendSuccessInit(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);
void onErrorDialogCloseSend(SceInt32 value, SceInt32 button, void *arg);
void onErrorDialogCloseBlock(SceInt32 value, SceInt32 button, void *arg);
void onCancelButtonPressed(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);
void onNextButtonPressed(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);
void onTermsLinkPressed(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);
void onReasonPickerPressed(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);
void onSendButtonPressed(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);
void onReasonSelected(int32_t index, const PopupListItemData *item, void *userContext);
void onSendReportDone(int result, int errCode, void *arg);
void onCloseButtonPressed(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);
void onBlockButtonPressed(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);
void onAddBlockDone(int result, int errCode, void *arg);
void onCautionRichTextReady(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);
void onTermsUnloaded(const char *name);
int32_t onInputPageLayout(ui::Layouter *layouter, ui::Widget *widget, void *, void *, void *);
void onSignedOut(SceNpServiceState state, void *userdata);
void pollNpCallback(void *arg);
void onBlockConfirmDialogButton(SceInt32 value, SceInt32 button, void *arg);
void onAvatarLoaded(int result, intrusive_ptr<graph::Surface> surface, void *arg);
void onFriendCheckDone(int result, bool isFriend, void *arg);
void onBlockedCheckDone(int result, bool isBlocked, void *arg);

int openGeneral(const GriefInputGeneral *data, GriefDialogNotifyCallback cb, void *arg);
int openGroupMessage(const GriefInputGroupMessage *data, GriefDialogNotifyCallback cb, void *arg);
int openInvitation(const GriefInputInvitation *data, GriefDialogNotifyCallback cb, void *arg);
int openGameAlert(const GriefInputGameAlert *data, GriefDialogNotifyCallback cb, void *arg);
int openActivity(const GriefInputActivity *data, GriefDialogNotifyCallback cb, void *arg);

GriefPluginInterface s_pluginInterface = {
	openGeneral,
	openGroupMessage,
	openInvitation,
	openGameAlert,
	openActivity
};

__attribute__((noinline))
int createJobQueue()
{
	if (s_jobQueueHolder == NULL) {
		GriefJobQueueHolder *holder = new GriefJobQueueHolder;
		if (holder != NULL)
			holder->queue = NULL;
		s_jobQueueHolder = holder;
	}

	job::JobQueue::Option opt;
	opt.numThreads = 1;
	opt.priority = thread::GetPriority()->high;
	opt.stackSize = 0x4000;
	s_jobQueueHolder->queue = new job::JobQueue("SceGriefReportDialogGeneralQueue", &opt);
	return 0;
}

__attribute__((noinline))
int destroyJobQueue()
{
	GriefJobQueueHolder *holder = s_jobQueueHolder;
	if (holder != NULL) {
		if (holder->queue != NULL) {
			holder->queue->CancelAllItems();
			holder->queue->WaitEmpty();
			delete holder->queue;
			holder->queue = NULL;
		}
		delete s_jobQueueHolder;
		s_jobQueueHolder = NULL;
	}
	return 0;
}

__attribute__((noinline))
void createUiController(Plugin *plugin)
{
	if (s_uiController == NULL) {
		GriefUiController *ctrl = new GriefUiController;
		if (ctrl != NULL) {
			ctrl->cautionScrolledBottom = false;
			ctrl->plugin = plugin;
			ctrl->reservedFlag = false;
			ctrl->activeWidget = NULL;
			ctrl->blockConfirmDialogId = 0;
		}
		s_uiController = ctrl;
		StoreCheckoutHelper::Create();
		griefNpSetSignOutCallback(onSignedOut);
		common::MainThreadCallList::Register(pollNpCallback, NULL);
	}
}

__attribute__((noinline))
void destroyUiController()
{
	if (s_uiController != NULL) {
		common::MainThreadCallList::Unregister(pollNpCallback, NULL);
		StoreCheckoutHelper::Destroy();
		GriefUiController *ctrl = s_uiController;
		ctrl->activeWidget = NULL;
		ctrl->plugin->PageCloseAll();
		delete s_uiController;
		s_uiController = NULL;
	}
}

__attribute__((noinline))
void showInitErrorDialog(GriefUiController *ctrl, int errCode)
{
	(void)ctrl;
	GriefDialogCallbackHandler *handler =
		new GriefDialogCallbackHandler(onErrorDialogCloseSend, s_uiController);
	if (handler != NULL && GriefCommonDialog::IsInitialized())
		GriefCommonDialog::GetInstance()->ShowError(handler, 0, errCode);
}

void openInitialPages(GriefUiController *ctrl)
{
	Plugin::PageOpenParam openParam;
	ctrl->plugin->PageOpen(IDParam(s_empty_name, HASH_PAGE_BG), openParam);
	ctrl->plugin->PageOpen(IDParam(s_empty_name, HASH_PAGE_CAUTION), openParam);
}

int openGeneral(const GriefInputGeneral *data, GriefDialogNotifyCallback cb, void *arg)
{
	GriefReportData::Create(cb, arg);
	GriefReportData::GetInstance()->SetGeneral(data);
	if (s_uiController != NULL)
		openInitialPages(s_uiController);
	else
		showInitErrorDialog(NULL, 0);
	return 0;
}

int openGroupMessage(const GriefInputGroupMessage *data, GriefDialogNotifyCallback cb, void *arg)
{
	if (s_uiController == NULL)
		return GRIEF_DLG_ERR_NOT_READY;
	GriefReportData::Create(cb, arg);
	int ret = GriefReportData::GetInstance()->SetGroupMessage(data);
	if (ret != 0)
		showInitErrorDialog(s_uiController, ret);
	else
		openInitialPages(s_uiController);
	return ret;
}

int openInvitation(const GriefInputInvitation *data, GriefDialogNotifyCallback cb, void *arg)
{
	if (s_uiController == NULL)
		return GRIEF_DLG_ERR_NOT_READY;
	GriefReportData::Create(cb, arg);
	int ret = GriefReportData::GetInstance()->SetInvitation(data);
	if (ret != 0)
		showInitErrorDialog(s_uiController, ret);
	else
		openInitialPages(s_uiController);
	return ret;
}

int openGameAlert(const GriefInputGameAlert *data, GriefDialogNotifyCallback cb, void *arg)
{
	if (s_uiController == NULL)
		return GRIEF_DLG_ERR_NOT_READY;
	GriefReportData::Create(cb, arg);
	int ret = GriefReportData::GetInstance()->SetGameAlert(data);
	if (ret != 0)
		showInitErrorDialog(s_uiController, ret);
	else
		openInitialPages(s_uiController);
	return ret;
}

int openActivity(const GriefInputActivity *data, GriefDialogNotifyCallback cb, void *arg)
{
	if (s_uiController == NULL)
		return GRIEF_DLG_ERR_ACTIVITY_NOT_READY;
	GriefReportData::Create(cb, arg);
	int ret = GriefReportData::GetInstance()->SetActivity(data);
	if (ret != 0)
		showInitErrorDialog(s_uiController, ret);
	else
		openInitialPages(s_uiController);
	return ret;
}

const IDParam *getReasonIdParam(int index, int *outCount)
{
	static IDParam s_reasonIds[GRIEF_REASON_COUNT] = {
		IDParam(s_empty_name, 0xE2971D26u),
		IDParam(s_empty_name, 0x5958D05Du),
		IDParam(s_empty_name, 0x4B48FADEu),
		IDParam(s_empty_name, 0x93EE28EEu),
		IDParam(s_empty_name, 0x0BC66AE0u),
		IDParam(s_empty_name, 0x409EC58Du),
		IDParam(s_empty_name, 0x3C10B2CFu),
		IDParam(s_empty_name, 0xE7954BD9u),
		IDParam(s_empty_name, 0x8AA9E346u),
		IDParam(s_empty_name, 0x78063ED0u),
		IDParam(s_empty_name, 0x9DE3773Cu),
		IDParam(s_empty_name, 0x87E6FAC1u),
		IDParam(s_empty_name, 0xAFC0895Eu)
	};
	if (outCount != NULL)
		*outCount = GRIEF_REASON_COUNT;
	return &s_reasonIds[index];
}

void onPageCautionInit(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	(void)userdata;
	ui::Widget *page = (ui::Widget *)self;
	if (s_uiController == NULL || s_uiController->plugin == NULL || page == NULL)
		return;

	s_uiController->activeWidget = page;

	ui::Text *termsLink = FIND_TYPED_CHILD(ui::Text, page, HASH_WIDGET_TERMS_LINK);
	if (termsLink != NULL)
		termsLink->SetMetaAlpha(0.0f);

	ui::RichText *richText = (ui::RichText *)page->FindChild(
		IDParam(s_empty_name, HASH_WIDGET_CAUTION_RICHTEXT), 0);
	if (richText != NULL) {
		richText->SetFocus(NULL);
		richText->ScePafWidget_6A60296B(3, 28.0f);
		richText->m_plain = 1;
		richText->m_line_spacing = 1.3f;
		richText->m_margin_x = 24.0f;
		richText->m_margin_y = 140.0f;
		richText->m_margin_width = 80.0f;

		wstring body1(s_uiController->plugin->GetString(
			IDParam(s_empty_name, HASH_STR_CAUTION_BODY_1)));
		common::String conv1(body1);
		wstring body2(s_uiController->plugin->GetString(
			IDParam(s_empty_name, HASH_STR_CAUTION_BODY_2)));
		common::String conv2(body2);

		string utf8 = conv1.GetString() + "\n\n" + conv2.GetString();
		richText->SetCText(utf8.c_str(), sce_paf_strlen(utf8.c_str()));
		math::v4 zeroMargin(0.0f, 0.0f, 0.0f, 0.0f);
		richText->SetVerticalBarMargin(zeroMargin);
		richText->AddEventListener(0x10000008,
					   new ui::EventCBListener(onCautionRichTextReady, NULL),
					   true);
	}

	ui::Button *nextBtn = FIND_TYPED_CHILD(ui::Button, page, HASH_WIDGET_BTN_NEXT);
	if (nextBtn != NULL) {
		nextBtn->m_focus_in_group = false;
		nextBtn->AddEventListener(0x10000008,
					  new ui::EventCBListener(onNextButtonPressed, NULL),
					  true);
		if (s_uiController->cautionScrolledBottom == true) {
			nextBtn->Enable(false);
		} else {
			CautionScrollObserver *obs =
				new CautionScrollObserver(&s_uiController->cautionScrolledBottom);
			if (obs != NULL && richText != NULL)
				richText->SetOverScroll(obs);
		}
	}

	ui::Button *cancelBtn = FIND_TYPED_CHILD(ui::Button, page, HASH_WIDGET_BTN_CANCEL);
	if (cancelBtn != NULL) {
		cancelBtn->m_focus_in_group = false;
		cancelBtn->AddEventListener(0x10000008,
					    new ui::EventCBListener(onCancelButtonPressed, NULL),
					    true);
		ScePafWidget_21125870(cancelBtn, 32);
	}
}

void onPageInputInit(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	(void)userdata;
	ui::Widget *page = (ui::Widget *)self;
	if (s_uiController == NULL || s_uiController->plugin == NULL || page == NULL)
		return;

	ui::Text *targetText = FIND_TYPED_CHILD(ui::Text, page, HASH_WIDGET_TARGET_ID_TEXT);
	if (targetText != NULL) {
		wstring onlineId;
		GriefReportData::GetInstance()->GetTargetOnlineId(&onlineId);
		targetText->SetString(onlineId);
	}

	ui::Text *attachNotice = FIND_TYPED_CHILD(ui::Text, page, HASH_WIDGET_ATTACH_NOTICE);
	if (attachNotice != NULL) {
		string attachPath;
		GriefReportData::GetInstance()->GetAttachPath(&attachPath);
		if (attachPath.size() != 0)
			attachNotice->Show(0xff, NULL, NULL, 0.0f);
		else
			attachNotice->Hide(0xff, NULL, NULL, 0.0f);
	}

	ui::ImageButton *reasonBtn =
		FIND_TYPED_CHILD(ui::ImageButton, page, HASH_WIDGET_REASON_PICKER);
	if (reasonBtn != NULL) {
		reasonBtn->AddEventListener(0x10000008,
					    new ui::EventCBListener(onReasonPickerPressed, NULL),
					    true);
	}

	ui::Button *cancelBtn = FIND_TYPED_CHILD(ui::Button, page, HASH_WIDGET_INPUT_CANCEL);
	if (cancelBtn != NULL)
		cancelBtn->SetMetaAlpha(0.0f);

	ui::Button *sendBtn = FIND_TYPED_CHILD(ui::Button, page, HASH_WIDGET_INPUT_SEND);
	if (sendBtn != NULL)
		sendBtn->SetMetaAlpha(0.0f);

	page->SetLayouter(new ui::Layouter(onInputPageLayout, NULL));
}

void onPageConfirmBlockInit(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	(void)userdata;
	ui::Widget *page = (ui::Widget *)self;
	if (s_uiController == NULL || s_uiController->plugin == NULL || page == NULL)
		return;

	wstring onlineId;
	GriefReportData::GetInstance()->GetTargetOnlineId(&onlineId);

	ui::Text *msgText = FIND_TYPED_CHILD(ui::Text, page, HASH_WIDGET_CONFIRM_TEXT);
	if (msgText != NULL) {
		msgText->SetString(vshFormatMessage(
			s_uiController->plugin->GetString(IDParam(s_empty_name, HASH_STR_CONFIRM_BLOCK_FMT)),
			onlineId.c_str()));
	}

	ui::Button *closeBtn = FIND_TYPED_CHILD(ui::Button, page, HASH_WIDGET_BTN_CLOSE);
	if (closeBtn != NULL) {
		closeBtn->AddEventListener(0x10000008,
					   new ui::EventCBListener(onCloseButtonPressed, NULL),
					   true);
	}

	ui::Button *blockBtn = FIND_TYPED_CHILD(ui::Button, page, HASH_WIDGET_BTN_BLOCK);
	if (blockBtn != NULL) {
		blockBtn->AddEventListener(0x10000008,
					   new ui::EventCBListener(onBlockButtonPressed, NULL),
					   true);
	}
}

void onPageSendSuccessInit(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	(void)userdata;
	ui::Widget *page = (ui::Widget *)self;
	if (s_uiController == NULL || s_uiController->plugin == NULL || page == NULL)
		return;

	ui::Text *msgText = FIND_TYPED_CHILD(ui::Text, page, HASH_WIDGET_CONFIRM_TEXT);
	if (msgText != NULL) {
		msgText->SetString(wstring(s_uiController->plugin->GetString(
			IDParam(s_empty_name, HASH_STR_SEND_SUCCESS))));
	}

	ui::Button *okBtn = FIND_TYPED_CHILD(ui::Button, page, HASH_WIDGET_BTN_BLOCK);
	if (okBtn != NULL) {
		okBtn->AddEventListener(0x10000008,
					new ui::EventCBListener(onCloseButtonPressed, NULL),
					true);
	}

	ui::Button *hiddenBtn = FIND_TYPED_CHILD(ui::Button, page, HASH_WIDGET_BTN_CLOSE);
	if (hiddenBtn != NULL)
		hiddenBtn->Hide(0xff, NULL, NULL, 0.0f);
}

void onErrorDialogCloseSend(SceInt32 value, SceInt32 button, void *arg)
{
	(void)value;
	(void)arg;
	if (GriefCommonDialog::IsInitialized()) {
		GriefCommonDialog::GetInstance()->Close();
		GriefReportData::GetInstance()->Notify(GRIEF_NOTIFY_ERROR_SEND, button);
	}
}

void onErrorDialogCloseBlock(SceInt32 value, SceInt32 button, void *arg)
{
	(void)value;
	(void)arg;
	if (GriefCommonDialog::IsInitialized()) {
		GriefCommonDialog::GetInstance()->Close();
		GriefReportData::GetInstance()->Notify(GRIEF_NOTIFY_ERROR_BLOCK, button);
	}
}

void onCancelButtonPressed(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	if (s_uiController != NULL)
		GriefReportData::GetInstance()->Notify(GRIEF_NOTIFY_CANCEL, 0);
}

void onNextButtonPressed(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	if (s_uiController == NULL || s_uiController->plugin == NULL)
		return;

	StoreCheckoutHelper::Destroy();
	s_uiController->activeWidget = NULL;

	s_uiController->plugin->PageClose(IDParam(s_empty_name, HASH_PAGE_CAUTION),
					  Plugin::PageCloseParam());
	Plugin::PageOpenParam openParam;
	s_uiController->plugin->PageOpen(IDParam(s_empty_name, HASH_PAGE_INPUT), openParam);
}

void onTermsLinkPressed(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	(void)userdata;
	ui::Widget *link = (ui::Widget *)self;
	if (link == NULL)
		return;
	if (StoreCheckoutHelper::GetInstance()->IsLoaded() == true)
		return;

	link->m_event_enable &= ~0x40u;
	Framework::Instance()->PlayCommonSE(1, 1.0f, false);
	StoreCheckoutHelper::GetInstance()->OpenTermsPage(onTermsUnloaded);
}

void onReasonPickerPressed(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	if (s_uiController == NULL || s_uiController->plugin == NULL)
		return;

	PopupListViewConfig cfg;
	cfg.topLimit = 240.0f;
	cfg.bottomLimit = -240.0f;
	cfg.plugin = s_uiController->plugin;
	PopupListViewSetSelectCallback(&cfg, onReasonSelected, NULL);
	cfg.titleText = s_uiController->plugin->GetString(
		IDParam(s_empty_name, HASH_STR_REASON_TITLE));

	vector<wstring> reasonTexts;
	int reasonCount = 0;
	getReasonIdParam(0, &reasonCount);
	for (int i = 0; i < reasonCount; ++i) {
		wstring label(s_uiController->plugin->GetString(*getReasonIdParam(i, NULL)));
		reasonTexts.push_back(label);
	}
	cfg.legacyLabels = reasonTexts;
	cfg.position = math::v4(0.0f, 0.0f, 0.0f, 0.0f);
	cfg.style = 0;
	cfg.leftPad = 32.0f;
	cfg.rightPad = 32.0f;
	cfg.wrapText = true;
	cfg.minSize = math::v4(760.0f, 440.0f, 0.0f, 0.0f);
	cfg.maxSize = math::v4(760.0f, 440.0f, 0.0f, 0.0f);
	cfg.titleMinFontSize = 24.0f;
	cfg.itemMinFontSize = 24.0f;

	PopupListViewOpen(cfg, 0, 0);
}

void onSendButtonPressed(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	if (s_uiController != NULL && s_uiController->plugin != NULL)
		GriefSendReportMgr::GetInstance()->Start(onSendReportDone, NULL);
}

void onReasonSelected(int32_t index, const PopupListItemData *item, void *userContext)
{
	(void)item;
	(void)userContext;
	if (s_uiController == NULL || s_uiController->plugin == NULL)
		return;

	wstring label;
	int reasonCount = 0;
	getReasonIdParam(0, &reasonCount);
	if (index >= 0 && index < reasonCount) {
		label = s_uiController->plugin->GetString(*getReasonIdParam(index, NULL));
		GriefReportData::GetInstance()->SetReason(index);
	} else {
		label = s_uiController->plugin->GetString(
			IDParam(s_empty_name, HASH_STR_REASON_SELECT_DEFAULT));
	}

	ui::Widget *page = s_uiController->plugin->PageRoot(
		IDParam(s_empty_name, HASH_PAGE_INPUT));
	if (page == NULL)
		return;

	ui::Text *reasonLabel = FIND_TYPED_CHILD(ui::Text, page, HASH_WIDGET_REASON_LABEL);
	if (reasonLabel != NULL)
		reasonLabel->SetString(label);

	ui::Button *sendBtn = (ui::Button *)page->FindChild(
		IDParam(s_empty_name, HASH_WIDGET_INPUT_SEND), 0);
	if (sendBtn != NULL) {
		if (index >= 0 && index < reasonCount)
			sendBtn->Enable(false);
		else
			sendBtn->Disable(false);
	}
}

void onSendReportDone(int result, int errCode, void *arg)
{
	(void)arg;
	if (s_uiController == NULL || s_uiController->plugin == NULL)
		return;

	if (result == 1) {
		GriefReportData::GetInstance()->Notify(GRIEF_NOTIFY_ERROR_SEND, errCode);
	} else if (result == 0) {
		SceNpId targetNpId;
		sce_paf_memset(&targetNpId, 0, sizeof(targetNpId));
		GriefReportData::GetInstance()->GetTargetNpId(&targetNpId);
		GriefBlockedCheckMgr::GetInstance()->Start(&targetNpId, onBlockedCheckDone,
							   s_uiController);
	}
}

void onCloseButtonPressed(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	if (s_uiController != NULL)
		GriefReportData::GetInstance()->Notify(GRIEF_NOTIFY_CANCEL, 0);
}

void onBlockButtonPressed(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	SceNpId targetNpId;
	sce_paf_memset(&targetNpId, 0, sizeof(targetNpId));
	GriefReportData::GetInstance()->GetTargetNpId(&targetNpId);
	GriefFriendCheckMgr::GetInstance()->Start(&targetNpId, onFriendCheckDone, s_uiController);
}

void onAddBlockDone(int result, int errCode, void *arg)
{
	(void)result;
	(void)errCode;
	(void)arg;
	GriefReportData::GetInstance()->Notify(GRIEF_NOTIFY_COMPLETE, 0);
}

void onCautionRichTextReady(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	(void)userdata;
	ui::RichText *richText = (ui::RichText *)self;
	if (richText == NULL)
		return;

	float contentHeight = richText->m_content_height;
	ui::Text *termsLink = FIND_TYPED_CHILD(ui::Text, richText, HASH_WIDGET_TERMS_LINK);
	if (termsLink == NULL)
		return;

	math::v4 pos = termsLink->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	math::v4 newPos(pos.extract_x(), 80.0f - contentHeight, pos.extract_z(), 0.0f);
	termsLink->SetPos(newPos);

	uint32_t len = 0;
	termsLink->GetLength(len);
	ScePafWidget_4D5F35D5(termsLink, 0, len);

	{
		graph::TextStyle style;
		termsLink->GetStyle(0, style);
		math::v4 color(1.0f, 1.0f, 1.0f, 0.7f);
		style.SetStyleAttribute((graph::TextStyleAttribute)2, color);
		ScePafWidget_B2A7DF66(termsLink, 1, style);
		color = math::v4(1.0f, 1.0f, 1.0f, 1.0f);
		style.SetStyleAttribute((graph::TextStyleAttribute)2, color);
		ScePafWidget_B2A7DF66(termsLink, 2, style);
	}

	termsLink->m_sound_mask |= 1;
	termsLink->AddEventListener(0x10000003,
				    new ui::EventCBListener(onTermsLinkPressed, NULL), true);
	termsLink->SetMetaAlpha(1.0f);
}

void onTermsUnloaded(const char *name)
{
	(void)name;
	if (s_uiController == NULL || s_uiController->activeWidget == NULL)
		return;

	ui::Text *termsLink =
		FIND_TYPED_CHILD(ui::Text, s_uiController->activeWidget, HASH_WIDGET_TERMS_LINK);
	if (termsLink != NULL)
		termsLink->m_event_enable |= 0x40u;
}

int32_t onInputPageLayout(ui::Layouter *layouter, ui::Widget *widget, void *, void *, void *)
{
	math::v4 sendSize(0.0f, 0.0f, 0.0f, 0.0f);
	math::v4 cancelSize(0.0f, 0.0f, 0.0f, 0.0f);

	if (widget == NULL || layouter == NULL || !layouter->IsDirty(0xFF))
		return 0;

	if (widget->m_prepare_count != 0) {
		layouter->SetDirty(1);
		widget->SetLayouter(new ui::Layouter(onInputPageLayout, NULL));
		return 0;
	}

	ui::Button *sendBtn = FIND_TYPED_CHILD(ui::Button, widget, HASH_WIDGET_INPUT_SEND);
	if (sendBtn == NULL)
		return 0;

	sendBtn->SetMetaAlpha(1.0f);
	sendBtn->AddEventListener(0x10000008,
				  new ui::EventCBListener(onSendButtonPressed, NULL), true);

	ui::Button *cancelBtn = FIND_TYPED_CHILD(ui::Button, widget, HASH_WIDGET_INPUT_CANCEL);
	if (cancelBtn == NULL)
		return 0;

	cancelBtn->SetMetaAlpha(1.0f);
	cancelBtn->AddEventListener(0x10000008,
				    new ui::EventCBListener(onCancelButtonPressed, NULL), true);
	ScePafWidget_21125870(cancelBtn, 32);

	sendSize = *sendBtn->GetSize(0);
	cancelSize = *cancelBtn->GetSize(0);
	if (sendSize.extract_x() > cancelSize.extract_x()) {
		cancelBtn->SetAdjust(0, cancelBtn->m_adjust_y, cancelBtn->m_adjust_z);
		cancelBtn->SetSize(sendSize);
	}
	if (cancelSize.extract_x() > sendSize.extract_x()) {
		sendBtn->SetAdjust(0, sendBtn->m_adjust_y, sendBtn->m_adjust_z);
		sendBtn->SetSize(cancelSize);
	}
	return 0;
}

void onSignedOut(SceNpServiceState state, void *userdata)
{
	(void)state;
	(void)userdata;
	GriefCommonDialog::GetInstance()->ShowMessage(
		IDParam(s_empty_name, HASH_STR_SIGNED_OUT), &SceCommonGuiDialog_AF75CA6D,
		onErrorDialogCloseSend, NULL);
}

void pollNpCallback(void *arg)
{
	(void)arg;
	sceNpCheckCallback();
}

void onBlockConfirmDialogButton(SceInt32 value, SceInt32 button, void *arg)
{
	(void)value;
	(void)arg;
	if (!GriefCommonDialog::IsInitialized())
		return;

	if (s_uiController->blockConfirmDialogId > 0)
		SceCommonGuiDialog_BC311DC0(s_uiController->blockConfirmDialogId);

	switch (button) {
	case 2:
	case 4: {
		SceNpId targetNpId;
		sce_paf_memset(&targetNpId, 0, sizeof(targetNpId));
		GriefReportData::GetInstance()->GetTargetNpId(&targetNpId);
		GriefAvatarMgr::GetInstance()->Cancel();
		if (GriefBlocklistMgr::GetInstance() != NULL) {
			GriefBlocklistMgr::GetInstance()->Start(&targetNpId, onAddBlockDone, NULL);
		}
		break;
	}
	case 3:
	case 5:
		GriefReportData::GetInstance()->Notify(GRIEF_NOTIFY_ERROR_BLOCK, 0);
		break;
	default:
		GriefReportData::GetInstance()->Notify(GRIEF_NOTIFY_ERROR_BLOCK, 0);
		break;
	}
}

void setupBlockConfirmHeader(GriefUiController *ctrl, ui::Widget *headerWidget)
{
	if (headerWidget == NULL)
		return;

	ctrl->activeWidget = headerWidget;
	SceNpId targetNpId;
	sce_paf_memset(&targetNpId, 0, sizeof(targetNpId));
	GriefReportData::GetInstance()->GetTargetNpId(&targetNpId);
	GriefAvatarMgr::GetInstance()->Start(&targetNpId, onAvatarLoaded, ctrl);

	ui::Widget *idWidget = headerWidget->FindChild(
		IDParam(s_empty_name, HASH_WIDGET_BLOCK_ONLINE_ID), 0);
	if (idWidget != NULL && idWidget->IsInherit(ui::Text::TypeName())) {
		wstring onlineId;
		GriefReportData::GetInstance()->GetTargetOnlineId(&onlineId);
		((ui::Text *)idWidget)->SetString(onlineId);
	}
}

void showBlockConfirmDialog(GriefUiController *ctrl, bool isFriend)
{
	wstring msg;
	if (isFriend == true) {
		msg = ctrl->plugin->GetString(
			IDParam(s_empty_name, HASH_STR_BLOCK_FRIEND_CONFIRM));
	} else {
		msg = ctrl->plugin->GetString(
			IDParam(s_empty_name, HASH_STR_BLOCK_USER_CONFIRM));
	}

	int dialogId = SceCommonGuiDialog_6CE14F66(ctrl->plugin, wstring(), msg,
						   &SceCommonGuiDialog_6CD802FC,
						   onBlockConfirmDialogButton, ctrl);
	ctrl->blockConfirmDialogId = dialogId;

	int ret = SceCommonGuiDialog_061DD12B(dialogId, 6,
					      new CommonGuiDialogTemplateFactory(
						      ctrl->plugin,
						      IDParam(s_empty_name, HASH_TMPL_BLOCK_USER_INFO)));
	if (ret == 0) {
		ui::Widget *header = SceCommonGuiDialog_8947FC23(ctrl->blockConfirmDialogId, 4);
		setupBlockConfirmHeader(ctrl, header);
	}
}

void onAvatarLoaded(int result, intrusive_ptr<graph::Surface> surface, void *arg)
{
	(void)arg;
	if (s_uiController == NULL || s_uiController->activeWidget == NULL || result < 0 ||
	    surface.get() == NULL) {
		return;
	}

	ui::Widget *avatarWidget = s_uiController->activeWidget->FindChild(
		IDParam(s_empty_name, HASH_WIDGET_BLOCK_AVATAR), 0);
	if (avatarWidget != NULL && avatarWidget->IsInherit(ui::Plane::TypeName())) {
		avatarWidget->SetTexture(surface);
		avatarWidget->SetMetaAlpha(1.0f);
	}
}

void onFriendCheckDone(int result, bool isFriend, void *arg)
{
	(void)arg;
	if (s_uiController == NULL)
		return;

	if (result >= 0) {
		showBlockConfirmDialog(s_uiController, isFriend);
	} else {
		GriefDialogCallbackHandler *handler =
			new GriefDialogCallbackHandler(onErrorDialogCloseBlock, s_uiController);
		if (handler != NULL) {
			if (GriefCommonDialog::IsInitialized())
				GriefCommonDialog::GetInstance()->ShowError(handler, 0, result);
		} else {
			GriefReportData::GetInstance()->Notify(GRIEF_NOTIFY_ERROR_BLOCK, result);
		}
	}
}

void onBlockedCheckDone(int result, bool isBlocked, void *arg)
{
	(void)arg;
	if (result < 0) {
		GriefDialogCallbackHandler *handler =
			new GriefDialogCallbackHandler(onErrorDialogCloseBlock, s_uiController);
		if (handler != NULL) {
			if (GriefCommonDialog::IsInitialized())
				GriefCommonDialog::GetInstance()->ShowError(handler, 0, result);
		} else {
			GriefReportData::GetInstance()->Notify(GRIEF_NOTIFY_ERROR_BLOCK, result);
		}
	} else {
		s_uiController->plugin->PageClose(IDParam(s_empty_name, HASH_PAGE_INPUT),
						  Plugin::PageCloseParam());
		Plugin::PageOpenParam openParam;
		if (isBlocked == true) {
			s_uiController->plugin->PageOpen(
				IDParam(s_empty_name, HASH_PAGE_SEND_SUCCESS), openParam);
		} else {
			s_uiController->plugin->PageOpen(
				IDParam(s_empty_name, HASH_PAGE_CONFIRM_BLOCK), openParam);
		}
	}
}

} /* namespace */

void griefPluginOnSetParam(Plugin::InitParam2 *param)
{
	(void)param;
}

void griefPluginOnInit(Plugin *plugin)
{
	static InitEventFunctionEntry s_initEvents[] = {
		{ IDParam(s_empty_name, HASH_PAGE_CAUTION), onPageCautionInit },
		{ IDParam(s_empty_name, HASH_PAGE_INPUT), onPageInputInit },
		{ IDParam(s_empty_name, HASH_PAGE_CONFIRM_BLOCK), onPageConfirmBlockInit },
		{ IDParam(s_empty_name, HASH_PAGE_SEND_SUCCESS), onPageSendSuccessInit },
		{ IDParam(s_empty_name, 0), NULL }
	};

	plugin->SetInitEventHandler(s_initEvents);
	plugin->SetInterface(1, &s_pluginInterface);
	if (griefNpEnvInit() >= 0)
		createJobQueue();
}

void griefPluginOnStart(Plugin *plugin)
{
	GriefCommonDialog::Create(plugin);
	createUiController(plugin);
	GriefSendReportMgr::Create(plugin, s_jobQueueHolder->queue);
	GriefBlocklistMgr::Create(plugin, s_jobQueueHolder->queue);
	GriefFriendCheckMgr::Create(plugin, s_jobQueueHolder->queue);
	GriefAvatarMgr::Create(plugin, s_jobQueueHolder->queue);
	GriefBlockedCheckMgr::Create(plugin, s_jobQueueHolder->queue);
}

void griefPluginOnStop(Plugin *plugin)
{
	(void)plugin;
	if (GriefBlockedCheckMgr::GetInstance() != NULL)
		GriefBlockedCheckMgr::GetInstance()->Cancel();
	if (GriefAvatarMgr::GetInstance() != NULL)
		GriefAvatarMgr::GetInstance()->Cancel();
	if (GriefFriendCheckMgr::GetInstance() != NULL)
		GriefFriendCheckMgr::GetInstance()->Cancel();
	if (GriefBlocklistMgr::GetInstance() != NULL)
		GriefBlocklistMgr::GetInstance()->Cancel();
	if (GriefSendReportMgr::GetInstance() != NULL)
		GriefSendReportMgr::GetInstance()->Cancel();
	destroyUiController();
	GriefCommonDialog::Destroy();
}

void griefPluginOnExit(Plugin *plugin)
{
	(void)plugin;
	destroyJobQueue();
	GriefBlockedCheckMgr::Destroy();
	GriefAvatarMgr::Destroy();
	GriefFriendCheckMgr::Destroy();
	GriefBlocklistMgr::Destroy();
	GriefSendReportMgr::Destroy();
	GriefReportData::Destroy();
	griefNpEnvTerm();
}
