/*
 * RootView: the page shown while the application starts; it signs the user in, runs the task a
 * mailto-like URI asks for and answers the events no view of its own takes (view 1,
 * 0x8102422C..0x81026278).
 */
#ifndef VSH_APP_MAIL_MAILCLIENTS_VIEW_ROOT_VIEW_H
#define VSH_APP_MAIL_MAILCLIENTS_VIEW_ROOT_VIEW_H

#include <std/memory>
#include <versatileparam/idparam.h>
#include "manager/include/mailto_parser.h"
#include "manager/include/network_mgr.h"
#include "view/include/view_stack.h"

namespace mail {

class RootView : public MailView {
public:
	enum {
		VIEW_ID = 1
	};

	/* m_viewFlags' bits */
	enum {
		FLAG_INITIALIZING = 0x100,
		FLAG_INITIALIZED = 0x200
	};

	typedef ValueBox<MailtoParser> LaunchParam;

	RootView();
	virtual ~RootView();

	virtual uint32_t GetViewId() const { return VIEW_ID; }
	virtual int32_t OnEvent(paf::intrusive_ptr<MailEvent> event);
	virtual int32_t Do(int32_t type, paf::ui::Handler *handler, paf::ui::Event *ev);
	virtual int32_t OnOpen(uint32_t prevViewId, int64_t param,
			       paf::intrusive_ptr<paf::common::RefObj> data);
	virtual void OnOpenDone();
	virtual int32_t OnClose(uint32_t nextViewId);
	virtual paf::intrusive_ptr<ViewTransition> CreateTransition(uint32_t fromId,
								    uint32_t toId);

	void ShowSavingDialog(bool show);
	paf::IDParam GetProgressDialogId() const { return m_progressDialogId; }

private:
	void RemoveEmptyGroup();
	void StartNewMessage(paf::intrusive_ptr<LaunchParam> param);
	bool CanLaunch(paf::intrusive_ptr<LaunchParam> param);
	int32_t ProcessLaunchParam(int32_t *command, bool isRunning);

	paf::IDParam m_busyDialogId;				/* +0x1C */
	paf::IDParam m_progressDialogId;			/* +0x2C */
	paf::intrusive_ptr<LaunchParam> m_pendingLaunch;	/* +0x3C */
};

} /* namespace mail */

#endif /* VSH_APP_MAIL_MAILCLIENTS_VIEW_ROOT_VIEW_H */
