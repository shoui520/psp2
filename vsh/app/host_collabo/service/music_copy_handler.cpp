/*
 * MusicCopyHandler: SceHostAvch folder handler for music playlists/folders,
 * registering foldersortkey() and populating tbl_AVContentList / tbl_AVContentItem.
 */
#include <framework.h>
#include "host_collabo_service.h"

int MusicCopyHandler::OnBegin(const HostAvchHandlerInitInfo *info,
			      HostAvchPropertyRequest *req)
{
	(void)req;
	int status = HOST_AVCH_STATUS_OK;
	int language = -1;

	paf::Framework *fw = paf::Framework::Instance();
	if (fw != NULL)
		language = (int)fw->GetLocale();

	m_sortKeyFunc = new dbutil::SortKeyFunction(language, paf::string("foldersortkey"));
	if (m_sortKeyFunc != NULL) {
		m_sortKeyFunc->SetAttribute(COLLATOR_ATTR_NUMERIC, true);
		if (info->connection != NULL) {
			m_connection = info->connection;
			if (m_sortKeyFunc->Register(info->connection) != 0)
				status = HOST_AVCH_STATUS_ERROR;
		} else {
			status = HOST_AVCH_STATUS_ERROR;
		}
	} else {
		status = HOST_AVCH_STATUS_ERROR;
	}

	if (status != HOST_AVCH_STATUS_OK && m_sortKeyFunc != NULL) {
		delete m_sortKeyFunc;
		m_sortKeyFunc = NULL;
	}
	return status;
}

int MusicCopyHandler::OnEnd()
{
	int status = HOST_AVCH_STATUS_OK;
	if (m_connection == NULL)
		return HOST_AVCH_STATUS_ERROR;

	if (m_sortKeyFunc != NULL) {
		m_sortKeyFunc->Unregister(m_connection);
		delete m_sortKeyFunc;
		m_sortKeyFunc = NULL;
	}
	return status;
}

int MusicCopyHandler::OnPrepare(const HostAvchFolderPrepareInfo *info,
				HostAvchFolderPrepareOption *opt)
{
	int status = HOST_AVCH_STATUS_OK;
	if (info->itemCount == 0)
		status = HOST_AVCH_STATUS_SKIP;
	if (info->itemCount <= 512) {
		opt->reserved = (int)info->itemCount;
	} else {
		opt->reserved = 512;
		return HOST_AVCH_STATUS_SKIP;
	}
	return status;
}

int MusicCopyHandler::OnCountItems(const HostAvchFolderCountInfo *info, int *outCount)
{
	unsigned int count = info->handles->size();
	for (unsigned int i = 0; i < count; i++) {
		SceUInt64 ohfi = info->handles->at(i);
		*outCount += SceHostAvch_602684B6((SceUInt32)ohfi, (SceUInt32)(ohfi >> 32));
	}
	return HOST_AVCH_STATUS_OK;
}

int MusicCopyHandler::OnFindFolder(const HostAvchFolderLookupInfo *info, SceInt64 *outListId)
{
	HostAvchObjectProperty titleProp;
	HostAvchPropertyFilter filter(0);
	filter.propertyId = 2;

	SceHostAvch_8B39FF4E(&filter, info->ohfi, &titleProp.value);
	m_folderTitle = titleProp.value.strVal;
	m_existingListId = -1;
	if (FindListByTitle(titleProp.value.strVal, outListId) == 0)
		m_existingListId = *outListId;

	return HOST_AVCH_STATUS_OK;
}

int MusicCopyHandler::OnCreateFolder(const void *info, SceInt64 *outListId)
{
	(void)info;
	int status = HOST_AVCH_STATUS_OK;
	m_orderIndex = -1;

	if (m_existingListId == -1) {
		if (InsertList(m_folderTitle, outListId) != 0)
			status = HOST_AVCH_STATUS_ERROR;
	} else {
		*outListId = m_existingListId;
		int maxIdx = -1;
		if (GetMaxOrderIndex(&maxIdx) == 0)
			m_orderIndex = maxIdx;
	}
	return status;
}

int MusicCopyHandler::OnItemCopied(const HostAvchCopiedItemInfo *info, SceInt64 *outItemId)
{
	int status = HOST_AVCH_STATUS_OK;
	m_orderIndex++;
	if (InsertListItem(info->listId, info->itemId, 1000 * m_orderIndex) != 0)
		return HOST_AVCH_STATUS_ERROR;
	*outItemId = info->itemId;
	return status;
}

int MusicCopyHandler::FindListByTitle(const paf::string &title, SceInt64 *outListId)
{
	dbutil::RefPtr<dbutil::Statement> stmt;
	int ret = m_connection->Prepare(
		paf::string("SELECT mrid FROM tbl_AVContentList WHERE title=?"), &stmt);
	if (ret == 0) {
		dbutil::Value val;
		val.type = SQLITE_TEXT;
		val.data.text = title.c_str();
		val.size = (int)title.size();

		ret = stmt->Bind(1, &val, true);
		if (ret == 0) {
			ret = stmt->Step(1);
			if (ret == 0) {
				dbutil::Value rowVal;
				ret = stmt->GetValue(0, &rowVal);
				if (ret == 0)
					*outListId = rowVal.data.integer;
			} else if (ret == 1) {
				ret = 0;
			}
		}
	}

	if (stmt.CheckNull() != -1)
		stmt->Finalize();
	return ret;
}

int MusicCopyHandler::InsertList(const paf::string &title, SceInt64 *outListId)
{
	dbutil::RefPtr<dbutil::Statement> stmt;
	int result = 0;
	int dbErr = 0;

	if (m_connection == NULL) {
		result = HOST_AVCH_ERROR_DB_NOT_OPEN;
	} else if (title.empty()) {
		result = HOST_AVCH_ERROR_EMPTY_TITLE;
	} else {
		dbErr = m_connection->Prepare(
			paf::string("INSERT INTO tbl_AVContentList (title, type, title_for_sort) "
				    "VALUES (?, ?, foldersortkey(?))"),
			&stmt);
		if (dbErr == 0) {
			dbutil::Value titleVal;
			titleVal.type = SQLITE_TEXT;
			titleVal.data.text = title.c_str();
			titleVal.size = (int)title.size();

			dbErr = stmt->Bind(1, &titleVal, true);
			if (dbErr == 0) {
				dbutil::Value typeVal;
				typeVal.type = SQLITE_INTEGER;
				typeVal.data.integer = 2;

				dbErr = stmt->Bind(2, &typeVal, false);
				if (dbErr == 0) {
					dbErr = stmt->Bind(3, &titleVal, true);
					if (dbErr == 0) {
						dbErr = stmt->Step(1);
						if (dbErr == 1)
							dbErr = 0;
						if (dbErr == 0) {
							*outListId = m_connection->GetLastInsertRowid();
							if (*outListId == 0)
								result = HOST_AVCH_ERROR_INSERT_FAILED;
						}
					}
				}
			}
		}
	}

	if (dbErr != 0)
		result = dbErr;
	if (stmt.CheckNull() != -1)
		stmt->Finalize();
	return result;
}

int MusicCopyHandler::InsertListItem(SceInt64 listId, SceInt64 itemId, int order)
{
	dbutil::RefPtr<dbutil::Statement> stmt;
	int result = 0;
	int dbErr = 0;

	if (m_connection == NULL) {
		result = HOST_AVCH_ERROR_DB_NOT_OPEN;
	} else {
		dbErr = m_connection->Prepare(
			paf::string("INSERT INTO tbl_AVContentItem "
				    "(list_id, item_id, order_of_item, item_type) "
				    "VALUES (?, ?, ?, ?)"),
			&stmt);
		if (dbErr == 0) {
			dbutil::Value listVal;
			listVal.type = SQLITE_INTEGER;
			listVal.data.integer = listId;

			dbutil::Value itemVal;
			itemVal.type = SQLITE_INTEGER;
			itemVal.data.integer = itemId;

			dbutil::Value orderVal;
			orderVal.type = SQLITE_INTEGER;
			orderVal.data.integer = (SceInt64)(SceUInt32)order;

			dbutil::Value typeVal;
			typeVal.type = SQLITE_INTEGER;
			typeVal.data.integer = 3;

			dbErr = stmt->Bind(1, &listVal, false);
			if (dbErr == 0) {
				dbErr = stmt->Bind(2, &itemVal, false);
				if (dbErr == 0) {
					dbErr = stmt->Bind(3, &orderVal, false);
					if (dbErr == 0) {
						dbErr = stmt->Bind(4, &typeVal, false);
						if (dbErr == 0) {
							dbErr = stmt->Step(1);
							if (dbErr == 1)
								dbErr = 0;
						}
					}
				}
			}
		}
	}

	if (dbErr != 0)
		result = dbErr;
	if (stmt.CheckNull() != -1)
		stmt->Finalize();
	return result;
}

int MusicCopyHandler::GetMaxOrderIndex(int *outIndex)
{
	dbutil::RefPtr<dbutil::Statement> stmt;
	int ret = m_connection->Prepare(
		paf::string("SELECT MAX(order_of_item) FROM tbl_AVContentItem"), &stmt);
	if (ret == 0) {
		ret = stmt->Step(1);
		if (ret == 0) {
			dbutil::Value val;
			ret = stmt->GetValue(0, &val);
			if (ret != 0)
				*outIndex = -1;
			else
				*outIndex = (int)(val.data.integer / 1000LL);
		} else if (ret == 1) {
			*outIndex = -1;
			ret = 0;
		}
	}

	if (stmt.CheckNull() != -1)
		stmt->Finalize();
	return ret;
}
