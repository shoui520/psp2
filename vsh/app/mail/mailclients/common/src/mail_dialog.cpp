/*
 * MailDialogBase, ErrorDialog, and DialogManager implementation
 * (0x81053794..0x8105394C, 0x81054534..0x8105590E).
 */
#include "psn_mail_main/psn_mail_plugin.h"
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <plugin.h>
#include <versatileparam/idparam.h>
#include <common/encoded_string.h>
#include <common/char_encoding.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "common/include/util.h"
#include "common/include/mail_dialog.h"
#include "common/include/mail_types.h"
#include "vsh/app/shell/shell_text_util.h"

using namespace paf;
using namespace paf::common;

/* Donor helpers */

namespace mail {

void ReportRegError(int32_t errorCode, int32_t showErrorDialog)
{
	shellRegMgrLogError(errorCode, showErrorDialog);
}

/* --- MailDialogBase (0x81053794..0x8105394C) --- */

int32_t MailDialogBase::ShowDialog(intrusive_ptr<MailDialogBase> dialog)
{
	if (PsnMailPlugin::GetInstance()->IsMainThread())
		return PsnMailPlugin::GetInstance()->m_dialogMgr->ShowDialog(
			dialog, PsnMailPlugin::GetInstance()->m_viewStack->m_currentView);

	PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
		5, PsnMailPlugin::GetInstance()->m_viewStack->GetCurrentView()->GetViewId(), 0,
		dialog);
	return 0;
}

void MailDialogBase::CloseDialogById(int32_t dialogId)
{
	if (PsnMailPlugin::GetInstance()->IsMainThread())
		PsnMailPlugin::GetInstance()->m_dialogMgr->CloseDialog(dialogId);
	else
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
			6, dialogId, 0, intrusive_ptr<RefObj>(NULL));
}

int32_t MailDialogBase::Open(MailView *view)
{
	int32_t ret = MAIL_ERROR_GENERIC;
	if (view != NULL) {
		view->PauseInput();
		ret = OpenImpl(view);
		if (ret != 0) {
			view->ResumeInput();
		} else {
			++m_openCount;
			PsnMailPlugin::GetInstance()->m_viewStack->LockInput();
		}
	}
	return ret;
}

int32_t MailDialogBase::Close()
{
	if (m_view != NULL)
		m_view->ResumeInput();
	int32_t ret = CloseImpl();
	if (m_openCount > 0) {
		PsnMailPlugin::GetInstance()->m_viewStack->UnlockInput();
		--m_openCount;
	}
	return ret;
}

/* --- ErrorDialog (0x81054534..0x81055414) --- */

class ErrorDialogHandler : public CommonGuiDialogHandler {
public:
	typedef void (ErrorDialog::*Callback)(int32_t, int32_t);

	ErrorDialogHandler(ErrorDialog *obj, Callback cb)
		: m_obj(obj)
		, m_cb(cb)
	{
	}

	virtual ~ErrorDialogHandler() {}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		if (m_obj != NULL && m_cb != NULL)
			(m_obj->*m_cb)(value, button);
	}

	ErrorDialog *m_obj;
	Callback m_cb;
};

ErrorDialog::ErrorDialog(int32_t errorCode, int32_t okEventId, int32_t cancelEventId,
			 vector<string> *args)
	: MailDialogBase()
	, m_dialogId(-1)
	, m_dialogStatus(0)
	, m_lastButton(-1)
	, m_errorCode(errorCode)
	, m_okEventId(okEventId)
	, m_cancelEventId(cancelEventId)
	, m_args()
{
	if (args != NULL)
		m_args = *args;
}

ErrorDialog::~ErrorDialog()
{
	Close();
}

int32_t ErrorDialog::OpenDirect()
{
	return OpenImpl(NULL);
}

wstring ErrorDialog::FormatErrorMessage(int32_t errorCode, vector<string> *args)
{
	wstring result;
	Plugin *plugin = PsnMailPlugin::GetInstance()->m_plugin;
	if (plugin == NULL)
		return result;

	uint32_t rcoId = 0;
	switch (errorCode) {
	case MAIL_ERROR_GENERIC:
		rcoId = 0xC51AA4A4u;
		break;
	case MAIL_ERROR_FILE_DELETED:
		rcoId = 0x0FF29FE2u;
		break;
	case MAIL_ERROR_DELETE_SOME:
		rcoId = 0xA98137E7u;
		break;
	case MAIL_ERROR_FILE_SIZE_OVER:
		rcoId = 0x83C60FD3u;
		break;
	case MAIL_ERROR_UNSUPPORTED_FILE:
		rcoId = 0xF98E171Fu;
		break;
	case MAIL_ERROR_INVALID_FILE:
		rcoId = 0xD248462Cu;
		break;
	case MAIL_ERROR_PLAY_IMAGE:
		rcoId = 0x35F8E580u;
		break;
	case MAIL_ERROR_SAVE_IMAGE:
		rcoId = 0x640EE6A7u;
		break;
	case MAIL_ERROR_DELETE_MESSAGE:
		rcoId = 0x3FFE70A6u;
		break;
	case MAIL_ERROR_NO_MEMORY_CARD:
		rcoId = 0xDC27698Fu;
		break;
	case MAIL_ERROR_NOT_FOUND:
		rcoId = 0xE9FB03BCu;
		break;
	case MAIL_ERROR_NET_DISCONNECTED:
		rcoId = 0xDC60454Cu;
		break;
	case MAIL_ERROR_SEND_MESSAGE:
		rcoId = 0x2C7000CBu;
		break;
	case MAIL_ERROR_NO_PARTY:
		rcoId = 0xC3B97034u;
		break;
	case MAIL_ERROR_CHAT_RESTRICTED:
		rcoId = 0xA1C22C6Du;
		break;
	case MAIL_ERROR_SIGNIN_REQUIRED:
		rcoId = 0xF7B36199u;
		break;
	case MAIL_ERROR_INVALID_ONLINE_ID: {
		wstring asterisk(plugin->GetString(IDParam(0xB4953820u)));
		result = plugin->GetString(IDParam(0x61E9A49Cu));
		result.append(L"\n\n");
		result.append(asterisk);
		result.append(plugin->GetString(IDParam(0xE38ABDC6u)));
		result.append(L"\n");
		result.append(asterisk);
		result.append(plugin->GetString(IDParam(0xF95C5E43u)));
		result.append(L"\n");
		result.append(asterisk);
		result.append(plugin->GetString(IDParam(0x780F5C22u)));
		return result;
	}
	case MAIL_ERROR_TOO_MANY_MEMBERS: {
		wchar_t numBuf[4] = L"";
		sce_paf_swprintf(numBuf, 4, L"%d", 99);
		const wchar_t *fmt = plugin->GetString(IDParam(0x59CAB969u));
		result = shellFormatText(fmt, numBuf);
		return result;
	}
	case MAIL_ERROR_WRONG_ONLINE_ID: {
		result = wstring(plugin->GetString(IDParam(0x74D14C19u))) + L"\n\n";
		for (vector<string>::iterator it = args->begin(); it != args->end(); ++it) {
			result.append(Utf8ToWString(*it) + L"\n");
		}
		return result;
	}
	case MAIL_ERROR_NO_MESSAGE:
		rcoId = 0x14ACB80Cu;
		break;
	case MAIL_ERROR_ADD_RECIPIENTS:
		rcoId = 0x10285DADu;
		break;
	case MAIL_ERROR_BLOCKED_USER:
		rcoId = 0xB84276B7u;
		break;
	case MAIL_ERROR_CHANGE_TITLE:
		rcoId = 0xA4C20057u;
		break;
	case MAIL_ERROR_NO_MICROPHONE:
		rcoId = 0xB2BAFC8Bu;
		break;
	case MAIL_ERROR_MICROPHONE_MUTED:
		rcoId = 0xC6846CC4u;
		break;
	case MAIL_ERROR_MICROPHONE_DISABLED:
		rcoId = 0xFFE1B931u;
		break;
	case MAIL_ERROR_VOICE_RECORD_UNAVAILABLE:
		rcoId = 0x99B38383u;
		break;
	case MAIL_ERROR_VOICE_PLAY_UNAVAILABLE:
		rcoId = 0x34E0C5B7u;
		break;
	case MAIL_ERROR_JOIN_SESSION:
		rcoId = 0xE5278FA5u;
		break;
	case MAIL_ERROR_NO_SESSION:
		rcoId = 0xC13237B6u;
		break;
	case MAIL_ERROR_INIT_FAILED:
	case MAIL_ERROR_ACCOUNT_INFO:
	case MAIL_ERROR_INTERNAL:
		rcoId = 0xC632C7BAu;
		break;
	case MAIL_ERROR_OUT_OF_MEMORY:
		rcoId = 0x07E31811u;
		break;
	case MAIL_ERROR_DB_CORRUPT:
		rcoId = 0x611188EBu;
		break;
	default:
		return wstring(L"");
	}

	return wstring(plugin->GetString(IDParam(rcoId)));
}

bool ErrorDialog::GetErrorDisplayOptions(int32_t errorCode, int32_t *outMode, bool *outModal,
					 bool *outFlag, int32_t *outShowCode,
					 int32_t *outShowHex, int32_t *outHistory)
{
	*outMode = 0;
	*outModal = true;
	*outShowCode = 0;
	*outFlag = false;
	*outShowHex = 0;
	*outHistory = 0;

	switch (errorCode) {
	case MAIL_ERROR_GENERIC:
		*outModal = true;
		*outShowCode = 1;
		*outFlag = true;
		*outShowHex = 0;
		*outHistory = 1;
		break;
	case MAIL_ERROR_FILE_DELETED:
	case MAIL_ERROR_DELETE_SOME:
	case MAIL_ERROR_FILE_SIZE_OVER:
	case MAIL_ERROR_UNSUPPORTED_FILE:
	case MAIL_ERROR_INVALID_FILE:
	case MAIL_ERROR_PLAY_IMAGE:
	case MAIL_ERROR_NOT_FOUND:
	case MAIL_ERROR_NET_DISCONNECTED:
	case MAIL_ERROR_SEND_MESSAGE:
	case MAIL_ERROR_NO_PARTY:
	case MAIL_ERROR_CHAT_RESTRICTED:
	case MAIL_ERROR_SIGNIN_REQUIRED:
	case MAIL_ERROR_INVALID_ONLINE_ID:
	case MAIL_ERROR_TOO_MANY_MEMBERS:
	case MAIL_ERROR_WRONG_ONLINE_ID:
	case MAIL_ERROR_NO_MESSAGE:
	case MAIL_ERROR_VOICE_RECORD_UNAVAILABLE:
	case MAIL_ERROR_VOICE_PLAY_UNAVAILABLE:
	case MAIL_ERROR_OUT_OF_MEMORY:
		break;
	case MAIL_ERROR_INIT_FAILED:
	case MAIL_ERROR_ACCOUNT_INFO:
		*outModal = false;
		*outMode = 3;
		*outShowCode = 1;
		*outFlag = true;
		*outShowHex = 0;
		*outHistory = 1;
		break;
	case MAIL_ERROR_DB_CORRUPT:
		*outMode = 1;
		*outModal = false;
		*outFlag = true;
		*outHistory = 1;
		break;
	case MAIL_ERROR_INTERNAL:
		*outMode = 2;
		break;
	default:
		*outModal = true;
		*outShowCode = 0;
		*outFlag = true;
		*outShowHex = 0;
		*outHistory = 1;
		break;
	}
	return *outModal;
}

int32_t ErrorDialog::OpenImpl(MailView *view)
{
	int32_t ret = 0;
	Plugin *plugin = PsnMailPlugin::GetInstance()->m_plugin;
	if (plugin == NULL)
		return MAIL_ERROR_GENERIC;

	m_view = view;
	int32_t mode = 0;
	bool modal = false;
	bool flag = false;
	int32_t showCode = 0;
	int32_t showHex = 0;
	int32_t history = 0;
	GetErrorDisplayOptions(m_errorCode, &mode, &modal, &flag, &showCode, &showHex, &history);

	CommonGuiMessageDialogParam param(m_errorCode);
	param.title.format = FormatErrorMessage(m_errorCode, &m_args);
	param.modal = modal;
	param.defaultButton = showCode;
	param.cancelButton = showHex;
	param.buttonCount = history;
	SetFlag(flag);

	ErrorDialogHandler *handler = new ErrorDialogHandler(this, &ErrorDialog::OnDialogButton);
	if (handler == NULL)
		return MAIL_ERROR_OUT_OF_MEMORY;

	if (mode == 0) {
		ret = SceCommonGuiDialog_A6422883(plugin, &param, handler, NULL);
		if (ret >= 0) {
			AddRef();
			m_dialogId = ret;
		}
	} else if (mode == 2) {
		shellRegMgrLogError(m_errorCode, 1);
	} else {
		param.useLayout = true;
		param.layout = SceCommonGuiDialog_52A53037;
		param.priority = 100;
		ret = SceCommonGuiDialog_A6422883(plugin, &param, NULL, NULL);
		if (ret >= 0) {
			AddRef();
			m_dialogId = ret;
			wstring title(plugin->GetString(IDParam(0x02E6C9F9u)));
			SceCommonGuiDialog_7775C6B6(m_dialogId, title);
		}
	}

	return ret;
}

int32_t ErrorDialog::CloseImpl()
{
	if (m_dialogId != -1) {
		SceCommonGuiDialog_BC311DC0(m_dialogId);
		m_dialogId = -1;
		Release();
	}
	return 0;
}

void ErrorDialog::OnDialogButton(int32_t value, int32_t button)
{
	m_lastButton = button;
	PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(6, GetDialogId(), 0, intrusive_ptr<RefObj>(NULL));

	switch (button) {
	case 0:
	case 3:
	case 5:
		if (m_cancelEventId != 0) {
			PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
				m_cancelEventId, value, 0, intrusive_ptr<RefObj>(NULL));
		}
		break;
	case 1:
	case 2:
	case 4:
		if (m_okEventId != 0) {
			PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
				m_okEventId, value, 0, intrusive_ptr<RefObj>(NULL));
		}
		break;
	default:
		break;
	}
}

/* --- DialogManager (0x81055414..0x8105590E) --- */

DialogManager::DialogManager()
	: MailEventObserver()
	, m_objectId(0)
	, m_currentDialog()
	, m_pendingDialog()
	, m_overlayDialog()
	, m_pendingView()
{
}

DialogManager::~DialogManager()
{
}

int32_t DialogManager::Initialize()
{
	PsnMailPlugin::GetInstance()->m_eventMgr.AddObserver(this);
	SceCommonGuiDialog_5057376C(142);
	return 0;
}

int32_t DialogManager::Finalize()
{
	PsnMailPlugin::GetInstance()->m_eventMgr.RemoveObserver(this);
	return 0;
}

int32_t DialogManager::ShowNormalDialog(intrusive_ptr<MailDialogBase> dialog,
					intrusive_ptr<MailView> view)
{
	if (m_pendingDialog.get() != NULL) {
		if (m_pendingDialog->GetDialogId() != 0x101) {
			m_pendingDialog = dialog;
			m_pendingView = view;
		}
		return 1;
	}

	if (m_currentDialog.get() != NULL) {
		if (!m_currentDialog->IsSameKind(dialog) && m_currentDialog->GetDialogId() != 0x101) {
			m_currentDialog->Close();
			m_pendingDialog = dialog;
			m_pendingView = view;
		}
		return 1;
	}

	m_currentDialog = dialog;
	m_currentDialog->Open(view.get());
	m_pendingDialog = NULL;
	m_pendingView = NULL;
	return 1;
}

int32_t DialogManager::ShowDialog(intrusive_ptr<MailDialogBase> dialog,
				  intrusive_ptr<MailView> view)
{
	if (dialog.get() == NULL)
		return 1;
	if (view.get() == NULL)
		return 1;

	if ((dialog->GetDialogId() & 0x200) != 0) {
		intrusive_ptr<MailDialogBase> dlg = dialog;
		intrusive_ptr<MailView> v = view;
		if (m_overlayDialog.get() != NULL) {
			m_overlayDialog->Close();
			m_overlayDialog = NULL;
		}
		m_overlayDialog = dlg;
		m_overlayDialog->Open(v.get());
		return 1;
	}

	return ShowNormalDialog(dialog, view);
}

void DialogManager::CloseOverlayDialog(int32_t dialogId)
{
	if (m_overlayDialog.get() == NULL)
		return;

	if (dialogId == 0xFFFF || dialogId == 0xFFFE) {
		m_overlayDialog->Close();
		m_overlayDialog = NULL;
	} else if (m_overlayDialog->GetDialogId() == dialogId) {
		m_overlayDialog->Close();
		m_overlayDialog = NULL;
	}
}

void DialogManager::CloseNormalDialog(int32_t dialogId)
{
	if (m_pendingDialog.get() != NULL) {
		m_pendingDialog = NULL;
		return;
	}
	if (m_currentDialog.get() != NULL) {
		if (dialogId == 0xFFFE && m_currentDialog->GetDialogId() == 0x101)
			return;
		m_currentDialog->Close();
		m_pendingDialog = NULL;
		m_pendingView = NULL;
	} else {
		m_currentDialog = NULL;
		m_pendingDialog = NULL;
		m_pendingView = NULL;
	}
}

void DialogManager::CloseDialog(int32_t dialogId)
{
	if (dialogId == 0xFFFF || dialogId == 0xFFFE)
		CloseNormalDialog(dialogId);
	CloseOverlayDialog(dialogId);
}

void DialogManager::OnDialogClosed()
{
	m_currentDialog = NULL;
	if (m_pendingDialog.get() != NULL) {
		m_currentDialog = m_pendingDialog;
		m_currentDialog->Open(m_pendingView.get());
		m_pendingDialog = NULL;
		m_pendingView = NULL;
	} else {
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
			14, 0, 0, intrusive_ptr<RefObj>(NULL));
	}
}

int32_t DialogManager::OnEvent(intrusive_ptr<MailEvent> event)
{
	switch (event->m_eventId) {
	case 5: {
		intrusive_ptr<MailView> view =
			PsnMailPlugin::GetInstance()->m_viewStack->FindView(event->m_valueA);
		if (view.get() != NULL) {
			intrusive_ptr<MailDialogBase> dlg = static_pointer_cast<MailDialogBase>(event->GetObj());
			if (dlg.get() != NULL)
				ShowDialog(dlg, view);
		}
		return 1;
	}
	case 6: {
		uint32_t id = event->m_valueA;
		if (id == 0xFFFF || id == 0xFFFE)
			CloseNormalDialog(id);
		CloseOverlayDialog(id);
		return 1;
	}
	case 7:
		OnDialogClosed();
		return 1;
	default:
		return 0;
	}
}

} /* namespace mail */
