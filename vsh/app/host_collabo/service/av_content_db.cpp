/*
 * AvContentDb and static Collator sort-key helpers: manages AVContent.db
 * connection lifecycle, error reporting to SceDbrecoveryUtility, and
 * folder title_for_sort key generation.
 */
#include "host_collabo_service.h"

int AvContentDb::CreateConnection()
{
	m_connection = new dbutil::Connection();
	if (m_connection != NULL)
		return 0;
	return HOST_COLLABO_ERROR_NO_MEMORY;
}

int AvContentDb::DestroyConnection()
{
	if (m_connection != NULL) {
		delete m_connection;
		m_connection = NULL;
		return 0;
	}
	return 0;
}

int AvContentDb::Open()
{
	if (m_connection == NULL)
		return HOST_COLLABO_ERROR_INVALID_ARG;

	const char *dbPaths[AV_CONTENT_DB_COUNT] = {
		"ux0:/mms/photo/AVContent.db",
		"ux0:/mms/music/AVContent.db",
		"ux0:/mms/video/AVContent.db"
	};

	if (m_dbType >= AV_CONTENT_DB_COUNT)
		return HOST_COLLABO_ERROR_INVALID_ARG;

	if (!paf::LocalFile::IsFile(dbPaths[m_dbType]))
		return HOST_COLLABO_ERROR_DB_NOT_FOUND;

	m_dbPath = dbPaths[m_dbType];
	int ret = m_connection->Open(paf::string(dbPaths[m_dbType]), 0x10000002);
	if (ret != 0) {
		if ((ret & 0xFFFFFF00) == DBUTIL_ERROR_SQLITE)
			ReportError((SceUInt8)ret);
		if (m_connection != NULL)
			delete m_connection;
		m_connection = NULL;
		return ret;
	}

	m_isOpen = true;
	m_connection->SetBusyTimeout(30000);

	dbutil::Connection::ErrorHandler handler;
	handler.callback = OnDbError;
	handler.arg = this;
	m_connection->SetErrorHandler(&handler);
	return 0;
}

int AvContentDb::Close()
{
	if (m_connection != NULL) {
		m_connection->Close();
		m_isOpen = false;
		return 0;
	}
	return 0;
}

void AvContentDb::OnDbError(void *arg, int sqliteErr)
{
	AvContentDb *self = (AvContentDb *)arg;
	self->ReportError(sqliteErr);
}

int AvContentDb::ReportError(int sqliteErr)
{
	return SceDbrecoveryUtility_4AB1DAA9(sqliteErr, m_dbPath.c_str(), 1);
}

int GetFolderSortKeySize(const paf::string &title, SceSize *outSize)
{
	Collator *collator = CreateCollator(1);
	if (collator == NULL)
		return 1;

	int ret = 0;
	int keyLen = 0;
	collator->SetAttribute(COLLATOR_ATTR_NUMERIC, true);
	if (collator->GetSortKey(title.c_str(), (int)title.size(), NULL, 0, &keyLen) != 0)
		ret = 2;
	else
		*outSize = (SceSize)keyLen;

	if (collator != NULL)
		DestroyCollator(collator);
	return ret;
}

int BuildFolderSortKey(const paf::string &title, SceSize size, void *outBuf)
{
	Collator *collator = CreateCollator(1);
	if (collator == NULL)
		return 1;

	int ret = 0;
	int keyLen = 0;
	collator->SetAttribute(COLLATOR_ATTR_NUMERIC, true);

	void *tmp = sce_paf_malloc(size);
	if (tmp != NULL) {
		if (collator->GetSortKey(title.c_str(), (int)title.size(),
					 (SceUInt8 *)tmp, (int)size, &keyLen) != 0)
			ret = 2;
		else
			sce_paf_memcpy(outBuf, tmp, size);
	} else {
		ret = 1;
	}

	if (tmp != NULL)
		sce_paf_free(tmp);
	if (collator != NULL)
		DestroyCollator(collator);
	return ret;
}
