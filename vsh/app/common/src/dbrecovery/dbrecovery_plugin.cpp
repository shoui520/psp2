/*
 * SceDbRecoveryPlugin: the PAF plugin's lifecycle hooks and the interface it gives the shell.
 */
#include <stddef.h>
#include <scetypes.h>
#include <module/module.h>
#include "../../../shell/src/livespace_db/lsdb_keys.h"
#include <std/string>
#include "../../../shell/src/dbsetup/dbsetup_internal.h"
#include "dbrecovery_plugin.h"

using namespace paf;

static void pluginShowDialogs(void);
static void pluginSetFinishCallback(DbRecoveryFinishCallback callback);
static int pluginGetCardState(void);
static void pluginSetOwner(const common::SharedPtr<DbRecoveryOwner> *owner);
static common::SharedPtr<DbRecoveryOwner> *pluginGetOwner(void);

static DbRecoveryFinishCallback s_finishCallback = NULL;

static DbRecoveryPluginInterface s_pluginInterface = {
	pluginShowDialogs,
	pluginSetFinishCallback,
	pluginGetCardState,
	pluginSetOwner,
	pluginGetOwner
};

static common::SharedPtr<DbRecoveryOwner> s_owner;

void dbRecoveryPluginSetParam(Plugin::InitParam2 *param)
{
}

void dbRecoveryPluginInit(Plugin *plugin)
{
	bool restoreFailed = false;
	unsigned int error = 0;
	int tasks = 0;

	if (dbRecoveryReadErrorFile(&error) == 0)
		restoreFailed = (error & DBRECOVERY_ERROR_RESTORE) != 0;
	if ((error & DBRECOVERY_ERROR_RESTORE) != 0)
		tasks = DBRECOVERY_TASK_RESTORE_ERROR;
	else if ((error & DBRECOVERY_ERROR_REBUILD) != 0)
		tasks = DBRECOVERY_TASK_REBUILD_ERROR;
	else if ((error & DBRECOVERY_ERROR_ID_DAT) != 0)
		tasks = DBRECOVERY_TASK_ID_DAT_MISMATCH;
	dbRecoverySequenceInit(plugin, restoreFailed, tasks | dbRecoveryGetCardTasks());
	plugin->SetInterface(1, &s_pluginInterface);
	if ((int)plugin->GetArg("state", NULL) == 1)
		dbRecoverySetDialogsShown(false);
}

void dbRecoveryPluginStart(Plugin *plugin)
{
	dbRecoverySequenceStart();
}

void dbRecoveryPluginStop(Plugin *plugin)
{
	if (s_finishCallback != NULL)
		s_finishCallback();
	dbRecoverySequenceStopped();
	s_finishCallback = NULL;
	s_owner.reset();
}

void dbRecoveryPluginExit(Plugin *plugin)
{
	dbRecoverySequenceExit();
}

static void pluginShowDialogs(void)
{
	dbRecoverySetDialogsShown(true);
	dbRecoveryShowPendingDialogs();
}

static void pluginSetFinishCallback(DbRecoveryFinishCallback callback)
{
	s_finishCallback = callback;
}

static int pluginGetCardState(void)
{
	return DbCheckGetMemoryCardStatus();
}

static void pluginSetOwner(const common::SharedPtr<DbRecoveryOwner> *owner)
{
	s_owner = *owner;
}

static common::SharedPtr<DbRecoveryOwner> *pluginGetOwner(void)
{
	return &s_owner;
}
