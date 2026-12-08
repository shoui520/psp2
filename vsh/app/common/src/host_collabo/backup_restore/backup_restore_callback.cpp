/*
 * backup_restore_callback.cpp: the white list's callbacks (0x81008764-0x81008CB8): the registry is
 * backed up as a text dump in ur0:tmp/registry, and ur0:shell's app.db is fixed up after a restore.
 */
#include <stddef.h>
#include <scetypes.h>
#include <regmgr/regmgr.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/string>
#include <kernel/iofilemgr.h>
#include <file/localfile.h>
#include <dbutil/connection.h>

/* first: its imports are extern "C", which the shell's headers' declarations then keep */
#include "backup_restore_internal.h"

#include <livespace_db/livespace_db_internal.h>
#include <dbsetup/dbsetup_internal.h>

#define BACKUP_REGISTRY_DIR		"ur0:tmp/registry"
#define BACKUP_REGISTRY_BACKUP_FILE	BACKUP_REGISTRY_DIR "/registryBackup.txt"
#define BACKUP_REGISTRY_CURRENT_FILE	BACKUP_REGISTRY_DIR "/registryCurrent.txt"

/* the home screen's database, and the file telling SceLsdb what happened to it */
#define BACKUP_APP_DB_PATH		"ur0:shell/db/app.db"
#define BACKUP_APP_DB_ERROR_PATH	"ur0:shell/db/app.db-err"
#define BACKUP_APP_DB_OPEN_FLAGS	2
/* tbl_config: the memory card ID the database belongs to */
#define BACKUP_APP_DB_CONFIG_MID	1

int backupRegistryBefore(bool *abort)
{
	int mode = 0;
	int ret;

	BACKUP_RESTORE_ASSERT(abort != NULL);
	*abort = true;
	ret = mkDirs(BACKUP_REGISTRY_DIR);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	ret = backupRestoreGetRegistryBackupMode(&mode);
	if (ret != 0)
		return ret;
	ret = sceRegMgrDbBackup(BACKUP_REGISTRY_BACKUP_FILE, mode);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	*abort = false;
	return 0;
}

int backupRegistryFinal(bool *abort, int result)
{
	int ret;

	(void)result;
	BACKUP_RESTORE_ASSERT(abort != NULL);
	*abort = false;
	ret = rmDir(BACKUP_REGISTRY_DIR);
	if (ret != 0)
		return ret;
	*abort = false;
	return 0;
}

/* the registry as it is before the restore */
int restoreRegistryBefore(int attr)
{
	int mode = 0;
	int ret;

	(void)attr;
	ret = backupRestoreGetRegistryBackupMode(&mode);
	if (ret == 0) {
		ret = sceRegMgrDbBackup(BACKUP_REGISTRY_CURRENT_FILE, mode);
		if (ret != 0)
			BACKUP_RESTORE_PRINT_ERROR();
	}
	return ret;
}

int restoreRegistryFinal(int attr, int result)
{
	int ret;

	(void)attr;
	if (result == 0) {
		ret = sceRegMgrDbRestore(BACKUP_REGISTRY_BACKUP_FILE);
		if (ret != 0) {
			BACKUP_RESTORE_PRINT_ERROR();
			return ret;
		}
	}
	ret = rmDir(BACKUP_REGISTRY_DIR);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	return 0;
}

/* a restored ur0:shell: the home screen's database is rebuilt at the next boot, and its
 * memory card ID and id.dat are this console's */
/* a restored shell gets a new machine and device ID; the database's MID follows */
static int writeNewConsoleIds(void)
{
	ShellActivationInfo info;

	shellIdDatGenerateMid(&info.mid);
	shellIdDatGenerateDid(&info.did);
	int err = shellIdDatWrite(&info, ID_DAT_FIELD_MID | ID_DAT_FIELD_DID, 1, NULL);
	if (err != 0)
		return err;

	dbutil::Connection connection;
	paf::string dbPath(BACKUP_APP_DB_PATH);

	err = connection.Open(dbPath, BACKUP_APP_DB_OPEN_FLAGS);
	if (err != 0)
		return err;
	return dbConfigSetString(&connection, BACKUP_APP_DB_CONFIG_MID, &info.mid);
}

int restoreShellFinal(int attr, int result)
{
	paf::string errorPath(BACKUP_APP_DB_ERROR_PATH);
	int ret = 0;
	int err;

	(void)attr;
	if (result != 0 || paf::LocalFile::Exists(BACKUP_APP_DB_PATH) != true)
		return ret;
	paf::common::SharedPtr<paf::File> file = paf::LocalFile::Open(errorPath.c_str(),
		SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 6, NULL);
	if (file.get() == NULL || !file->IsOpened())
		return LSDB_ERROR_DATABASE;
	int status = LSDB_ERROR_UPDATED;
	if (file->Write(&status, sizeof(status)) != sizeof(status)) {
		ret = LSDB_ERROR_DATABASE;
		BACKUP_RESTORE_PRINT_ERROR();
	}
	file->Close();
	err = writeNewConsoleIds();
	if (err != 0)
		return ret;
	return ret;
}
