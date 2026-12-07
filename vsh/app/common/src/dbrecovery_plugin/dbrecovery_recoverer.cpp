/*
 * SceDbRecoveryPlugin: what the recoverers of all databases share.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <std/stdio.h>
#include <std/string>
#include <db_check.h>
#include <sqlite3.h>
#include <dbutil/connection.h>
#include <dbutil/statement.h>
#include <dbsetup/dbsetup_internal.h>
#include "dbrecovery_recoverer.h"

#define DBRECOVERY_ERR_INVALID_ARG	-2146411007	/* 0x80105E01 */

/* DbCheckOpen: how the initial image is copied, and the mode of the folders made for it */
#define DB_RECREATE_COPY_FLAGS		6
#define DB_RECREATE_DIR_MODE		262

int DbRecoverer::IsMarked(bool *outMarked)
{
	char path[129];
	int marked = 0;
	int corrupt = 0;
	int reset = 0;

	*outMarked = false;
	sce_paf_memset(path, 0, sizeof(path));

	int ret = GetPath(path, sizeof(path));

	if (ret != 0)
		return ret;
	ret = DbCheckGetCorruptByPath(path, &marked, &corrupt, &reset);
	if (ret != 0)
		return ret;
	*outMarked = corrupt != 0 || marked != 0;
	m_marked = marked != 0;
	m_corrupt = corrupt != 0;
	m_reset = reset != 0;
	return 0;
}

int DbRecoverer::IsCorrupt(bool *outCorrupt)
{
	char path[129];
	int state = 0;
	int corrupt = 0;
	int marked = 0;
	int reset = 0;

	*outCorrupt = false;
	sce_paf_memset(path, 0, sizeof(path));

	int ret = GetPath(path, sizeof(path));

	if (ret != 0)
		return ret;
	if (m_corrupt == 1) {
		*outCorrupt = true;
		return 0;
	}
	if (m_corrupt != DB_RECOVERER_NOT_KNOWN) {
		ret = DbCheckGetCorruptByPath(path, &marked, &corrupt, &reset);
		if (ret != 0)
			return ret;
		if (corrupt != 0) {
			*outCorrupt = true;
			return 0;
		}
		if (reset != 0) {
			*outCorrupt = false;
			return 0;
		}
	}
	if (m_reset == 1) {
		*outCorrupt = false;
		return 0;
	}
	ret = DbCheckIntegrityByPath(path, &state, NULL);
	*outCorrupt = state == DB_CHECK_STATE_CORRUPT;
	if (ret != 0)
		return ret;
	return 0;
}

int DbRecoverer::ClearMark()
{
	char path[129];

	sce_paf_memset(path, 0, sizeof(path));

	int ret = GetPath(path, sizeof(path));

	if (ret == 0)
		ret = DbCheckRemoveCorruptByPath(path);
	return ret;
}

int DbRecoverer::Recreate()
{
	DbCheckParam param;
	DbCheckResult result;

	param.id = m_dbId;
	param.path = NULL;
	param.initialPath = NULL;
	param.copyFlags = DB_RECREATE_COPY_FLAGS;
	param.dirMode = DB_RECREATE_DIR_MODE;
	param.optionalParam = 0;
	param.optionalFlags = 0;
	param.option = DB_CHECK_OPTION_REMOVE;
	return DbCheckOpen(&param, &result);
}

int DbRecoverer::NeedsUpgrade(int *outVersion)
{
	dbutil::Connection connection;
	dbutil::RefPtr<dbutil::Statement> statement;
	dbutil::Value version;
	char path[129];

	if (outVersion == NULL)
		return DBRECOVERY_ERR_INVALID_ARG;
	*outVersion = 0;
	sce_paf_memset(path, 0, sizeof(path));

	int ret = GetPath(path, sizeof(path));

	if (ret != 0)
		return ret;
	ret = connection.Open(paf::string(path), SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE);
	if (ret != 0)
		return ret;
	ret = connection.Prepare(paf::string("PRAGMA user_version"), &statement);
	if (ret < 0)
		return ret;
	ret = statement->Step(1);
	if (ret < 0)
		return ret;
	ret = statement->GetValue(0, &version);
	if (ret < 0)
		return ret;
	if (version.data.integer >= m_version)
		return 0;
	*outVersion = (int)version.data.integer;
	return 1;
}

int DbRecoverer::Upgrade(int version)
{
	dbutil::Connection connection;
	char sql[64];
	char path[129];

	sce_paf_memset(path, 0, sizeof(path));

	int ret = GetPath(path, sizeof(path));

	if (ret != 0)
		return ret;
	do {
		ret = connection.Open(paf::string(path), SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE);
		if (ret != 0)
			break;
		ret = connection.Execute(paf::string("PRAGMA journal_mode = OFF"), 0, NULL, NULL,
					 NULL, NULL);
		if (ret != 0)
			break;
		ret = connection.Begin(0);
		if (ret != 0)
			break;
		ret = Migrate(&connection, version, m_version);
		if (ret != 0)
			break;
		sce_paf_snprintf(sql, sizeof(sql), "PRAGMA user_version = %d", m_version);
		ret = connection.Execute(paf::string(sql), 0, NULL, NULL, NULL, NULL);
	} while (0);
	if (ret != 0)
		connection.Rollback();
	else
		ret = connection.Commit();
	return ret;
}

int DbRecoverer::GetPath(char *path, SceSize size)
{
	if (path != NULL && size != 0)
		return dbSetupResolvePath(m_dbId, path, size);
	return DBRECOVERY_ERR_INVALID_ARG;
}
