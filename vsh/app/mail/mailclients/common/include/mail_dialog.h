/*
 * MailDialogBase, ErrorDialog, and DialogManager
 * (0x81053794..0x8105394C, 0x81054534..0x8105590E).
 */
#ifndef VSH_APP_MAIL_MAILCLIENTS_COMMON_MAIL_DIALOG_H
#define VSH_APP_MAIL_MAILCLIENTS_COMMON_MAIL_DIALOG_H

#include <stdint.h>
#include <std/string>
#include <std/vector>
#include <std/memory>
#include <common/ref_obj.h>
#include "controller/include/mail_event.h"
#include "view/include/view_stack.h"

void shellRegMgrLogError(int errorCode, int showErrorDialog);

namespace mail {

/* Reports a registry access failure to the shell */
void ReportRegError(int32_t errorCode, int32_t showErrorDialog);

class MailDialogBase : public paf::common::RefObj {
public:
	MailDialogBase()
		: RefObj()
		, m_requestId(0)
		, m_view(NULL)
		, m_openCount(0)
		, m_flag(false)
	{
	}

	virtual ~MailDialogBase() {}
	virtual int32_t GetResult() const = 0;
	virtual uint32_t GetDialogId() const { return 0; }
	virtual bool GetFlag() const { return m_flag; }
	virtual void SetFlag(bool flag) { m_flag = flag; }
	virtual int32_t OpenImpl(MailView *view) = 0;
	virtual int32_t CloseImpl() = 0;

	static int32_t ShowDialog(paf::intrusive_ptr<MailDialogBase> dialog);
	static void CloseDialogById(int32_t dialogId);

	bool IsSameKind(paf::intrusive_ptr<MailDialogBase> other)
	{
		return GetDialogId() == other->GetDialogId();
	}
	int32_t Open(MailView *view);
	int32_t Close();

	int32_t m_requestId;		/* +0x08 */
	MailView *m_view;		/* +0x0C */
	int32_t m_openCount;		/* +0x10 */
	bool m_flag;			/* +0x14 */
};

class ErrorDialog : public MailDialogBase {
public:
	ErrorDialog(int32_t errorCode, int32_t okEventId, int32_t cancelEventId,
		    paf::vector<paf::string> *args);
	virtual ~ErrorDialog();

	virtual int32_t GetResult() const { return m_lastButton; }
	virtual uint32_t GetDialogId() const { return 0x202; }
	virtual int32_t OpenImpl(MailView *view);
	virtual int32_t CloseImpl();

	int32_t OpenDirect();
	paf::wstring FormatErrorMessage(int32_t errorCode,
					paf::vector<paf::string> *args);
	bool GetErrorDisplayOptions(int32_t errorCode, int32_t *outMode, bool *outModal,
				    bool *outFlag, int32_t *outShowCode,
				    int32_t *outShowHex, int32_t *outHistory);
	void OnDialogButton(int32_t value, int32_t button);

	int32_t m_dialogId;			/* +0x18 */
	int32_t m_dialogStatus;			/* +0x1C */
	int32_t m_lastButton;			/* +0x20 */
	int32_t m_errorCode;			/* +0x24 */
	int32_t m_okEventId;			/* +0x28 */
	int32_t m_cancelEventId;		/* +0x2C */
	paf::vector<paf::string> m_args;	/* +0x30 */
};

class DialogManager : public MailEventObserver {
public:
	DialogManager();
	virtual ~DialogManager();

	int32_t Initialize();
	int32_t Finalize();
	int32_t ShowNormalDialog(paf::intrusive_ptr<MailDialogBase> dialog,
				 paf::intrusive_ptr<MailView> view);
	int32_t ShowDialog(paf::intrusive_ptr<MailDialogBase> dialog,
			   paf::intrusive_ptr<MailView> view);
	void CloseOverlayDialog(int32_t dialogId);
	void CloseNormalDialog(int32_t dialogId);
	void CloseDialog(int32_t dialogId);
	void OnDialogClosed();
	virtual int32_t OnEvent(paf::intrusive_ptr<MailEvent> event);

	uint32_t m_objectId;					/* +0x08 */
	paf::intrusive_ptr<MailDialogBase> m_currentDialog;	/* +0x0C */
	paf::intrusive_ptr<MailDialogBase> m_pendingDialog;	/* +0x10 */
	paf::intrusive_ptr<MailDialogBase> m_overlayDialog;	/* +0x14 */
	paf::intrusive_ptr<MailView> m_pendingView;		/* +0x18 */
};

} /* namespace mail */

#endif /* VSH_APP_MAIL_MAILCLIENTS_COMMON_MAIL_DIALOG_H */
