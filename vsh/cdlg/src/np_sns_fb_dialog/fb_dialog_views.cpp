/*
 * SceNpSnsFacebookDialogPlugin: all 13 FbViewBase subclasses and their UI/CommonGuiDialog handlers.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/new>
#include <std/string>
#include <std/string.h>
#include <std/vector>
#include <math/using_vectormath/v4.h>
#include <common/encoded_string.h>
#include <common/string_util.h>
#include <graphics/drawobj/plane_obj.h>
#include <plugin.h>
#include <versatileparam/idparam.h>
#include <widget/core/widget.h>
#include <widget/w_scene.h>
#include <widget/w_button_base.h>
#include <widget/w_text.h>
#include <widget/w_text_box.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "../msg_dialog/msg_dialog_util.h"
#include "fb_dialog_plugin.h"
#include "fb_dialog_job.h"
#include "fb_dialog_view_mgr.h"
#include "fb_dialog_controller.h"
#include "fb_dialog_input_base.h"
#include "fb_dialog_views.h"

using namespace paf;
using namespace paf::ui;

static const char s_empty[] = "";

/* Helper to read UTF-16 resource string by hash ID */
static const wchar_t *GetPluginText(Plugin *plugin, uint32_t hash)
{
	IDParam id(s_empty, hash);

	return FbGetPluginString(plugin, id);
}

/* Helper to read input textboxes and submit email/password to the controller */
static inline void SubmitFbInputView(FbInputBaseView *view, bool isLogin)
{
	wstring emailStr;
	wstring passStr;
	Widget *page = isLogin ? view->m_plugin->PageRoot(view->m_id)
			       : view->m_plugin->PageRoot(view->ActivePageId());

	if (page != NULL) {
		TextBox *emailBox = (TextBox *)page->FindChild(view->m_emailBoxId, 0);

		if (emailBox != NULL) {
			emailBox->GetString(emailStr);
			TextBox *passBox = (TextBox *)page->FindChild(view->m_passBoxId, 0);

			if (passBox != NULL) {
				passBox->GetString(passStr);
				common::EncodedString enc;

				ScePafMisc_DCBA2BD4(&enc, emailStr.c_str(),
						    common::EncodedString::Encoding_Utf16);
				sce_paf_strncpy(view->m_accountBuf.email,
						ScePafMisc_A7C6AF5C(&enc), 0x13F);
				ScePafMisc_B45A7521(&enc);

				ScePafMisc_DCBA2BD4(&enc, passStr.c_str(),
						    common::EncodedString::Encoding_Utf16);
				sce_paf_strncpy(view->m_passwordBuf, ScePafMisc_A7C6AF5C(&enc),
						0xFF);
				ScePafMisc_B45A7521(&enc);

				if (isLogin)
					view->m_owner->OnLoginSubmit(&view->m_accountBuf,
								     view->m_passwordBuf);
				else
					view->m_owner->OnInputSubmit(&view->m_accountBuf,
								     view->m_passwordBuf);
				return;
			}
		}
	}
	if (isLogin)
		view->m_owner->OnLoginSubmit(NULL, NULL);
	else
		view->m_owner->OnInputSubmit(NULL, NULL);
}

/* Helper to set a Text widget's string by hash ID */
static void SetTextById(Widget *root, uint32_t hash, const wstring &text)
{
	IDParam id(s_empty, hash);
	Text *w = (Text *)root->FindChild(id, 0);

	if (w != NULL)
		w->SetString(text);
}

/* =========================================================================
 * 1. FbBgView (0x9573096E)
 * ========================================================================= */
FbBgView::FbBgView(FbEventBus *bus, Plugin *plugin)
	: FbViewBase(bus, plugin), m_hasColor(false), m_color(0.0f, 0.0f, 0.0f, 0.0f)
{
	m_id.SetIDHash(FB_VIEW_BG_ID);
}

FbBgView::~FbBgView()
{
}

int FbBgView::Open()
{
	if (m_open != 0)
		return 0;
	Plugin::PageOpenParam opt;
	Widget *page = m_plugin->PageOpen(m_id, opt);

	if (page == NULL)
		return FB_DIALOG_ERROR_INVALID_STATE;
	m_open = 1;
	if (m_hasColor) {
		IDParam bgId(s_empty, 0x9FA39B7D);
		Widget *bg = page->FindChild(bgId, 0);

		if (bg != NULL) {
			graph::DrawObj *obj = bg->GetDrawObj(0);

			if (obj != NULL && obj->IsInherit(graph::PlaneObj::DrawObjType())) {
				((graph::PlaneObj *)obj)->SetColor(m_color);
				if (m_color.extract_w() > 0.95f)
					ScePafWidget_0253DC9C(bg, true);
			}
		}
	}
	return 0;
}

int FbBgView::Resume()
{
	return 0;
}

int FbBgView::Close()
{
	if (m_open != 0) {
		Plugin::PageCloseParam opt;

		m_plugin->PageClose(m_id, opt);
	}
	m_open = 0;
	return 0;
}

int FbBgView::SetBgColor(const math::v4 &color)
{
	m_hasColor = true;
	m_color = color;
	return 0;
}

int FbBgView::OnBgAction()
{
	return (m_hasColor && m_color.extract_w() < 0.01f) ? 1 : 0;
}

/* =========================================================================
 * 2. FbLoginView + FbInputShortView + FbInputLongView
 * ========================================================================= */
FbLoginView::FbLoginView(FbEventBus *bus, Plugin *plugin) : FbInputBaseView(bus, plugin)
{
	m_id.SetIDHash(FB_VIEW_LOGIN_ID);
	m_emailBoxId.SetIDHash(0x6878AA17U);
	m_passBoxId.SetIDHash(0x9559E539U);
	m_okBtnId.SetIDHash(0x76AA7E61U);
	m_cancelBtnId.SetIDHash(0x51FAB72CU);
	sce_paf_memset(m_titleName, 0, sizeof(m_titleName));
}

FbLoginView::~FbLoginView()
{
}

int FbLoginView::Open()
{
	if (m_open != 0)
		return 0;
	m_useAltPage = 0;
	Plugin::PageOpenParam opt;
	Widget *page = m_plugin->PageOpen(m_id, opt);

	if (page == NULL)
		return FB_DIALOG_ERROR_INVALID_STATE;
	m_plugin->PageActivate(m_id);

	string titleUtf8(m_titleName);

	FbFormatSingleLine(titleUtf8, true);
	wstring titleUtf16;

	common::Utf8ToUtf16(titleUtf8, &titleUtf16, 0);
	wstring msg = MsgDialogFormat(GetPluginText(m_plugin, 0xBC990EBE), titleUtf16.c_str());

	SetTextById(page, 0xCEBB6EF6, msg);

	int ret = SetupButtons();

	if (ret < 0)
		return ret;
	ret = SetupTextBoxes();
	if (ret < 0)
		return ret;
	m_open = 1;
	return Resume();
}

int FbLoginView::Resume()
{
	if (m_open == 0)
		return FB_DIALOG_ERROR_INVALID_STATE;
	m_plugin->PageActivate(m_id);
	if (m_accountParam != NULL) {
		int ret = PopulateEmail();

		if (ret < 0)
			return ret;
	}
	int ret = ClearPassword();

	UpdateOkButton();
	return ret;
}

void FbLoginView::SetTitleName(const void *ptr)
{
	if (ptr != NULL)
		sce_paf_strncpy(m_titleName, (const char *)ptr, sizeof(m_titleName) - 1);
}

void FbLoginView::OnCancelButton()
{
	m_owner->OnLoginCancel();
}

void FbLoginView::OnOkButton()
{
	SubmitFbInputView(this, true);
}

FbInputShortView::FbInputShortView(FbEventBus *bus, Plugin *plugin) : FbInputBaseView(bus, plugin)
{
	m_id.SetIDHash(FB_VIEW_INPUT_SHORT_ID);
	m_emailBoxId.SetIDHash(0x6878AA17U);
	m_passBoxId.SetIDHash(0x9559E539U);
	m_okBtnId.SetIDHash(0xBA8CB0E3U);
	m_cancelBtnId.SetIDHash(0x4D84C611U);
}

FbInputShortView::~FbInputShortView()
{
}

void FbInputShortView::OnCancelButton()
{
	m_owner->OnInputCancel();
}

void FbInputShortView::OnOkButton()
{
	SubmitFbInputView(this, false);
}

FbInputLongView::FbInputLongView(FbEventBus *bus, Plugin *plugin) : FbInputBaseView(bus, plugin)
{
	m_id.SetIDHash(FB_VIEW_INPUT_LONG_ID);
	m_emailBoxId.SetIDHash(0x6878AA17U);
	m_passBoxId.SetIDHash(0x9559E539U);
	m_okBtnId.SetIDHash(0xBA8CB0E3U);
	m_cancelBtnId.SetIDHash(0x4D84C611U);
}

FbInputLongView::~FbInputLongView()
{
}

void FbInputLongView::OnCancelButton()
{
	m_owner->OnInputCancel();
}

void FbInputLongView::OnOkButton()
{
	SubmitFbInputView(this, false);
}

/* =========================================================================
 * 3. FbPermissionView (0xA071924B)
 * ========================================================================= */
FbPermissionView::FbPermissionView(FbEventBus *bus, Plugin *plugin)
	: FbViewBase(bus, plugin), m_permList(NULL)
{
	m_id.SetIDHash(FB_VIEW_PERMISSION_ID);
	sce_paf_memset(m_titleName, 0, sizeof(m_titleName));
}

FbPermissionView::~FbPermissionView()
{
}

int FbPermissionView::Open()
{
	if (m_open != 0)
		return 0;
	if (m_permList == NULL || m_permList->size() == 0)
		return FB_DIALOG_ERROR_INVALID_STATE;

	Plugin::PageOpenParam opt;
	Widget *page = m_plugin->PageOpen(m_id, opt);

	if (page == NULL)
		return FB_DIALOG_ERROR_INVALID_STATE;

	string titleUtf8(m_titleName);

	FbFormatSingleLine(titleUtf8, true);
	wstring titleUtf16;

	common::Utf8ToUtf16(titleUtf8, &titleUtf16, 0);
	wstring header = MsgDialogFormat(GetPluginText(m_plugin, 0x1979F4A8), titleUtf16.c_str());

	SetTextById(page, 0x8B48AEA8, header);

	IDParam listId(s_empty, 0x45A7A80E);
	Widget *list = page->FindChild(listId, 0);

	if (list == NULL)
		return FB_DIALOG_ERROR_INVALID_STATE;

	for (size_t i = 0; i < m_permList->size(); ++i) {
		IDParam tmplId(s_empty, 0x784F2709);
		Plugin::TemplateOpenParam tmplOpt;

		m_plugin->TemplateOpen(list, tmplId, tmplOpt);
	}

	for (size_t i = 0; i < m_permList->size(); ++i) {
		Widget *item = list->GetChild(i);

		if (item == NULL)
			return FB_DIALOG_ERROR_INVALID_STATE;

		string nameUtf8((*m_permList)[i].name);
		wstring nameUtf16;

		common::Utf8ToUtf16(nameUtf8, &nameUtf16, 0);
		SetTextById(item, 0x8A8A62F0, nameUtf16);

		if ((*m_permList)[i].desc[0] != '\0') {
			IDParam boxId(s_empty, 0x241D98FA);
			Widget *box = item->FindChild(boxId, 0);
			IDParam descTmplId(s_empty, 0x69BA5A8A);
			Plugin::TemplateOpenParam tmplOpt;

			m_plugin->TemplateOpen(box, descTmplId, tmplOpt);

			string dashUtf8("  - ");
			wstring dashUtf16;

			common::Utf8ToUtf16(dashUtf8, &dashUtf16, 0);
			SetTextById(item, 0x9857A9BF, dashUtf16);

			string descUtf8((*m_permList)[i].desc);
			wstring descUtf16;

			common::Utf8ToUtf16(descUtf8, &descUtf16, 0);
			SetTextById(item, 0x3AF0DE0F, descUtf16);
		}
	}

	IDParam cancelId(s_empty, 0xB7073B50);
	Widget *cancelBtn = page->FindChild(cancelId, 0);

	if (cancelBtn == NULL)
		return FB_DIALOG_ERROR_INVALID_STATE;
	cancelBtn->AddEventListener(0x10000008, new EventCBListener(CancelCb, this), false);
	cancelBtn->m_event_enable |= 0x10;
	ScePafWidget_21125870(cancelBtn, 32);

	IDParam acceptId(s_empty, 0xEFAE17FE);
	Widget *acceptBtn = page->FindChild(acceptId, 0);

	if (acceptBtn == NULL)
		return FB_DIALOG_ERROR_INVALID_STATE;
	acceptBtn->AddEventListener(0x10000008, new EventCBListener(AcceptCb, this), false);

	m_plugin->PageActivate(m_id);
	m_open = 1;
	return 0;
}

int FbPermissionView::Resume()
{
	if (m_open == 0)
		return FB_DIALOG_ERROR_INVALID_STATE;
	m_plugin->PageActivate(m_id);
	return 0;
}

int FbPermissionView::Close()
{
	if (m_open != 0) {
		Plugin::PageCloseParam opt;

		m_plugin->PageClose(m_id, opt);
	}
	m_open = 0;
	return 0;
}

void FbPermissionView::SetPermissionList(const void *ptr)
{
	m_permList = (const vector<FbPermissionDesc> *)ptr;
}

void FbPermissionView::SetTitleName(const void *ptr)
{
	if (ptr != NULL)
		sce_paf_strncpy(m_titleName, (const char *)ptr, sizeof(m_titleName) - 1);
}

void FbPermissionView::CancelCb(int32_t ev, Handler *self, Event *e, void *ud)
{
	(void)ev;
	(void)self;
	(void)e;
	((FbPermissionView *)ud)->m_owner->OnPermissionCancel();
}

void FbPermissionView::AcceptCb(int32_t ev, Handler *self, Event *e, void *ud)
{
	(void)ev;
	(void)self;
	(void)e;
	((FbPermissionView *)ud)->m_owner->OnPermissionAccept();
}

/* =========================================================================
 * 4. FbConfirmBindView (0x0B8775D3)
 * ========================================================================= */
FbConfirmBindView::FbConfirmBindView(FbEventBus *bus, Plugin *plugin) : FbViewBase(bus, plugin)
{
	m_id.SetIDHash(FB_VIEW_CONFIRM_BIND_ID);
	sce_paf_memset(m_titleName, 0, sizeof(m_titleName));
}

FbConfirmBindView::~FbConfirmBindView()
{
}

int FbConfirmBindView::Open()
{
	if (m_open != 0)
		return 0;
	Plugin::PageOpenParam opt;
	Widget *page = m_plugin->PageOpen(m_id, opt);

	if (page == NULL)
		return FB_DIALOG_ERROR_INVALID_STATE;
	m_plugin->PageActivate(m_id);

	string titleUtf8(m_titleName);

	FbFormatSingleLine(titleUtf8, true);
	wstring titleUtf16;

	common::Utf8ToUtf16(titleUtf8, &titleUtf16, 0);
	wstring msg = MsgDialogFormat(GetPluginText(m_plugin, 0x9256C1F4), titleUtf16.c_str());

	SetTextById(page, 0x33B81069, msg);

	IDParam cancelId(s_empty, 0xBD9FDE6E);
	Widget *cancelBtn = page->FindChild(cancelId, 0);

	if (cancelBtn == NULL)
		return FB_DIALOG_ERROR_INVALID_STATE;
	cancelBtn->AddEventListener(0x10000008, new EventCBListener(CancelCb, this), false);
	cancelBtn->m_event_enable |= 0x10;
	ScePafWidget_21125870(cancelBtn, 32);

	IDParam acceptId(s_empty, 0x874FD9E5);
	Widget *acceptBtn = page->FindChild(acceptId, 0);

	if (acceptBtn == NULL)
		return FB_DIALOG_ERROR_INVALID_STATE;
	acceptBtn->AddEventListener(0x10000008, new EventCBListener(AcceptCb, this), false);

	m_open = 1;
	return 0;
}

int FbConfirmBindView::Resume()
{
	if (m_open == 0)
		return FB_DIALOG_ERROR_INVALID_STATE;
	m_plugin->PageActivate(m_id);
	return 0;
}

int FbConfirmBindView::Close()
{
	if (m_open != 0) {
		Plugin::PageCloseParam opt;

		m_plugin->PageClose(m_id, opt);
	}
	m_open = 0;
	return 0;
}

void FbConfirmBindView::SetTitleName(const void *ptr)
{
	if (ptr != NULL)
		sce_paf_strncpy(m_titleName, (const char *)ptr, sizeof(m_titleName) - 1);
}

void FbConfirmBindView::CancelCb(int32_t ev, Handler *self, Event *e, void *ud)
{
	(void)ev;
	(void)self;
	(void)e;
	((FbConfirmBindView *)ud)->m_owner->OnConfirmBindCancel();
}

void FbConfirmBindView::AcceptCb(int32_t ev, Handler *self, Event *e, void *ud)
{
	(void)ev;
	(void)self;
	(void)e;
	((FbConfirmBindView *)ud)->m_owner->OnConfirmBindAccept();
}

/* =========================================================================
 * 5. FbWaitView (0x337FDF2B)
 * ========================================================================= */
FbWaitView::Handler::Handler(FbWaitView *view) : m_view(view)
{
}

FbWaitView::Handler::~Handler()
{
}

void FbWaitView::Handler::operator()(SceInt32 value, SceInt32 button)
{
	(void)value;
	if (button != 0) {
		if (m_view != NULL) {
			m_view->m_owner->OnWaitCancel();
			m_view->m_canceled = 1;
			m_view->Close();
		}
	} else if (m_view != NULL && m_view->m_open != 0) {
		m_view->m_open = 0;
		m_view->m_closing = 0;
		m_view->m_owner->OnWaitClosed();
	}
}

FbWaitView::FbWaitView(FbEventBus *bus, Plugin *plugin)
	: FbViewBase(bus, plugin), m_dialogId(0), m_canceled(0), m_closing(0)
{
	m_id.SetIDHash(FB_VIEW_WAIT_ID);
}

FbWaitView::~FbWaitView()
{
}

int FbWaitView::Open()
{
	m_canceled = 0;
	m_closing = 0;
	CommonGuiLayoutDialogParam param;

	param.text = GetPluginText(m_plugin, 0x632B6733);
	param.handler = new Handler(this);
	param.notifyClose = true;
	param.layout = SceCommonGuiDialog_F8B2D7E1;

	int ret = SceCommonGuiDialog_CCFCD9A6(&param);

	if (ret >= 0) {
		m_dialogId = ret;
		m_open = 1;
	}
	return ret;
}

int FbWaitView::Resume()
{
	return 0;
}

int FbWaitView::Close()
{
	if (m_open != 0 && m_closing == 0) {
		SceCommonGuiDialog_BC311DC0(m_dialogId);
		m_dialogId = 0;
		m_closing = 1;
	}
	return 0;
}

int FbWaitView::IsOverlay() const
{
	return 1;
}

/* =========================================================================
 * 6..11. CommonGuiMessageDialogParam-based overlay views
 * ========================================================================= */
FbErrorView::Handler::Handler(FbErrorView *view) : m_view(view)
{
}

FbErrorView::Handler::~Handler()
{
}

void FbErrorView::Handler::operator()(SceInt32 value, SceInt32 button)
{
	(void)value;
	if (button == 0 && m_view != NULL && m_view->m_open != 0) {
		m_view->m_open = 0;
		m_view->m_owner->OnErrorClosed(m_view->m_error);
	}
}

FbErrorView::FbErrorView(FbEventBus *bus, Plugin *plugin)
	: FbViewBase(bus, plugin), m_dialogId(0), m_error(0)
{
	m_id.SetIDHash(FB_VIEW_ERROR_ID);
}

FbErrorView::~FbErrorView()
{
}

int FbErrorView::Open()
{
	if (m_open != 0)
		return 0;
	int retryable = FbIsRetryableError(m_error);
	int converted = FbConvertError(m_error);
	CommonGuiMessageDialogParam param;

	param.type = converted;
	param.handler = new Handler(this);
	param.defaultButton = 2;
	param.cancelButton = 2;
	param.notifyClose = true;
	param.option.flags = 14;
	if (retryable != 0)
		param.title.format = GetPluginText(m_plugin, 0xCB616026);

	int ret = SceCommonGuiDialog_20B141F1(&param);

	if (ret >= 0) {
		m_dialogId = ret;
		m_open = 1;
		return 0;
	}
	return ret;
}

int FbErrorView::Resume()
{
	return 0;
}

int FbErrorView::Close()
{
	if (m_open != 0) {
		SceCommonGuiDialog_BC311DC0(m_dialogId);
		m_dialogId = 0;
	}
	return 0;
}

int FbErrorView::IsDismissed() const
{
	return 1;
}

int FbErrorView::IsOverlay() const
{
	return 1;
}

void FbErrorView::SetDialogCode(int value)
{
	m_error = value;
}

FbRetryServerView::Handler::Handler(FbRetryServerView *view) : m_view(view)
{
}

FbRetryServerView::Handler::~Handler()
{
}

void FbRetryServerView::Handler::operator()(SceInt32 value, SceInt32 button)
{
	(void)value;
	if (button == 0 && m_view != NULL && m_view->m_open != 0) {
		m_view->m_open = 0;
		m_view->m_owner->OnErrorClosed(m_view->m_error);
	}
}

FbRetryServerView::FbRetryServerView(FbEventBus *bus, Plugin *plugin)
	: FbViewBase(bus, plugin), m_dialogId(0), m_error(0), m_subCode(0)
{
	m_id.SetIDHash(FB_VIEW_RETRY_SERVER_ID);
}

FbRetryServerView::~FbRetryServerView()
{
}

int FbRetryServerView::Open()
{
	if (m_open != 0)
		return 0;
	CommonGuiMessageDialogParam param;

	param.type = m_error;
	param.messageId = 0x048E6010;
	param.handler = new Handler(this);
	param.defaultButton = 1;
	param.cancelButton = 0;
	param.notifyClose = true;
	param.option.flags = 14;

	int ret = SceCommonGuiDialog_20B141F1(&param);

	if (ret >= 0) {
		m_dialogId = ret;
		m_open = 1;
		return 0;
	}
	return ret;
}

int FbRetryServerView::Resume()
{
	return 0;
}

int FbRetryServerView::Close()
{
	if (m_open != 0) {
		SceCommonGuiDialog_BC311DC0(m_dialogId);
		m_dialogId = 0;
	}
	return 0;
}

int FbRetryServerView::IsDismissed() const
{
	return 1;
}

int FbRetryServerView::IsOverlay() const
{
	return 1;
}

void FbRetryServerView::SetDialogCode(int value)
{
	m_error = value;
}

void FbRetryServerView::SetSubCode(int value)
{
	m_subCode = value;
}

FbFeedConfirmView::Handler::Handler(FbFeedConfirmView *view) : m_view(view)
{
}

FbFeedConfirmView::Handler::~Handler()
{
}

void FbFeedConfirmView::Handler::operator()(SceInt32 value, SceInt32 button)
{
	(void)value;
	if (button == 0 && m_view != NULL && m_view->m_open != 0) {
		m_view->m_open = 0;
		m_view->m_owner->OnRetryAuthClosed(m_view->m_step);
	}
}

FbFeedConfirmView::FbFeedConfirmView(FbEventBus *bus, Plugin *plugin)
	: FbViewBase(bus, plugin), m_dialogId(0), m_error(0), m_step(0)
{
	m_id.SetIDHash(FB_VIEW_FEED_CONFIRM_ID);
}

FbFeedConfirmView::~FbFeedConfirmView()
{
}

int FbFeedConfirmView::Open()
{
	if (m_open != 0)
		return 0;
	CommonGuiMessageDialogParam param;

	param.type = m_error;
	param.title.format = GetPluginText(m_plugin, 0xFAC09E9B);
	param.handler = new Handler(this);
	param.defaultButton = 0;
	param.cancelButton = 0;
	param.notifyClose = true;
	param.option.flags = 14;

	int ret = SceCommonGuiDialog_20B141F1(&param);

	if (ret >= 0) {
		m_dialogId = ret;
		m_open = 1;
		return 0;
	}
	return ret;
}

int FbFeedConfirmView::Resume()
{
	return 0;
}

int FbFeedConfirmView::Close()
{
	if (m_open != 0) {
		SceCommonGuiDialog_BC311DC0(m_dialogId);
		m_dialogId = 0;
	}
	return 0;
}

int FbFeedConfirmView::IsDismissed() const
{
	return 1;
}

int FbFeedConfirmView::IsOverlay() const
{
	return 1;
}

void FbFeedConfirmView::SetDialogCode(int value)
{
	m_error = value;
}

void FbFeedConfirmView::SetSubCode(int value)
{
	m_step = value;
}

FbRetryAuthView::Handler::Handler(FbRetryAuthView *view) : m_view(view)
{
}

FbRetryAuthView::Handler::~Handler()
{
}

void FbRetryAuthView::Handler::operator()(SceInt32 value, SceInt32 button)
{
	(void)value;
	if (button == 0 && m_view != NULL && m_view->m_open != 0) {
		m_view->m_open = 0;
		m_view->m_owner->OnErrorClosed(m_view->m_error);
	}
}

FbRetryAuthView::FbRetryAuthView(FbEventBus *bus, Plugin *plugin)
	: FbViewBase(bus, plugin), m_dialogId(0), m_error(0), m_subCode(0)
{
	m_id.SetIDHash(FB_VIEW_RETRY_AUTH_ID);
}

FbRetryAuthView::~FbRetryAuthView()
{
}

int FbRetryAuthView::Open()
{
	if (m_open != 0)
		return 0;
	CommonGuiMessageDialogParam param;

	param.type = SCE_NP_SNS_FB_ERROR_SERVER;
	param.messageId = 0xC51AA4A4;
	param.handler = new Handler(this);
	param.defaultButton = 1;
	param.cancelButton = 0;
	param.notifyClose = true;
	param.option.flags = 14;

	int ret = SceCommonGuiDialog_20B141F1(&param);

	if (ret >= 0) {
		m_dialogId = ret;
		m_open = 1;
		return 0;
	}
	return ret;
}

int FbRetryAuthView::Resume()
{
	return 0;
}

int FbRetryAuthView::Close()
{
	if (m_open != 0) {
		SceCommonGuiDialog_BC311DC0(m_dialogId);
		m_dialogId = 0;
	}
	return 0;
}

int FbRetryAuthView::IsDismissed() const
{
	return 1;
}

int FbRetryAuthView::IsOverlay() const
{
	return 1;
}

void FbRetryAuthView::SetDialogCode(int value)
{
	m_error = value;
}

void FbRetryAuthView::SetSubCode(int value)
{
	m_subCode = value;
}

FbChatRestrictView::Handler::Handler(FbChatRestrictView *view) : m_view(view)
{
}

FbChatRestrictView::Handler::~Handler()
{
}

void FbChatRestrictView::Handler::operator()(SceInt32 value, SceInt32 button)
{
	(void)value;
	if (button == 0 && m_view != NULL && m_view->m_open != 0) {
		m_view->m_open = 0;
		m_view->m_owner->OnChatRestrictClosed();
	}
}

FbChatRestrictView::FbChatRestrictView(FbEventBus *bus, Plugin *plugin)
	: FbViewBase(bus, plugin), m_dialogId(0), m_error(0)
{
	m_id.SetIDHash(FB_VIEW_CHAT_RESTRICT_ID);
}

FbChatRestrictView::~FbChatRestrictView()
{
}

int FbChatRestrictView::Open()
{
	if (m_open != 0)
		return 0;
	CommonGuiMessageDialogParam param;

	param.type = m_error;
	param.title.format = GetPluginText(m_plugin, 0x5A21866A);
	param.handler = new Handler(this);
	param.defaultButton = 0;
	param.cancelButton = 0;
	param.notifyClose = true;
	param.option.flags = 14;

	int ret = SceCommonGuiDialog_20B141F1(&param);

	if (ret >= 0) {
		m_dialogId = ret;
		m_open = 1;
		return 0;
	}
	return ret;
}

int FbChatRestrictView::Resume()
{
	return 0;
}

int FbChatRestrictView::Close()
{
	if (m_open != 0) {
		SceCommonGuiDialog_BC311DC0(m_dialogId);
		m_dialogId = 0;
	}
	return 0;
}

int FbChatRestrictView::IsDismissed() const
{
	return 1;
}

int FbChatRestrictView::IsOverlay() const
{
	return 1;
}

void FbChatRestrictView::SetDialogCode(int value)
{
	m_error = value;
}

FbNoticeView::Handler::Handler(FbNoticeView *view) : m_view(view)
{
}

FbNoticeView::Handler::~Handler()
{
}

void FbNoticeView::Handler::operator()(SceInt32 value, SceInt32 button)
{
	(void)value;
	if (button != 0) {
		if (m_view != NULL)
			m_view->m_owner->OnNoticeClosed();
	} else if (m_view != NULL && m_view->m_open != 0) {
		m_view->m_open = 0;
		m_view->m_owner->OnErrorClosed(m_view->m_error);
	}
}

FbNoticeView::FbNoticeView(FbEventBus *bus, Plugin *plugin)
	: FbViewBase(bus, plugin), m_dialogId(0), m_error((SceInt32)0x80106101), m_subCode(0)
{
	m_id.SetIDHash(FB_VIEW_NOTICE_ID);
}

FbNoticeView::~FbNoticeView()
{
}

int FbNoticeView::Open()
{
	if (m_open != 0)
		return 0;
	CommonGuiMessageDialogParam param;

	param.type = m_error;
	param.title.format = GetPluginText(m_plugin, 0xB6EC6B9B);
	param.handler = new Handler(this);
	param.defaultButton = 0;
	param.cancelButton = 0;
	param.notifyClose = true;
	param.option.flags = 14;

	int ret = SceCommonGuiDialog_20B141F1(&param);

	if (ret >= 0) {
		m_dialogId = ret;
		m_open = 1;
	}
	return ret;
}

int FbNoticeView::Resume()
{
	return 0;
}

int FbNoticeView::Close()
{
	if (m_open != 0) {
		SceCommonGuiDialog_BC311DC0(m_dialogId);
		m_dialogId = 0;
	}
	return 0;
}

int FbNoticeView::IsDismissed() const
{
	return 1;
}

int FbNoticeView::IsOverlay() const
{
	return 1;
}

void FbNoticeView::SetDialogCode(int value)
{
	m_error = value;
}

void FbNoticeView::SetSubCode(int value)
{
	m_subCode = value;
}
