/*
 * SceDbRecoveryPlugin: the order of the plugin's tasks.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/new>
#include <dbsetup/dbsetup_internal.h>
#include <livespace_db/lsdb_keys.h>
#include "dbrecovery_plugin.h"
#include "dbrecovery_job.h"

using namespace paf;

void dbRecoverySequenceInit(Plugin *plugin, bool restoreFailed, int tasks)
{
	dbRecoverySetContext(plugin, restoreFailed, tasks);
	dbRecoveryCreateJobQueue();
}

static void onCardTaskDone(int result);
static void onDatabaseTaskDone(int result);
static void onRecoverJobDone(int dialogId, DbRecoveryTaskCallback *callback);

/* starts the first of the tasks; with none left, the plugin unloads */
static void runTasks(int tasks)
{
	if ((tasks & DBRECOVERY_TASK_CARD_INVALID) != 0) {
		dbRecoveryTaskCardInvalid(onCardTaskDone);
	} else if ((tasks & DBRECOVERY_TASK_INTERNAL_CARD) != 0) {
		dbRecoveryTaskInternalCard(onCardTaskDone, (tasks & DBRECOVERY_TASK_INTERNAL_CARD_BOUND) != 0);
	} else if ((tasks & DBRECOVERY_TASK_INTERNAL_CARD_BOUND) != 0) {
		dbRecoveryTaskInternalCardBound(onCardTaskDone);
	} else if ((tasks & DBRECOVERY_TASK_UNBOUND_SYSTEM) != 0) {
		dbRecoveryTaskUnboundSystem(onCardTaskDone);
	} else if ((tasks & DBRECOVERY_TASK_ACCOUNT_MISMATCH) != 0) {
		dbRecoveryTaskAccountMismatch(onCardTaskDone);
	} else if ((tasks & DBRECOVERY_TASK_DEVICE_MISMATCH) != 0) {
		dbRecoveryTaskDeviceMismatch(onCardTaskDone);
	} else if ((tasks & DBRECOVERY_TASK_FW_TOO_OLD) != 0) {
		dbRecoveryTaskFwTooOld(onCardTaskDone);
	} else if ((tasks & DBRECOVERY_TASK_CARD_MOVE) != 0) {
		dbRecoveryTaskCardMove(onDatabaseTaskDone, dbRecoveryIsRestoreFailed());
	} else if ((tasks & DBRECOVERY_TASK_DB_RESET) != 0) {
		dbRecoveryTaskDbReset(onDatabaseTaskDone, dbRecoveryIsRestoreFailed());
	} else if ((tasks & DBRECOVERY_TASK_DB_RESTORE) != 0) {
		dbRecoveryTaskDbRestore(onDatabaseTaskDone, dbRecoveryIsRestoreFailed());
	} else if ((tasks & DBRECOVERY_TASK_DB_REBUILD) != 0) {
		dbRecoveryTaskDbRebuild(onDatabaseTaskDone, dbRecoveryIsRestoreFailed());
	} else if ((tasks & DBRECOVERY_TASK_DB_UPDATE) != 0) {
		dbRecoveryTaskDbUpdate(onDatabaseTaskDone, dbRecoveryIsRestoreFailed());
	} else if ((tasks & DBRECOVERY_TASK_RECOVER) != 0) {
		bool restoreFailed = dbRecoveryIsRestoreFailed();
		DbRecoveryRecoverJob::DoneCallback *done = onRecoverJobDone;
		common::SharedPtr<job::JobItem> item(
			new DbRecoveryRecoverJob(restoreFailed, done, NULL, -1));

		dbRecoveryGetJobQueue()->Enqueue(item);
	} else {
		Plugin::UnloadAsync(dbRecoveryGetPlugin(), NULL, 0);
	}
}

void dbRecoverySequenceStart(void)
{
	runTasks(dbRecoveryGetTasks());
}

void dbRecoverySequenceStopped(void)
{
}

void dbRecoverySequenceExit(void)
{
	dbRecoveryDestroyJobQueue();
}

static void onDatabaseTaskDone(int result)
{
	Plugin::UnloadAsync(dbRecoveryGetPlugin(), NULL, 0);
}

static void onRecoverJobDone(int dialogId, DbRecoveryTaskCallback *callback)
{
	Plugin::UnloadAsync(dbRecoveryGetPlugin(), NULL, 0);
}

/* the memory card's tasks are done: its database's, if the card is another now */
static void onCardTaskDone(int result)
{
	int tasks = dbRecoveryGetTasks() & ~DBRECOVERY_TASK_CARD_MASK;

	if (result == (int)DBRECOVERY_ERROR_CARD_REMOVED)
		IdDatStateManager::Instance()->ClearCardMid();
	if (IdDatStateManager::Instance()->IsMemoryCardChanged())
		tasks |= DBRECOVERY_TASK_DB_REBUILD;
	dbRecoverySetTasks(tasks);
	if (tasks != 0)
		runTasks(tasks);
	else
		Plugin::UnloadAsync(dbRecoveryGetPlugin(), NULL, 0);
}
