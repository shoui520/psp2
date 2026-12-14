/*
 * SceNpSnsFacebookDialogPlugin: FbDialogBase and FbDialogControllerBase.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <std/new>
#include <std/vector>
#include <math/using_vectormath/v4.h>
#include <plugin.h>
#include <job/job.h>
#include "fb_dialog_plugin.h"
#include "fb_dialog_job.h"
#include "fb_dialog_view_mgr.h"
#include "fb_dialog_controller.h"

using namespace paf;

/* FbDialogBase (vtable 0x81010F74) */
FbDialogBase::FbDialogBase()
	: m_aborting(0), m_finishCallback(NULL), m_children(), m_eventBus(),
	  m_viewMgr(NULL), m_jobMgr(NULL), m_jobQueue(NULL), m_result(0), m_internalResult(0)
{
}

FbDialogBase::~FbDialogBase()
{
	m_children.clear();
}

int FbDialogBase::AddChild(void *childPtr)
{
	FbComponent *child = (FbComponent *)childPtr;

	if (child == NULL)
		return FB_DIALOG_ERROR_INVALID_STATE;
	for (size_t i = 0; i < m_children.size(); ++i) {
		if (m_children[i] == child)
			return FB_DIALOG_ERROR_INVALID_STATE;
	}
	m_children.push_back(child);
	child->OnAttach(this);
	return 0;
}

int FbDialogBase::RemoveChild(void *childPtr)
{
	FbComponent *child = (FbComponent *)childPtr;

	for (vector<FbComponent *>::iterator it = m_children.begin(); it != m_children.end(); ++it) {
		if (*it == child) {
			child->OnDetach();
			m_children.erase(it);
			return 0;
		}
	}
	return FB_DIALOG_ERROR_INVALID_STATE;
}

int FbDialogBase::Start(const FbPluginStartParam *param, Plugin *plugin, FbDialogFinishCallback cb)
{
	(void)param;
	(void)plugin;
	(void)cb;
	return FB_DIALOG_ERROR_INVALID_STATE;
}

int FbDialogBase::Abort()
{
	return 0;
}

int FbDialogBase::WaitEnd()
{
	return 0;
}

int FbDialogBase::OnFinishTrigger()
{
	return FB_DIALOG_ERROR_INVALID_STATE;
}

int FbDialogBase::OnJobSyncDone()
{
	return FB_DIALOG_ERROR_INVALID_STATE;
}

int FbDialogBase::OnBgAction()
{
	return FB_DIALOG_ERROR_INVALID_STATE;
}

int FbDialogBase::OnLoginCancel()
{
	return FB_DIALOG_ERROR_INVALID_STATE;
}

int FbDialogBase::OnLoginSubmit(const FbAccountId *account, const char *password)
{
	(void)account;
	(void)password;
	return FB_DIALOG_ERROR_INVALID_STATE;
}

int FbDialogBase::OnConfirmBindCancel()
{
	return FB_DIALOG_ERROR_INVALID_STATE;
}

int FbDialogBase::OnConfirmBindAccept()
{
	return FB_DIALOG_ERROR_INVALID_STATE;
}

int FbDialogBase::OnInputCancel()
{
	return FB_DIALOG_ERROR_INVALID_STATE;
}

int FbDialogBase::OnInputSubmit(const FbAccountId *account, const char *password)
{
	(void)account;
	(void)password;
	return FB_DIALOG_ERROR_INVALID_STATE;
}

int FbDialogBase::OnPermissionCancel()
{
	return FB_DIALOG_ERROR_INVALID_STATE;
}

int FbDialogBase::OnPermissionAccept()
{
	return FB_DIALOG_ERROR_INVALID_STATE;
}

int FbDialogBase::OnWaitCancel()
{
	return FB_DIALOG_ERROR_INVALID_STATE;
}

int FbDialogBase::OnWaitClosed()
{
	return FB_DIALOG_ERROR_INVALID_STATE;
}

int FbDialogBase::OnErrorClosed(int error)
{
	(void)error;
	return FB_DIALOG_ERROR_INVALID_STATE;
}

int FbDialogBase::OnChatRestrictClosed()
{
	return FB_DIALOG_ERROR_INVALID_STATE;
}

int FbDialogBase::OnRetryAuthClosed(int step)
{
	(void)step;
	return FB_DIALOG_ERROR_INVALID_STATE;
}

int FbDialogBase::OnNoticeClosed()
{
	return FB_DIALOG_ERROR_INVALID_STATE;
}

int FbDialogBase::OnJobAuthCheckDone(int result, int signedIn, int chatAllowed)
{
	(void)result;
	(void)signedIn;
	(void)chatAllowed;
	return FB_DIALOG_ERROR_INVALID_STATE;
}

int FbDialogBase::OnJobBindDone(int result, int step)
{
	(void)result;
	(void)step;
	return FB_DIALOG_ERROR_INVALID_STATE;
}

int FbDialogBase::OnJobCheckPermissionsDone(int result, int needPerms)
{
	(void)result;
	(void)needPerms;
	return FB_DIALOG_ERROR_INVALID_STATE;
}

int FbDialogBase::OnJobGetAccessTokenDone(int result)
{
	(void)result;
	return FB_DIALOG_ERROR_INVALID_STATE;
}

int FbDialogBase::OnJobPostFeedDone(int result, int subResult)
{
	(void)result;
	(void)subResult;
	return FB_DIALOG_ERROR_INVALID_STATE;
}

int FbDialogBase::InitComponents(Plugin *plugin)
{
	job::JobQueue::Option opt;

	opt.numThreads = 1;
	opt.priority = 0;
	opt.stackSize = 0x4000;
	m_jobQueue = new job::JobQueue("SceFbDialogJobQueue", &opt);
	if (m_jobQueue == NULL)
		return FB_DIALOG_ERROR_NO_MEMORY;

	m_viewMgr = new FbViewManager(&m_eventBus, plugin);
	if (m_viewMgr == NULL)
		return FB_DIALOG_ERROR_NO_MEMORY;
	int ret = AddChild(m_viewMgr);

	if (ret < 0)
		return ret;

	m_jobMgr = new FbJobManager(&m_eventBus, m_jobQueue);
	if (m_jobMgr == NULL)
		return FB_DIALOG_ERROR_NO_MEMORY;
	return AddChild(m_jobMgr);
}

int FbDialogBase::TermComponents()
{
	if (m_jobQueue != NULL) {
		if (m_jobQueue->NumItems() != 0) {
			m_jobQueue->CancelAllItems();
			m_jobQueue->WaitEmpty();
		}
		delete m_jobQueue;
		m_jobQueue = NULL;
	}
	if (m_jobMgr != NULL) {
		RemoveChild(m_jobMgr);
		delete m_jobMgr;
		m_jobMgr = NULL;
	}
	if (m_viewMgr != NULL) {
		RemoveChild(m_viewMgr);
		delete m_viewMgr;
		m_viewMgr = NULL;
	}
	return 0;
}
