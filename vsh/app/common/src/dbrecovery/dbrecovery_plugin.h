/*
 * SceDbRecoveryPlugin: declarations shared by the plugin's files.
 */
#ifndef DBRECOVERY_PLUGIN_H
#define DBRECOVERY_PLUGIN_H

#include <scetypes.h>
#include <plugin.h>
#include <job/job.h>
#include <common/shared_ptr.h>

/*
 * What there is to do. The memory card's tasks are IdDatStateManager's results; the
 * database's are told from the error file and from SceLsdb's state.
 */
#define DBRECOVERY_TASK_UNBOUND_SYSTEM		0x00000001
#define DBRECOVERY_TASK_ACCOUNT_MISMATCH	0x00000002
#define DBRECOVERY_TASK_DEVICE_MISMATCH		0x00000004
#define DBRECOVERY_TASK_FW_TOO_OLD		0x00000008
#define DBRECOVERY_TASK_CARD_INVALID		0x00000010
#define DBRECOVERY_TASK_INTERNAL_CARD		0x00000100
#define DBRECOVERY_TASK_INTERNAL_CARD_BOUND	0x00000200
#define DBRECOVERY_TASK_DB_RESET		0x00010000
#define DBRECOVERY_TASK_CARD_MOVE		0x00020000
#define DBRECOVERY_TASK_DB_RESTORE		0x00040000
#define DBRECOVERY_TASK_DB_REBUILD		0x00080000
#define DBRECOVERY_TASK_DB_UPDATE		0x00100000
#define DBRECOVERY_TASK_RECOVER			0x00200000
/* the memory card's tasks, which are done together */
#define DBRECOVERY_TASK_CARD_MASK		0x0000031F

#define DBRECOVERY_TASK_RESTORE_ERROR		DBRECOVERY_TASK_DB_RESTORE
#define DBRECOVERY_TASK_REBUILD_ERROR		(DBRECOVERY_TASK_DB_RESTORE | DBRECOVERY_TASK_DB_RESET)
#define DBRECOVERY_TASK_ID_DAT_MISMATCH		DBRECOVERY_TASK_DB_REBUILD

/* a memory card task's result, when its card was taken out */
#define DBRECOVERY_ERROR_CARD_REMOVED		0x80105E03

/* the bits of the error file (dbRecoveryReadErrorFile) */
#define DBRECOVERY_ERROR_RESTORE		0x001
#define DBRECOVERY_ERROR_ID_DAT			0x100
#define DBRECOVERY_ERROR_REBUILD		0x200

class DbRecoveryOwner;
class CommonGuiLayoutDialogParam;
class CommonGuiMessageDialogParam;
class CommonGuiListDialogParam;

typedef void (*DbRecoveryFinishCallback)(void);
typedef void (*DbRecoveryCloseCallback)(int result);

/* the functions the plugin gives the shell (interface 1) */
struct DbRecoveryPluginInterface {
	void (*ShowDialogs)(void);
	void (*SetFinishCallback)(DbRecoveryFinishCallback callback);
	int (*GetCardState)(void);
	void (*SetOwner)(const paf::common::SharedPtr<DbRecoveryOwner> *owner);
	paf::common::SharedPtr<DbRecoveryOwner> *(*GetOwner)(void);
};

/* dbrecovery_plugin.cpp */
void dbRecoveryPluginSetParam(paf::Plugin::InitParam2 *param);
void dbRecoveryPluginInit(paf::Plugin *plugin);
void dbRecoveryPluginStart(paf::Plugin *plugin);
void dbRecoveryPluginStop(paf::Plugin *plugin);
void dbRecoveryPluginExit(paf::Plugin *plugin);

/* dbrecovery_context.cpp */
void dbRecoveryDiscardPendingDialogs(bool deleteHandlers);
void dbRecoverySetContext(paf::Plugin *plugin, bool restoreFailed, int tasks);
paf::Plugin *dbRecoveryGetPlugin(void);
bool dbRecoveryIsRestoreFailed(void);
int dbRecoveryGetTasks(void);
void dbRecoverySetTasks(int tasks);
void dbRecoverySetDialogsShown(bool shown);
void dbRecoveryCreateJobQueue(void);
void dbRecoveryDestroyJobQueue(void);
paf::job::JobQueue *dbRecoveryGetJobQueue(void);
void dbRecoveryShowPendingDialogs(void);
/* called with the ID of a dialog that was held back, once it is opened */
typedef void DbRecoveryDialogCallback(SceInt32 id);
int dbRecoveryOpenLayoutDialog(CommonGuiLayoutDialogParam *param, DbRecoveryDialogCallback *callback);
int dbRecoveryOpenListDialog(CommonGuiListDialogParam *param, DbRecoveryDialogCallback *callback);
SceUInt64 dbRecoveryGetTime(void);
paf::wstring dbRecoveryRemainingText(double done, double total, double startTime, double now);
int dbRecoveryUnlockShell(void);

/* what a task calls when it is done, with its result */
typedef void DbRecoveryTaskCallback(int result);

class ShellSysupchkParam;
/* sysupchk_plugin.cpp: starts the system software update the parameters ask for */
int sysupchkLaunchUpdater(const ShellSysupchkParam *param);

/* dbrecovery_dialog.cpp: the memory card's tasks */
void dbRecoveryTaskCardInvalid(DbRecoveryTaskCallback *callback);
void dbRecoveryTaskInternalCard(DbRecoveryTaskCallback *callback, bool bound);
void dbRecoveryTaskInternalCardBound(DbRecoveryTaskCallback *callback);
void dbRecoveryTaskUnboundSystem(DbRecoveryTaskCallback *callback);
void dbRecoveryTaskAccountMismatch(DbRecoveryTaskCallback *callback);
void dbRecoveryTaskDeviceMismatch(DbRecoveryTaskCallback *callback);
void dbRecoveryTaskFwTooOld(DbRecoveryTaskCallback *callback);

/* dbrecovery_database.cpp: the database's tasks */
void dbRecoveryTaskCardMove(DbRecoveryTaskCallback *callback, bool restoreFailed);
void dbRecoveryTaskDbReset(DbRecoveryTaskCallback *callback, bool restoreFailed);
void dbRecoveryTaskDbRestore(DbRecoveryTaskCallback *callback, bool restoreFailed);
void dbRecoveryTaskDbRebuild(DbRecoveryTaskCallback *callback, bool restoreFailed);
void dbRecoveryTaskDbUpdate(DbRecoveryTaskCallback *callback, bool restoreFailed);
void dbRecoveryFillLayoutParam(CommonGuiLayoutDialogParam *param, SceUInt32 textId);
void dbRecoveryFillMessageParam(CommonGuiMessageDialogParam *param, SceInt32 type, SceUInt32 textId);
void dbRecoveryFillListParam(CommonGuiListDialogParam *param, const SceUInt32 *textIds, SceUInt32 count);

/* dbrecovery_sequence.cpp */
void dbRecoverySequenceInit(paf::Plugin *plugin, bool restoreFailed, int tasks);
void dbRecoverySequenceStart(void);
void dbRecoverySequenceStopped(void);
void dbRecoverySequenceExit(void);

/* dbrecovery.cpp */
/* how far the recovery is (percent) */
float dbRecoveryGetProgress(void);
int dbRecoveryGetCardTasks(void);

/* dbrecovery_init_array.cpp */
void dbRecoveryRunInitArray(void);
void dbRecoveryRunFiniArray(void);

#endif /* DBRECOVERY_PLUGIN_H */
