/*
 * SceDbRecoveryPlugin: what the plugin's files share: the plugin, what there is to do, the
 * job queue and the dialogs on screen.
 */
#include <stddef.h>
#include <scetypes.h>
#include <kernel/processmgr.h>
#include <std/new>
#include <std/stdio.h>
#include <std/string>
#include <std/vector>
#include <versatileparam/idparam.h>
#include <common/char_encoding.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <shell_svc/shell_util.h>
#include <plugins.h>
#include "dbrecovery_plugin.h"

PAF_VECTOR_NOINLINE_PUSH_BACK(CommonGuiListDialogItem, paf::allocator<CommonGuiListDialogItem>)

using namespace paf;

#define JOB_QUEUE_PRIORITY	229
#define JOB_QUEUE_STACK_SIZE	0x8000

/* "%s seconds left" and "%s minutes left" */
#define MSG_SECONDS_LEFT	0x95954687
#define MSG_MINUTES_LEFT	0x1F2827C8
/* from how many seconds the time left is shown in minutes */
#define MINUTES_FROM		120

/* what the plugin's files share; the dialogs still held back go with it */
struct DbRecoveryContext {
	DbRecoveryContext()
		: jobQueue(NULL), plugin(NULL), restoreFailed(false), tasks(0), dialogsShown(true),
		  layoutParam(NULL), listParam(NULL), dialogCallback(NULL)
	{
	}

	~DbRecoveryContext()
	{
		dbRecoveryDiscardPendingDialogs(true);
	}

	job::JobQueue *jobQueue;
	Plugin *plugin;
	bool restoreFailed;
	int tasks;
	/* dialogs are opened at once; until then the last one asked for is kept */
	bool dialogsShown;
	CommonGuiLayoutDialogParam *layoutParam;
	CommonGuiListDialogParam *listParam;
	DbRecoveryDialogCallback *dialogCallback;
};

static DbRecoveryContext s_context;

/* drops the dialogs held back; their handlers too, unless the library has taken them over */
void dbRecoveryDiscardPendingDialogs(bool deleteHandlers)
{
	if (s_context.layoutParam != NULL) {
		if (deleteHandlers) {
			if (s_context.layoutParam->handler != NULL)
				delete s_context.layoutParam->handler;
			if (s_context.layoutParam->openHandler != NULL)
				delete s_context.layoutParam->openHandler;
			if (s_context.layoutParam->updateHandler != NULL)
				delete s_context.layoutParam->updateHandler;
		}
		delete s_context.layoutParam;
		s_context.layoutParam = NULL;
	}
	if (s_context.listParam != NULL) {
		if (deleteHandlers) {
			if (s_context.listParam->handler != NULL)
				delete s_context.listParam->handler;
		}
		delete s_context.listParam;
		s_context.listParam = NULL;
	}
}

void dbRecoverySetContext(Plugin *plugin, bool restoreFailed, int tasks)
{
	s_context.plugin = plugin;
	s_context.restoreFailed = restoreFailed;
	s_context.tasks = tasks;
}

Plugin *dbRecoveryGetPlugin(void)
{
	return s_context.plugin;
}

bool dbRecoveryIsRestoreFailed(void)
{
	return s_context.restoreFailed;
}

int dbRecoveryGetTasks(void)
{
	return s_context.tasks;
}

void dbRecoverySetTasks(int tasks)
{
	s_context.tasks = tasks;
}

void dbRecoverySetDialogsShown(bool shown)
{
	s_context.dialogsShown = shown;
}

void dbRecoveryCreateJobQueue(void)
{
	job::JobQueue::Option option;

	option.stackSize = JOB_QUEUE_STACK_SIZE;
	option.priority = JOB_QUEUE_PRIORITY;
	s_context.jobQueue = new job::JobQueue("SceDbRecovery", &option);
}

void dbRecoveryDestroyJobQueue(void)
{
	delete s_context.jobQueue;
	s_context.jobQueue = NULL;
}

job::JobQueue *dbRecoveryGetJobQueue(void)
{
	return s_context.jobQueue;
}

/* a dialog with the plugin's layout: its text */
void dbRecoveryFillLayoutParam(CommonGuiLayoutDialogParam *param, SceUInt32 textId)
{
	Plugin *plugin = s_context.plugin;

	param->resourcePlugin = plugin;
	param->priority = plugin->m_draw_priority;
	if (textId != 0)
		param->text = plugin->GetString(IDParam(textId));
}

/* a message dialog of the given type: its text */
void dbRecoveryFillMessageParam(CommonGuiMessageDialogParam *param, SceInt32 type, SceUInt32 textId)
{
	Plugin *plugin = s_context.plugin;

	param->resourcePlugin = plugin;
	param->priority = plugin->m_draw_priority;
	param->type = type;
	if (textId != 0)
		param->title.format = plugin->GetString(IDParam(textId));
}

/* a list dialog with an OK button: a line for each text, all but the first with a mark */
void dbRecoveryFillListParam(CommonGuiListDialogParam *param, const SceUInt32 *textIds, SceUInt32 count)
{
	param->resourcePlugin = s_context.plugin;
	param->priority = s_context.plugin->m_draw_priority;
	param->type = 1;
	for (SceUInt32 i = 0; i < count; i++) {
		param->items.push_back(CommonGuiListDialogItem());
		param->items.back().text = s_context.plugin->GetString(IDParam(textIds[i]));
		if (i == 0)
			param->items.back().mark = false;
	}
}

/* opens the dialog, or keeps a copy of it until dialogs are shown: its ID, or -1 */
int dbRecoveryOpenLayoutDialog(CommonGuiLayoutDialogParam *param, DbRecoveryDialogCallback *callback)
{
	if (s_context.dialogsShown)
		return SceCommonGuiDialog_CCFCD9A6(param);
	dbRecoveryDiscardPendingDialogs(true);
	s_context.layoutParam = new CommonGuiLayoutDialogParam(*param);
	s_context.dialogCallback = callback;
	return -1;
}

int dbRecoveryOpenListDialog(CommonGuiListDialogParam *param, DbRecoveryDialogCallback *callback)
{
	if (s_context.dialogsShown)
		return SceCommonGuiDialog_F3D37CAE(param);
	dbRecoveryDiscardPendingDialogs(true);
	s_context.listParam = new CommonGuiListDialogParam(*param);
	s_context.dialogCallback = callback;
	return -1;
}

/* opens the dialogs that were held back, and tells who asked for the last one its ID */
void dbRecoveryShowPendingDialogs(void)
{
	SceInt32 id = -1;

	if (s_context.layoutParam != NULL)
		id = SceCommonGuiDialog_CCFCD9A6(s_context.layoutParam);
	if (s_context.listParam != NULL)
		id = SceCommonGuiDialog_F3D37CAE(s_context.listParam);
	dbRecoveryDiscardPendingDialogs(false);
	if (id >= 0 && s_context.dialogCallback != NULL)
		s_context.dialogCallback(id);
}

SceUInt64 dbRecoveryGetTime(void)
{
	return sceKernelGetProcessTimeWide();
}

/*
 * The time left as a text: what the part done took so far, scaled to the part still to do
 * (the times are in microseconds).
 */
wstring dbRecoveryRemainingText(double done, double total, double startTime, double now)
{
	SceUInt64 seconds = (SceUInt64)((total / done - 1.0) * (now - startTime)) / 1000000 + 1;
	Plugin *plugin = s_context.plugin;

	if (seconds < MINUTES_FROM) {
		IDParam id(MSG_SECONDS_LEFT);
		const wchar_t *format = plugin->GetString(id);
		char number[64];

		sce_paf_snprintf(number, sizeof(number), "%i", (int)seconds);

		string utf8(number);
		wstring wide;

		common::Utf8ToUtf16(utf8, &wide, 0);
		return shellFormatText(format, wide.c_str());
	} else {
		IDParam id(MSG_MINUTES_LEFT);
		const wchar_t *format = plugin->GetString(id);
		char number[64];

		sce_paf_snprintf(number, sizeof(number), "%i", (int)(seconds / 60) + 1);

		string utf8(number);
		wstring wide;

		common::Utf8ToUtf16(utf8, &wide, 0);
		return shellFormatText(format, wide.c_str());
	}
}

/* lets the PS button and the power button work again */
int dbRecoveryUnlockShell(void)
{
	return SceShellUtil_636544FB(0);
}
