/*
 * SceFriend (vs0:app/NPXS10006/eboot.bin): dialog managers (error, confirm,
 * NetCheck), error message formatter, and IME text-box controller
 * (0x8100d864..0x8100ea86, 0x810103b8..0x81010660, 0x81013786..0x81013b74).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <common_dialog.h>
#include <netcheck_dialog.h>
#include <kernel/regmgr.h>
#include <std/new>
#include <std/string>
#include <std/string.h>
#include <timer/timer.h>
#include <timer/timerlistener.h>
#include <timer/timerlistenerlist.h>
#include <widget/core/event.h>
#include <widget/core/widget.h>
#include <widget/w_text_box.h>
#include <widget/wutil.h>
#include "../common/include/common_gui_dialog/common_gui_dialog.h"
#include "friend_internal.h"

struct FriendNetCheckInitArg {
	SceUInt16 enabled[2];
	SceUInt16 useAgeRestriction;
	SceUInt16 cleared[2];
	SceUInt8 reserved[122];
};

extern "C" {
SceInt32 SceCommonDialog_243D6A36(SceNetCheckDialogParam *param, FriendNetCheckInitArg *arg);
SceInt32 SceShellUtil_BB54D049(SceInt32 mode, SceInt32 error, SceInt32 option);
CommonGuiDialogParam *SceCommonGuiDialog_696DB9C9(CommonGuiDialogParam *param);
SceInt32 SceCommonGuiDialog_20B141F1(const CommonGuiMessageDialogParam *param);
void SceCommonGuiDialog_BC311DC0(SceInt32 handle);
SceInt32 SceNpCommonPs4_EB1B7375(void *parserCtx, const void *schema,
				 int (*callback)(int, int, int, uint32_t, int, void *, int,
						 void *),
				 void *userData);
}

using namespace paf;

namespace {

enum {
	kRcoStrAlreadyFriend      = 0x09481E25u,
	kRcoStrAlreadyCanceled    = 0xF30D6AE0u,
	kRcoStrOnlineIdNotFound   = 0xA1752B6Eu,
	kRcoStrDeleteSomeFailed   = 0x381D49B7u,
	kRcoStrReenterUsername    = 0x9F2198F8u,
	kRcoStrReenterOnlineId    = 0x61E9A49Cu,
	kRcoStrOnlineIdNoticeLen  = 0xE38ABDC6u,
	kRcoStrOnlineIdNoticeChar = 0xF95C5E43u,
	kRcoStrOnlineIdNoticeHead = 0x780F5C22u,
	kRcoStrServerDisconnect   = 0x5EB9A66Fu,
	kRcoStrSignedOutPsn       = 0xDB2420F4u,
	kRcoPageTplDialogBase     = 0x3A918C2Cu,
	kRcoRootDialogBase        = 0x438C7285u,
	kRcoFocusTplDialog        = 0x588E6FD9u,
	kRcoPartDialogView        = 0xE9C61C2Cu,
	kRcoPartDialogViewBox     = 0x019BC95Du,
	kRcoPartDialogScrollBar   = 0xAF8BDE3Au,
	kRcoPartDialogBtn1        = 0x5049F5E4u,
	kRcoPartDialogBtn2        = 0xBD559A97u,
	kRcoPartDialogBtn3        = 0xBCFBF95Cu,
	kRcoBtnLabelDelete        = 0xD1FDA0F5u,
	kRcoBtnLabelCancel        = 0xEDC14D3Bu,
	kRcoBtnLabelAccept        = 0x3C990E33u,
	kRcoBtnStyleNormal        = 0x20413274u,
	kDialogSoundClose         = 0x08000001u,
	kErrAlreadyFriend         = (int32_t)0x82202902,
	kErrAlreadyCanceled       = (int32_t)0x82202900,
	kErrOnlineIdNotFound      = (int32_t)0x8220200C,
	kErrDeleteSomeFailed      = (int32_t)0x81000003,
	kErrInvalidUsername       = (int32_t)0x81000002,
	kErrInvalidOnlineId       = (int32_t)0x81000001,
	kErrNpWebApiNotSignedIn   = (int32_t)0x80552907,
	kErrDialogBusy            = (int32_t)0x80AF0020,
	kErrDialogExists          = (int32_t)0x80AF0021,
	kErrDialogNoMem           = (int32_t)0x80AF0022
};

class FriendConfirmDialog {
public:
	FriendConfirmDialog() : m_handle(-1), m_powerGuard(), m_progressBar(NULL) {}
	virtual ~FriendConfirmDialog() {}

	void OpenLayout(const FriendConfirmParam &arg, const CommonGuiDialogLayout &layout);
	void OpenReqConfirm(const FriendConfirmParam &arg);
	void Open(uint32_t kind, const FriendConfirmParam &arg);
	void OnButton(SceInt32 button, void *arg);

	SceInt32 m_handle;
	FriendLibPowerTickGuard m_powerGuard;
	ui::Widget *m_progressBar;
};

class FriendErrorDialog {
public:
	FriendErrorDialog() : m_handle(-1) {}
	virtual ~FriendErrorDialog() {}

	void Open(int32_t errorCode);
	void OnButton(SceInt32 button, void *arg);

	SceInt32 m_handle;
};

class FriendNetCheckController {
public:
	FriendNetCheckController() : m_listener(NULL) {}
	virtual ~FriendNetCheckController()
	{
		if (m_listener != NULL) {
			TimerListenerList::s_default_list->Unregister(m_listener);
			delete m_listener;
		}
	}

	void Open();
	void Abort();
	void Poll();

	TimerListener *m_listener;
};

static FriendConfirmDialog *s_activeConfirm = NULL;
static Callback1<int32_t> *s_confirmCallback = NULL;
static FriendErrorDialog *s_activeError = NULL;
static Callback0 *s_errorCallback = NULL;
static Callback1<int32_t> *s_netCheckCallback = NULL;
static inline FriendNetCheckController *&ActiveNetCheck(void)
{
	return *reinterpret_cast<FriendNetCheckController **>(&g_friendActiveNetCheck);
}

/* Member-function CommonGuiDialogHandler adapter (20 bytes) */
template <typename Obj, typename Arg = void *>
class MemberGuiDialogHandler : public CommonGuiDialogHandler {
public:
	typedef void (Obj::*Method)(SceInt32, Arg);

	MemberGuiDialogHandler(Obj *obj, Method method, Arg arg = (Arg)0)
		: m_obj(obj), m_method(method), m_arg(arg)
	{
	}

	virtual ~MemberGuiDialogHandler() {}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)value;
		if (m_obj != NULL && m_method != NULL)
			(m_obj->*m_method)(button, m_arg);
	}

	Obj *m_obj;
	Method m_method;
	Arg m_arg;
};

static void CloseConfirmInternal(int32_t result)
{
	if (s_activeConfirm == NULL)
		return;
	if (s_activeConfirm->m_handle >= 0)
		SceCommonGuiDialog_BC311DC0(s_activeConfirm->m_handle);
	delete s_activeConfirm;
	s_activeConfirm = NULL;
	if (s_confirmCallback != NULL) {
		Callback1<int32_t> *cb = s_confirmCallback;
		s_confirmCallback = NULL;
		if (result != -2)
			cb->Invoke(result);
		delete cb;
	}
}

void FriendConfirmDialog::OpenLayout(const FriendConfirmParam &arg,
				     const CommonGuiDialogLayout &layout)
{
	CommonGuiLayoutDialogParam param;
	Plugin *plg = FriendGetPlugin();
	param.resourcePlugin = plg;
	if (plg != NULL)
		param.priority = plg->m_draw_priority - 5;
	param.text = arg.text;
	param.layout = layout;
	param.soundId = kDialogSoundClose;
	param.handler = new MemberGuiDialogHandler<FriendConfirmDialog>(
		this, &FriendConfirmDialog::OnButton);
	SceInt32 id = SceCommonGuiDialog_CCFCD9A6(&param);
	if (id >= 0)
		m_handle = id;
}

void FriendConfirmDialog::OpenReqConfirm(const FriendConfirmParam &arg)
{
	static const CommonGuiDialogButton kReqButtons[4] = {
		{ 12, kRcoBtnLabelDelete, -1, kRcoBtnStyleNormal },
		{ 13, kRcoBtnLabelCancel,  3, kRcoBtnStyleNormal },
		{ 14, kRcoBtnLabelAccept,  2, kRcoBtnStyleNormal },
		{  0,                  0,  0,                  0 }
	};
	CommonGuiDialogPage page;
	page.id[0] = kRcoPageTplDialogBase;
	page.id[1] = kRcoRootDialogBase;
	page.id[2] = kRcoFocusTplDialog;

	ui::Dialog::PartsList parts[7];
	parts[0].index = 9;
	parts[0].id = IDParam("", kRcoPartDialogView);
	parts[1].index = 10;
	parts[1].id = IDParam("", kRcoPartDialogViewBox);
	parts[2].index = 1;
	parts[2].id = IDParam("", kRcoPartDialogScrollBar);
	parts[3].index = 12;
	parts[3].id = IDParam("", kRcoPartDialogBtn1);
	parts[4].index = 13;
	parts[4].id = IDParam("", kRcoPartDialogBtn2);
	parts[5].index = 14;
	parts[5].id = IDParam("", kRcoPartDialogBtn3);
	parts[6].index = 0;
	parts[6].id = IDParam(static_cast<const char *>(NULL));

	CommonGuiDialogButton buttons[4];
	sce_paf_memcpy(buttons, kReqButtons, sizeof(buttons));

	CommonGuiDialogLayout layout;
	layout.page = &page;
	layout.parts = parts;
	layout.buttons = buttons;

	OpenLayout(arg, layout);
	if (m_handle >= 0 && arg.showCancelBtn == 0) {
		ui::Widget *msgWidget = SceCommonGuiDialog_8947FC23(m_handle, 1);
		if (msgWidget != NULL)
			msgWidget->Hide(common::transition::Type_Reset, NULL, NULL, 0.0f);
	}
}

void FriendConfirmDialog::Open(uint32_t kind, const FriendConfirmParam &arg)
{
	switch (kind) {
	case 0u:
		OpenLayout(arg, SceCommonGuiDialog_2A68B4A4);
		break;
	case 1u:
		OpenLayout(arg, SceCommonGuiDialog_F8B2D7E1);
		break;
	case 2u:
		OpenLayout(arg, SceCommonGuiDialog_6CD802FC);
		break;
	case 3u:
		OpenLayout(arg, SceCommonGuiDialog_92752DE2);
		break;
	case 4u:
		OpenLayout(arg, SceCommonGuiDialog_446F8B49);
		if (m_handle >= 0)
			m_progressBar = SceCommonGuiDialog_8947FC23(m_handle, 18);
		break;
	case 5u:
		OpenReqConfirm(arg);
		break;
	default:
		break;
	}
	if (kind < 2u || kind == 4u)
		m_powerGuard.Start();
}

void FriendConfirmDialog::OnButton(SceInt32 button, void *arg)
{
	(void)arg;
	int32_t res = -3;
	if (button == 2 || button == 4)
		res = 0;
	else if (button == 3 || button == 5)
		res = -1;
	SceCommonGuiDialog_BC311DC0(m_handle);
	m_progressBar = NULL;
	m_handle = -1;
	CloseConfirmInternal(res);
}

void FriendErrorDialog::Open(int32_t errorCode)
{
	CommonGuiMessageDialogParam param;
	SceCommonGuiDialog_696DB9C9(&param);
	Plugin *plg = FriendGetPlugin();
	param.resourcePlugin = plg;
	if (plg != NULL)
		param.priority = plg->m_draw_priority - 6;
	param.type = errorCode;
	param.buttonType = -2;
	param.buttonCount = 2;
	param.defaultButton = 2;
	param.cancelButton = 2;
	param.handler = new MemberGuiDialogHandler<FriendErrorDialog>(
		this, &FriendErrorDialog::OnButton);

	FriendFormatErrorMessage(&param.type, param.message,
				 &param.defaultButton, &param.buttonCount);

	if (param.message.empty() && (((static_cast<uint32_t>(param.type) >> 16) & 0xFFFu) == 0xDu)) {
		SceInt32 mode = (sceRegMgrIsBlueScreen(param.type) == 1) ? 4 : 5;
		SceShellUtil_BB54D049(mode, param.type, 0);
	} else {
		SceInt32 id = SceCommonGuiDialog_20B141F1(&param);
		if (id >= 0)
			m_handle = id;
	}
}

void FriendErrorDialog::OnButton(SceInt32 button, void *arg)
{
	(void)button;
	(void)arg;
	m_handle = -1;
	if (s_activeError != NULL) {
		if (s_activeError->m_handle >= 0)
			SceCommonGuiDialog_BC311DC0(s_activeError->m_handle);
		delete s_activeError;
		s_activeError = NULL;
	}
	if (s_errorCallback != NULL) {
		Callback0 *cb = s_errorCallback;
		s_errorCallback = NULL;
		cb->Invoke();
		delete cb;
	}
}

class FriendNetCheckTimerListener : public TimerListener {
public:
	FriendNetCheckTimerListener(Timer *timer, FriendNetCheckController *owner)
		: TimerListener(timer, owner) {}
	virtual ~FriendNetCheckTimerListener() {}

	virtual void OnFinish(void *tickContext, void *userContext)
	{
		(void)tickContext;
		(void)userContext;
		static_cast<FriendNetCheckController *>(m_data)->Poll();
	}
};

void FriendNetCheckController::Open()
{
	SceNetCheckDialogParam param;
	sceNetCheckDialogParamInit(&param);
	param.sdkVersion = 0xFFFFFFFFu;
	param.mode = static_cast<SceNetCheckDialogMode>(3);

	FriendNetCheckInitArg initArg;
	sceClibMemset(&initArg, 0, sizeof(initArg));
	initArg.enabled[0] = 1;
	initArg.enabled[1] = 1;
	initArg.useAgeRestriction = 0;
	initArg.cleared[0] = 0;
	initArg.cleared[1] = 0;

	if (SceCommonDialog_243D6A36(&param, &initArg) >= 0) {
		Timer *timer = new Timer(100.0f, 0, 0, -1, NULL);
		m_listener = new FriendNetCheckTimerListener(timer, this);
		TimerListenerList::ListenerParam lp(m_listener, true, NULL, NULL);
		TimerListenerList::s_default_list->Register(lp);
	}
}

void FriendNetCheckController::Abort()
{
	if (m_listener != NULL)
		sceNetCheckDialogAbort();
}

void FriendNetCheckController::Poll()
{
	SceCommonDialogStatus status = sceNetCheckDialogGetStatus();
	int32_t result = static_cast<int32_t>(status);
	if (status >= SCE_COMMON_DIALOG_STATUS_NONE) {
		if (status != SCE_COMMON_DIALOG_STATUS_FINISHED)
			return;
		SceNetCheckDialogResult dlgRes;
		result = sceNetCheckDialogGetResult(&dlgRes);
		if (result >= 0) {
			result = sceNetCheckDialogTerm();
			if (result >= 0) {
				if (dlgRes.result == 0)
					result = 0;
				else if (dlgRes.result == 1)
					result = -1;
				else if (dlgRes.result == 2)
					result = -2;
				else
					result = -3;
			}
		}
	}

	TimerListenerList::s_default_list->Unregister(m_listener);
	if (m_listener != NULL) {
		delete m_listener;
		m_listener = NULL;
	}
	if (ActiveNetCheck() != NULL) {
		delete ActiveNetCheck();
		ActiveNetCheck() = NULL;
	}
	if (s_netCheckCallback != NULL) {
		Callback1<int32_t> *cb = s_netCheckCallback;
		s_netCheckCallback = NULL;
		cb->Invoke(result);
		delete cb;
	}
}

static inline void CloseErrorSlot(void)
{
	if (s_activeError == NULL)
		return;
	if (s_activeError->m_handle >= 0)
		SceCommonGuiDialog_BC311DC0(s_activeError->m_handle);
	delete s_activeError;
	s_activeError = NULL;
	if (s_errorCallback != NULL) {
		delete s_errorCallback;
		s_errorCallback = NULL;
	}
}

static void AppendNoticeLine(wstring &out, const wchar_t *prefix, uint32_t strId)
{
	out.append(prefix, sce_paf_wcslen(prefix));
	const wchar_t *line = FriendGetString(IDParam("", strId));
	if (line != NULL)
		out.append(line, sce_paf_wcslen(line));
}

} // namespace

void FriendImeTextBox::OnImeBeginEdit(int32_t, ui::Handler *, ui::Event *, void *)
{
	if (FriendHasActiveModalDialog()) {
		m_editState = 2;
		static_cast<ui::TextBox *>(m_textBox)->EndEdit();
	} else {
		m_editState = 1;
	}
}

void FriendImeTextBox::OnImeEnterPressed(int32_t, ui::Handler *, ui::Event *, void *)
{
	m_editState = 0;
	wstring text;
	m_textBox->GetString(text);
	if (m_onCommit != NULL)
		m_onCommit->Invoke(text.c_str());
	static_cast<ui::TextBox *>(m_textBox)->EndEdit();
}

void FriendImeTextBox::OnImeDecide(int32_t, ui::Handler *, ui::Event *, void *)
{
	if (m_editState == 1) {
		wstring text;
		m_textBox->GetString(text);
		if (m_onCommit != NULL)
			m_onCommit->Invoke(text.c_str());
	}
}

void FriendConfirmDialogEnvInit(void)
{
	s_activeConfirm = NULL;
	s_confirmCallback = NULL;
}

void FriendConfirmDialogEnvTerm(void)
{
	if (s_activeConfirm == NULL)
		return;
	if (s_activeConfirm->m_handle >= 0)
		SceCommonGuiDialog_BC311DC0(s_activeConfirm->m_handle);
	delete s_activeConfirm;
	s_activeConfirm = NULL;
	if (s_confirmCallback != NULL) {
		delete s_confirmCallback;
		s_confirmCallback = NULL;
	}
}

void FriendErrorDialogEnvInit(void)
{
	s_activeError = NULL;
	s_errorCallback = NULL;
}

void FriendErrorDialogEnvTerm(void)
{
	if (s_activeError == NULL)
		return;
	if (s_activeError->m_handle >= 0)
		SceCommonGuiDialog_BC311DC0(s_activeError->m_handle);
	delete s_activeError;
	s_activeError = NULL;
	if (s_errorCallback != NULL) {
		delete s_errorCallback;
		s_errorCallback = NULL;
	}
}

void FriendNetCheckEnvInit(void)
{
	ActiveNetCheck() = NULL;
	s_netCheckCallback = NULL;
}

void FriendNetCheckAbort(void)
{
	if (ActiveNetCheck() != NULL && ActiveNetCheck()->m_listener != NULL)
		sceNetCheckDialogAbort();
}

void FriendNetCheckEnvTerm(void)
{
	FriendNetCheckAbort();
}

void FriendDialogCloseError(void)
{
	if (s_activeError == NULL)
		return;
	if (s_activeError->m_handle >= 0)
		SceCommonGuiDialog_BC311DC0(s_activeError->m_handle);
	delete s_activeError;
	s_activeError = NULL;
	if (s_errorCallback != NULL) {
		delete s_errorCallback;
		s_errorCallback = NULL;
	}
}

void FriendDialogCloseConfirm(int32_t result)
{
	CloseConfirmInternal(result);
}

void FriendDismissConfirmDialog()
{
	if (s_activeConfirm == NULL)
		return;
	if (s_activeConfirm->m_handle >= 0)
		SceCommonGuiDialog_BC311DC0(s_activeConfirm->m_handle);
	delete s_activeConfirm;
	s_activeConfirm = NULL;
	if (s_confirmCallback != NULL) {
		delete s_confirmCallback;
		s_confirmCallback = NULL;
	}
}

ui::Widget *FriendConfirmDialogGetProgressBar(void)
{
	return (s_activeConfirm != NULL) ? s_activeConfirm->m_progressBar : NULL;
}

int32_t FriendOpenConfirmDialog(uint32_t kind, const FriendConfirmParam &param,
				Callback1<int32_t> *callback)
{
	if (ActiveNetCheck() != NULL) {
		if (callback != NULL)
			delete callback;
		return kErrDialogExists;
	}
	FriendDialogCloseConfirm();
	FriendCloseImeIfActive();
	FriendLibPopupDismiss(-1);

	FriendConfirmDialog *dlg = new FriendConfirmDialog();
	s_activeConfirm = dlg;
	if (dlg == NULL) {
		if (callback != NULL)
			delete callback;
		return kErrDialogNoMem;
	}
	dlg->Open(kind, param);
	s_confirmCallback = callback;
	return 0;
}

void FriendDialogCloseActive(void)
{
	FriendLibPopupClose();
	FriendNetCheckAbort();
	FriendCloseImeIfActive();
	FriendDismissConfirmDialog();
	FriendDialogCloseError();
}

bool FriendHasActiveModalDialog(void)
{
	return (ActiveNetCheck() != NULL || s_activeError != NULL || s_activeConfirm != NULL);
}

void FriendImeEnvInit(void)
{
}

static inline void EndActiveImeEdit()
{
	ui::TextBoxEditListener *listener = ui::wutil::GetEditListener();
	if (listener != NULL) {
		ui::TextBox *tb = listener->GetTextBox();
		if (tb != NULL)
			tb->EndEdit();
	}
}

void FriendCloseImeIfActive(void)
{
	EndActiveImeEdit();
}

void FriendImeEnvTerm(void)
{
	EndActiveImeEdit();
}

bool FriendIsImeActive(void)
{
	ui::TextBoxEditListener *listener = ui::wutil::GetEditListener();
	return (listener != NULL && listener->GetTextBox() != NULL);
}

void FriendFormatErrorMessage(const int32_t *errorCode, wstring &outMsg,
			      int32_t *outMode, int32_t *outShowCode)
{
	*outMode = 0;
	*outShowCode = 0;
	uint32_t strId = 0;
	int32_t err = *errorCode;

	if (err == kErrAlreadyFriend) {
		strId = kRcoStrAlreadyFriend;
	} else if (err == kErrAlreadyCanceled) {
		strId = kRcoStrAlreadyCanceled;
	} else if (err == kErrOnlineIdNotFound) {
		strId = kRcoStrOnlineIdNotFound;
	} else if (err == kErrDeleteSomeFailed) {
		strId = kRcoStrDeleteSomeFailed;
	} else if (err == kErrInvalidUsername) {
		const wchar_t *hdr = FriendGetString(IDParam("", kRcoStrReenterUsername));
		if (hdr != NULL)
			outMsg.assign(hdr);
		AppendNoticeLine(outMsg, L"\n\n* ", kRcoStrOnlineIdNoticeLen);
		AppendNoticeLine(outMsg, L"\n* ", kRcoStrOnlineIdNoticeChar);
		AppendNoticeLine(outMsg, L"\n* ", kRcoStrOnlineIdNoticeHead);
		return;
	} else if (err == kErrInvalidOnlineId) {
		const wchar_t *hdr = FriendGetString(IDParam("", kRcoStrReenterOnlineId));
		if (hdr != NULL)
			outMsg.assign(hdr);
		AppendNoticeLine(outMsg, L"\n\n* ", kRcoStrOnlineIdNoticeLen);
		AppendNoticeLine(outMsg, L"\n* ", kRcoStrOnlineIdNoticeChar);
		AppendNoticeLine(outMsg, L"\n* ", kRcoStrOnlineIdNoticeHead);
		return;
	} else if (err == kFriendErrNoBody) {
		strId = kRcoStrServerDisconnect;
	} else if (err == kErrNpWebApiNotSignedIn) {
		strId = kRcoStrSignedOutPsn;
	} else {
		*outMode = 2;
		*outShowCode = 1;
		return;
	}

	const wchar_t *text = FriendGetString(IDParam("", strId));
	if (text != NULL)
		outMsg.assign(text);
}

int32_t FriendShowErrorDialog(int32_t errorCode, Callback0 *callback)
{
	if (ActiveNetCheck() != NULL) {
		if (callback != NULL)
			delete callback;
		return kErrDialogExists;
	}
	FriendDialogCloseError();
	FriendCloseImeIfActive();
	FriendDialogCloseConfirm();

	FriendErrorDialog *slot = new FriendErrorDialog();
	s_activeError = slot;
	if (slot == NULL) {
		if (callback != NULL)
			delete callback;
		return kErrDialogNoMem;
	}

	slot->Open(errorCode);
	s_errorCallback = callback;
	return 0;
}

int32_t FriendOpenNetCheckDialog(Callback1<int32_t> *callback)
{
	if (ActiveNetCheck() != NULL) {
		if (callback != NULL)
			delete callback;
		return kErrDialogBusy;
	}
	FriendCloseImeIfActive();
	FriendLibPopupClose();
	FriendDismissConfirmDialog();
	FriendDialogCloseError();

	FriendNetCheckController *ctrl = new FriendNetCheckController();
	ActiveNetCheck() = ctrl;
	if (ctrl == NULL) {
		if (callback != NULL)
			delete callback;
		return kErrDialogNoMem;
	}
	ctrl->Open();
	s_netCheckCallback = callback;
	return 0;
}

/* ---------------- FriendImeTextBox (0x810137da..0x81013b74) ---------------- */

FriendImeTextBox::FriendImeTextBox()
	: m_textBox(NULL),
	  m_field(NULL),
	  m_onCommit(NULL),
	  m_editState(1)
{
}

FriendImeTextBox::~FriendImeTextBox()
{
	if (m_onCommit != NULL)
		delete m_onCommit;
}

void FriendImeTextBox::Init(ui::Widget *textBox, FriendTextInputField *field,
			    Callback1<const wchar_t *> *onCommit, int32_t imeOption)
{
	m_textBox = textBox;
	m_field = field;
	m_onCommit = onCommit;

	ui::TextBox *tb = static_cast<ui::TextBox *>(textBox);
	tb->SetMaxLength(static_cast<uint32_t>(field->m_maxLen));
	wstring initial;
	if (field->m_buf != NULL)
		initial.assign(field->m_buf);
	textBox->SetString(initial);

	ui::TextBox::ImeParam imeParam;
	imeParam.enterLabel = imeOption;
	if (field->m_flag == 1) {
		imeParam.type = 1;
		imeParam.filter = reinterpret_cast<
			int32_t (*)(wchar_t *, uint32_t *, const wchar_t *, uint32_t)>(
			ScePafWidget_48D5B0D2);
	}
	tb->SetImeParam(imeParam);

	tb->AddEventListener(0x10000007, new MemberEventListener<FriendImeTextBox>(
		this, &FriendImeTextBox::OnImeBeginEdit, NULL), false);
	tb->AddEventListener(0x1000000B, new MemberEventListener<FriendImeTextBox>(
		this, &FriendImeTextBox::OnImeEnterPressed, NULL), false);
	tb->AddEventListener(0x10000008, new MemberEventListener<FriendImeTextBox>(
		this, &FriendImeTextBox::OnImeDecide, NULL), false);
}

void FriendImeTextBox::Term()
{
	if (m_textBox != NULL) {
		m_textBox->DeleteEventListener(0x10000007, NULL);
		m_textBox->DeleteEventListener(0x1000000B, NULL);
		m_textBox->DeleteEventListener(0x10000008, NULL);
	}
}

void FriendImeTextBox::BeginEdit()
{
	if (m_textBox != NULL && m_field != NULL)
		static_cast<ui::TextBox *>(m_textBox)->BeginEdit();
}

void FriendImeTextBox::SyncFromField()
{
	if (m_textBox != NULL && m_field != NULL) {
		wstring text(m_field->m_buf);
		m_textBox->SetString(text);
	}
}

void FriendImeTextBox::RestoreFocus()
{
	if (m_textBox != NULL)
		m_textBox->SetFocus(NULL);
}

/* --------- FriendUserProfile JSON parser (0x81013bdc..0x81013d18) -------- */

namespace {

struct ProfileJsonSchemaEntry {
	int32_t nodeType;
	const char *keyName;
	int32_t hasChildren;
};

struct ProfileJsonSchemaRoot {
	const ProfileJsonSchemaEntry *const *levels;
	uint32_t levelCount;
};

static const ProfileJsonSchemaEntry s_profileJsonLevel0[] = {
	{ 1, NULL, 0 },
	{ 0, NULL, 0 }
};

static const ProfileJsonSchemaEntry s_profileJsonLevel1[] = {
	{ 1, "npId", 0 },
	{ 1, "avatarUrl", 0 },
	{ 1, "panelBgc", 0 },
	{ 1, "panelUrl", 0 },
	{ 1, "plus", 0 },
	{ 1, "trophySummary", 1 },
	{ 1, "presence", 1 },
	{ 0, NULL, 0 }
};

static const ProfileJsonSchemaEntry s_profileJsonLevel2[] = {
	{ 1, "level", 0 },
	{ 1, "primaryInfo", 1 },
	{ 0, NULL, 0 }
};

static const ProfileJsonSchemaEntry s_profileJsonLevel3[] = {
	{ 1, "onlineStatus", 0 },
	{ 1, "platform", 0 },
	{ 1, "gameTitleInfo", 1 },
	{ 0, NULL, 0 }
};

static const ProfileJsonSchemaEntry s_profileJsonLevel4[] = {
	{ 1, "titleName", 0 },
	{ 0, NULL, 0 }
};

static const ProfileJsonSchemaEntry *const s_profileJsonLevels[5] = {
	s_profileJsonLevel0,
	s_profileJsonLevel1,
	s_profileJsonLevel2,
	s_profileJsonLevel3,
	s_profileJsonLevel4
};

static const ProfileJsonSchemaRoot s_profileJsonSchema = { s_profileJsonLevels, 5U };

int ProfileJsonParseCallback(FriendUserProfile *profile, int eventType,
			     int tokenKind, int depth, uint32_t keyIndex,
			     int arrayIndex, const JsonTokenValue *val)
{
	(void)eventType;
	(void)arrayIndex;
	if (tokenKind != 6 || val == NULL)
		return 0;

	switch (depth) {
	case 1:
		switch (keyIndex) {
		case 0u:
			ParseJsonNpId(val, &profile->m_npId);
			profile->m_relation = FRIEND_RELATION_SELF;
			break;
		case 1u:
			ParseJsonString(val, &profile->m_avatarUrl);
			break;
		case 2u:
			ParseJsonHexColor(val, &profile->m_panelBgColor);
			break;
		case 3u:
			ParseJsonString(val, &profile->m_panelUrl);
			break;
		case 4u: {
			int32_t plusVal = 0;
			ParseJsonInt(val, &plusVal);
			profile->m_isPlus = (plusVal == 1);
			break;
		}
		default:
			break;
		}
		break;
	case 2:
		if (keyIndex == 0u) {
			int32_t levelVal = 0;
			ParseJsonInt(val, &levelVal);
			profile->SetTrophyLevel(levelVal);
		}
		break;
	case 3:
		if (keyIndex == 0u) {
			string statusStr;
			ParseJsonString(val, &statusStr);
			profile->SetOnlineStatusFromString(statusStr);
		} else if (keyIndex == 1u) {
			ParseJsonPlatform(val, &profile->m_platform);
		}
		break;
	case 4:
		if (keyIndex == 0u)
			ParseJsonString(val, &profile->m_gameTitleName);
		break;
	default:
		break;
	}
	return 0;
}

static int ProfileJsonCallbackThunk(int eventType, int tokenKind, int depth,
				    uint32_t keyIndex, int arrayIndex,
				    void *val, int reserved, void *userData)
{
	(void)reserved;
	return ProfileJsonParseCallback(static_cast<FriendUserProfile *>(userData),
					eventType, tokenKind, depth, keyIndex,
					arrayIndex, static_cast<const JsonTokenValue *>(val));
}

} // namespace

int32_t FriendInitUserProfileParser(FriendUserProfile *profile, void *parserCtx)
{
	return SceNpCommonPs4_EB1B7375(parserCtx, &s_profileJsonSchema,
				       ProfileJsonCallbackThunk, profile);
}

void *g_friendActiveNetCheck = NULL;
