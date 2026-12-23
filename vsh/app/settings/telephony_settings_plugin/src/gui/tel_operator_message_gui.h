#ifndef TEL_OPERATOR_MESSAGE_GUI_H
#define TEL_OPERATOR_MESSAGE_GUI_H

#include <widget/w_file_list.h>
#include <widget/w_text.h>
#include <common/shared_ptr.h>
#include <job/job.h>
#include "dbutil/connection.h"
#include "tel_apn_list_gui.h"
#include "tel_option_menu.h"

namespace telephony {
namespace settings {

class TelOperatorMessageListCallback {
public:
	virtual ~TelOperatorMessageListCallback() {}
	virtual void OnMessagePressed(const TelEventWithPayload<TelSmsMessage, 1> &ev) { (void)ev; }
	virtual void OnMessageCheckChanged(const TelEventWithPayload<TelSmsMessageId, 2> &ev) { (void)ev; }
};

class TelOperatorMessageGui : public TelHandlerBase,
			      public TelGuiObservable,
			      public TelOperatorMessageListCallback,
			      public TelOptionMenuCallback,
			      public TelFooterBarCallback {
public:
	TelOperatorMessageGui();
	virtual ~TelOperatorMessageGui();

	virtual const char *GetPageId();
	virtual void OnPageOpen();
	virtual void OnPageClose();
	virtual void OnPageActivate(const char *pageId, SceInt32 type, paf::ui::Scene *page);
	virtual void OnPageDeactivate(const char *pageId, SceInt32 type, paf::ui::Scene *page);
	virtual SceInt32 OnCheckVisible(const char *elementId, bool *outVisible)
	{
		(void)elementId;
		*outVisible = true;
		return 0;
	}
	virtual SceInt32 OnPostCreate(const char *elementId, paf::ui::Widget *widget);
	virtual int OnDelegateJobRun(unsigned int jobId);
	virtual void OnDelegateJobFinish(unsigned int jobId);

	virtual void Open(const void *param);
	virtual void Close();
	virtual void Update(const void *param);
	virtual int Initialize(TelSetShellServiceClientWrapper *client);
	virtual int Terminate();

	virtual void OnMessagePressed(const TelEventWithPayload<TelSmsMessage, 1> &ev);
	virtual void OnMessageCheckChanged(const TelEventWithPayload<TelSmsMessageId, 2> &ev);
	virtual void OnDbConnectionReady(int err, dbutil::Connection *conn);
	virtual void OnDbConnectionClosed() {}
	virtual void OnOptionSelected(int index);
	virtual void OnFooterButtonPressed(int index);

	void OnCellCountChanged(int count);

private:
	void EnterEditMode();
	void ExitEditMode();
	void SelectAllMessages(bool select);
	void *GetVisualizerFactory();
	void UpdateFooterState();

	paf::ui::FileList *m_fileList;
	bool m_noMsgShown;
	paf::common::SharedPtr<paf::job::JobItem> m_dbConnJob;
	dbutil::Connection *m_pendingConn;
	paf::ui::Text *m_noMsgText;
	paf::vector<TelOptionMenuItem> m_optionItems;
	paf::vector<TelFooterButtonItem> m_footerNoneSelected;
	paf::vector<TelFooterButtonItem> m_footerSomeSelected;
	paf::vector<TelFooterButtonItem> m_footerAllSelected;
	int m_totalCount;
	bool m_isEditMode;
	bool m_isActive;
	TelSetShellServiceClientWrapper *m_client;
};

} /* namespace settings */
} /* namespace telephony */

#endif /* TEL_OPERATOR_MESSAGE_GUI_H */
