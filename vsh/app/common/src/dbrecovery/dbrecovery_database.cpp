/*
 * SceDbRecoveryPlugin: the database's tasks. Each shows a dialog and has the plugin's queue
 * recover the database behind it.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/new>
#include <common/shared_ptr.h>
#include <versatileparam/idparam.h>
#include <widget/w_dialog.h>
#include <widget/w_progress_bar.h>
#include <plugins.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "dbrecovery_plugin.h"
#include "dbrecovery_job.h"

using namespace paf;

/* the dialogs' texts */
#define MSG_RECOVER_REBUILD		0xBD7F478E
#define MSG_RECOVER_RESTORE		0x1B0393B9
#define MSG_RESET_NOTICE		0x4372F3E5
#define MSG_DB_UPDATE			0x632B6733
#define MSG_REBUILD_NOTICE_LINE1	0x57D86071
#define MSG_REBUILD_NOTICE_LINE2	0xEEFD752A

/* the notice of a reset closes by itself after this long (milliseconds) */
#define RESET_NOTICE_TIME		5000.0f
/* the result the notice closes with */
#define BUTTON_OK			2

/* the remaining time is shown once the recovery is this far (percent) */
#define RECOVER_TIME_SHOWN_FROM		2.0f

static void showRecoverProgress(DbRecoveryTaskCallback *callback, bool restoreFailed, SceUInt32 textId);
static void onResetTimeout(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);
static void onResetDialogOpened(SceInt32 id);
static void onRecoverDialogOpened(SceInt32 id);
static void onRecoverDone(int dialogId, DbRecoveryTaskCallback *callback);

/* a notice closes: the database is restored, or rebuilt, behind a dialog with the progress */
class RecoverNoticeHandler : public CommonGuiDialogHandler {
public:
	RecoverNoticeHandler(DbRecoveryTaskCallback *callback, bool restoreFailed, bool restore)
		: m_callback(callback), m_restoreFailed(restoreFailed), m_restore(restore)
	{
	}

	virtual void operator()(SceInt32 id, SceInt32 button)
	{
		SceCommonGuiDialog_BC311DC0(id);
		if (m_restore)
			showRecoverProgress(m_callback, m_restoreFailed, MSG_RECOVER_RESTORE);
		else
			showRecoverProgress(m_callback, m_restoreFailed, MSG_RECOVER_REBUILD);
	}

	DbRecoveryTaskCallback *m_callback;
	bool m_restoreFailed;
	bool m_restore;
};

/* shows how far the recovery is, and once it is under way how long it will take */
class RecoverUpdateHandler : public CommonGuiLayoutDialogOpenHandler {
public:
	RecoverUpdateHandler()
		: m_bar(NULL), m_barLabel(NULL), m_timeLabel(NULL), m_shown(0.0f),
		  m_startTime(dbRecoveryGetTime())
	{
	}

	virtual void operator()(SceInt32 id);

	ui::ProgressBar *m_bar;
	ui::Widget *m_barLabel;
	ui::Widget *m_timeLabel;
	float m_shown;
	SceUInt64 m_startTime;
};

/* the recovery's dialog opens: the bar has no label, and there is no cancel button */
class RecoverOpenHandler : public CommonGuiLayoutDialogOpenHandler {
public:
	virtual void operator()(SceInt32 id);
};

/* opens the dialog, and has the queue recover the database */
static void startRecover(DbRecoveryTaskCallback *callback, CommonGuiLayoutDialogParam *param,
			 bool restoreFailed)
{
	int id = dbRecoveryOpenLayoutDialog(param, onRecoverDialogOpened);
	common::SharedPtr<job::JobItem> item(
		new DbRecoveryRecoverJob(restoreFailed, onRecoverDone, callback, id));

	dbRecoveryGetJobQueue()->Enqueue(item);
}

static void showRecoverProgress(DbRecoveryTaskCallback *callback, bool restoreFailed, SceUInt32 textId)
{
	CommonGuiLayoutDialogParam param;

	dbRecoveryFillLayoutParam(&param, textId);
	param.waitTransition = true;
	param.layout = SceCommonGuiDialog_25BD4084;
	param.updateHandler = new RecoverUpdateHandler;
	param.openHandler = new RecoverOpenHandler;
	startRecover(callback, &param, restoreFailed);
}

/* rebuilds the database */
void dbRecoveryTaskDbRebuild(DbRecoveryTaskCallback *callback, bool restoreFailed)
{
	showRecoverProgress(callback, restoreFailed, MSG_RECOVER_REBUILD);
}

/* restores the database */
void dbRecoveryTaskDbRestore(DbRecoveryTaskCallback *callback, bool restoreFailed)
{
	showRecoverProgress(callback, restoreFailed, MSG_RECOVER_RESTORE);
}

/* tells that the database is restored, for a while or until OK, then restores it */
void dbRecoveryTaskDbReset(DbRecoveryTaskCallback *callback, bool restoreFailed)
{
	CommonGuiLayoutDialogParam param;

	dbRecoveryFillLayoutParam(&param, MSG_RESET_NOTICE);
	param.handler = new RecoverNoticeHandler(callback, restoreFailed, true);

	int id = dbRecoveryOpenLayoutDialog(&param, onResetDialogOpened);

	if (id < 0)
		return;
	SceCommonGuiDialog_8947FC23(id, 12)->SetTimeoutEvent(0, RESET_NOTICE_TIME, onResetTimeout,
							       (void *)id);
}

/* updates the database behind the small waiting dialog */
void dbRecoveryTaskDbUpdate(DbRecoveryTaskCallback *callback, bool restoreFailed)
{
	CommonGuiLayoutDialogParam param;

	dbRecoveryFillLayoutParam(&param, MSG_DB_UPDATE);
	param.waitTransition = true;
	param.layout = SceCommonGuiDialog_2A68B4A4;
	startRecover(callback, &param, restoreFailed);
}

/* tells in two lines that the database is rebuilt, then rebuilds it */
void dbRecoveryTaskCardMove(DbRecoveryTaskCallback *callback, bool restoreFailed)
{
	/* the fields' defaults alone: the plugin sets no colours of the list dialog's */
	CommonGuiListDialogParam param(false);
	SceUInt32 textIds[] = { MSG_REBUILD_NOTICE_LINE1, MSG_REBUILD_NOTICE_LINE2 };

	dbRecoveryFillListParam(&param, textIds, 2);
	param.handler = new RecoverNoticeHandler(callback, restoreFailed, false);
	if (dbRecoveryOpenListDialog(&param, NULL) < 0)
		return;
}

void RecoverUpdateHandler::operator()(SceInt32 id)
{
	if (m_bar == NULL) {
		m_bar = (ui::ProgressBar *)SceCommonGuiDialog_8947FC23(id, 18);
		m_timeLabel = SceCommonGuiDialog_8947FC23(id, 19);
	}
	if (m_bar != NULL) {
		float progress = dbRecoveryGetProgress();

		if (m_shown != progress) {
			if (progress > RECOVER_TIME_SHOWN_FROM) {
				m_timeLabel->SetString(dbRecoveryRemainingText(
					(double)progress, 100.0, (double)m_startTime,
					(double)dbRecoveryGetTime()));
			}
			m_bar->SetValue(progress, true);
			m_shown = progress;
		}
	}
}

void RecoverOpenHandler::operator()(SceInt32 id)
{
	ui::ProgressBar *bar = (ui::ProgressBar *)SceCommonGuiDialog_8947FC23(id, 18);

	bar->SetLabelMode(ui::ProgressBar::LABEL_MODE_MANUAL);
	bar->GetLabelWidget()->Hide(0xff, NULL, NULL, 0.0f);

	ui::Widget *cancel = SceCommonGuiDialog_8947FC23(id, 12);

	if (cancel != NULL)
		cancel->Hide(0xff, NULL, NULL, 0.0f);
}

/* the notice was up long enough: it closes as OK does */
static void onResetTimeout(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	SceCommonGuiDialog_01702008((int)userdata, BUTTON_OK);
}

/* the notice was held back, and is opened now */
static void onResetDialogOpened(SceInt32 id)
{
	SceCommonGuiDialog_8947FC23(id, 12)->SetTimeoutEvent(0, RESET_NOTICE_TIME, onResetTimeout,
							       (void *)id);
}

/* the recovery's dialog was held back, and is opened now: the job closes it */
static void onRecoverDialogOpened(SceInt32 id)
{
	if (g_dbRecoveryRecoverJob != NULL)
		g_dbRecoveryRecoverJob->m_dialogId = id;
}

/* the recovery is done: its dialog closes, or is never shown, and the task is done */
static void onRecoverDone(int dialogId, DbRecoveryTaskCallback *callback)
{
	if (dialogId < 0)
		dbRecoveryDiscardPendingDialogs(true);
	else
		SceCommonGuiDialog_BC311DC0(dialogId);
	if (callback != NULL)
		callback(0);
}
