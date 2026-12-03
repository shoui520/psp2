/*
 * VideoCopyHandler: SceHostAvch folder handler for video folders, performing
 * duplicate checks via SceContentOperation and inserting folder/item rows into
 * AVContent.db with foldersortkey().
 */
#include <framework.h>
#include "host_collabo_service.h"

static inline int executeQuery(dbutil::Connection *conn, const paf::string &sql,
			       dbutil::RowidResult *result)
{
	return conn->Execute(sql, 0, NULL, result, NULL, NULL);
}

static inline int getRowidCount(const dbutil::RowidResult &result)
{
	return (int)result.m_rowids.size();
}

VideoCopyHandler::VideoCopyHandler()
	: m_connection(NULL), m_foundExistingList(false), m_duplicateMode(1),
	  m_reservedFlag(1), m_folderProps(dbutil::Allocator<HostAvchPropertyValue>(NULL)),
	  m_unknownFolderName((const char *)NULL)
{
	SceContentOperation_668CB1E5(&m_contentOp);
}

int VideoCopyHandler::OnPrepare(const HostAvchFolderPrepareInfo *info,
				HostAvchFolderPrepareOption *opt)
{
	if (info->flags == 1)
		opt->checkDuplicate = true;
	return HOST_AVCH_STATUS_OK;
}

int VideoCopyHandler::OnFindFolder(const HostAvchFolderLookupInfo *info, SceInt64 *outListId)
{
	m_folderProps = info->props;
	m_existingListId = 0;
	m_foundExistingList = false;

	HostAvchPropertyValue prop;
	SceUInt32 flagBits = 0;
	if (SceHostAvch_333341C0(&m_folderProps, 49, &prop) == 0 && prop.isValid != 0)
		flagBits = (SceUInt32)prop.intVal;
	HostAvchFlags flags(flagBits);

	paf::string title;
	if (flags.IsUnknownFolder()) {
		title = m_unknownFolderName;
	} else {
		int ret = SceHostAvch_333341C0(&m_folderProps, 2, &prop);
		sce_paf_printf_dummy();
		if (ret == 0 && prop.isValid != 0)
			title = prop.strVal.c_str();
	}

	if (!title.empty()) {
		SceInt64 listId = 0;
		if (SceContentOperation_CDCC7DBD(&m_contentOp, title, &listId) == 0) {
			if (info->isExisting == 0 || flags.IsUnknownFolder()) {
				m_existingListId = listId;
				m_foundExistingList = true;
			} else {
				*outListId = listId;
			}
		}
	}
	return HOST_AVCH_STATUS_OK;
}

int VideoCopyHandler::OnCheckDuplicate(const SceUInt64 *ohfi, ContentOperationEntry *outEntry)
{
	if ((m_duplicateMode & ~0x100) == 2)
		return HOST_AVCH_STATUS_OK;

	m_currentOhfi = *ohfi;

	HostAvchPropertyValue prop;
	paf::string title;
	SceUInt32 flagBits = 0;
	if (SceHostAvch_333341C0(&m_folderProps, 49, &prop) == 0 && prop.isValid != 0)
		flagBits = (SceUInt32)prop.intVal;
	HostAvchFlags flags(flagBits);

	if (flags.IsUnknownFolder()) {
		title = m_unknownFolderName;
	} else {
		SceHostAvch_333341C0(&m_folderProps, 2, &prop);
		title = prop.strVal;
	}

	SceInt64 listId = 0;
	if (SceContentOperation_CDCC7DBD(&m_contentOp, title, &listId) == 0) {
		HostAvchPropertyFilter filter(0);
		filter.propertyId = 8;
		HostAvchPropertyValue sizeProp;
		SceHostAvch_8B39FF4E(&filter, *ohfi, &sizeProp);

		ContentOperationQuery query;
		query.type = CONTENT_OPERATION_TYPE_VIDEO;
		query.size = sizeProp.intVal;
		query.read = ReadDuplicateData;
		query.readArg = this;
		query.listId = listId;
		query.maxCount = 100;
		query.codecType = 0;

		ContentOperationEntry found;
		if (SceContentOperation_52DCED70(&m_contentOp, &query, &found) == 0) {
			outEntry->id = found.id;
			outEntry->path = found.path;
		}
	}
	return HOST_AVCH_STATUS_OK;
}

int VideoCopyHandler::OnCreateFolder(const void *info, SceInt64 *outListId)
{
	(void)info;
	HostAvchPropertyValue prop;
	SceUInt32 flagBits = 0;
	if (SceHostAvch_333341C0(&m_folderProps, 49, &prop) == 0 && prop.isValid != 0)
		flagBits = (SceUInt32)prop.intVal;
	HostAvchFlags flags(flagBits);

	paf::string title;
	if (flags.IsUnknownFolder()) {
		title = m_unknownFolderName;
	} else {
		SceHostAvch_333341C0(&m_folderProps, 2, &prop);
		title = prop.strVal;
	}

	paf::string uniqueTitle(title);
	SceInt64 listId = 0;
	if (SceContentOperation_CDCC7DBD(&m_contentOp, title, &listId) == 0) {
		if ((m_duplicateMode & ~0x100) == 3) {
			*outListId = listId;
			return HOST_AVCH_STATUS_OK;
		}
		if (m_existingListId != 0) {
			*outListId = m_existingListId;
			m_existingListId = 0;
			return HOST_AVCH_STATUS_OK;
		}
		if (SceContentOperation_0D35D892(&m_contentOp, title, &uniqueTitle) != 0)
			return HOST_AVCH_STATUS_SKIP;
	}

	SceInt64 newListId = 0;
	if (InsertVideoList(m_connection, uniqueTitle, &newListId) == 0)
		*outListId = newListId;
	return HOST_AVCH_STATUS_OK;
}

int VideoCopyHandler::OnItemCopied(const HostAvchCopiedItemInfo *info, SceInt64 *outItemId)
{
	InsertVideoListItem(m_connection, info->itemId, info->listId);
	*outItemId = info->itemId;
	return HOST_AVCH_STATUS_OK;
}

int VideoCopyHandler::OnBegin(const HostAvchHandlerInitInfo *info,
			      HostAvchPropertyRequest *req)
{
	m_connection = info->connection;
	SceContentOperation_1A67467D(&m_contentOp, m_connection, NULL);

	req->folderProps->push_back(2);
	req->folderProps->push_back(8);
	req->folderProps->push_back(26);
	req->folderProps->push_back(49);

	SetDuplicateMode(3);
	return HOST_AVCH_STATUS_OK;
}

int VideoCopyHandler::OnEnd()
{
	return HOST_AVCH_STATUS_OK;
}

bool VideoCopyHandler::FindVideoListByTitle(dbutil::Connection *conn, paf::string title,
					    SceInt64 *outListId)
{
	sce_paf_printf_dummy();
	paf::string sql = paf::string() +
		"SELECT mrid FROM tbl_avcontentlist WHERE title='" +
		title.c_str() + "'";

	dbutil::RowidResult result;
	if (executeQuery(conn, sql, &result) != 0 || getRowidCount(result) <= 0)
		return false;

	*outListId = result.GetRowid(0);
	return true;
}

int VideoCopyHandler::InsertVideoList(dbutil::Connection *conn, const paf::string &title,
				      SceInt64 *outListId)
{
	SceInt64 existingId = 0;
	if (FindVideoListByTitle(m_connection, title, &existingId))
		return -1;

	paf::string funcName("foldersortkey");
	int language = -1;
	paf::Framework *fw = paf::Framework::Instance();
	if (fw != NULL)
		language = (int)fw->GetLocale();
	else
		sce_paf_printf_dummy();

	dbutil::SortKeyFunction sortKeyFunc(language, funcName);
	sortKeyFunc.SetAttribute(COLLATOR_ATTR_NUMERIC, true);
	if (sortKeyFunc.Register(m_connection) != 0)
		return -1;

	SceInt64 insertedId = 0;
	int ret = 0;
	{
		paf::string sql = paf::string() +
			"INSERT INTO tbl_AVContentList ( type, title, title_for_sort ) "
			"values ( ?, ?, foldersortkey( ? ) )";
		dbutil::RefPtr<dbutil::Statement> stmt;

		ret = conn->Prepare(sql, &stmt);
		if (ret < 0) {
			sce_paf_printf_dummy();
		} else {
			dbutil::Value vals[3];
			vals[0].type = SQLITE_INTEGER;
			vals[0].data.integer = 4;

			vals[1].type = SQLITE_TEXT;
			vals[1].data.text = title.c_str();
			vals[1].size = (int)sce_paf_strlen(title.c_str());

			vals[2].type = SQLITE_TEXT;
			vals[2].data.text = title.c_str();
			vals[2].size = (int)sce_paf_strlen(title.c_str());

			ret = stmt->BindAll(vals, 3);
			if (ret < 0) {
				sce_paf_printf_dummy();
			} else {
				ret = stmt->Step(1);
				if (ret < 0) {
					sce_paf_printf_dummy();
				} else if (SceContentOperation_CDCC7DBD(&m_contentOp, title,
									&insertedId) != 0) {
					ret = HOST_AVCH_ERROR_VIDEO_LIST_FAILED;
				} else {
					ret = 0;
				}
			}
		}
	}

	if (ret == 0)
		*outListId = insertedId;
	return ret;
}

bool VideoCopyHandler::HasVideoListItem(dbutil::Connection *conn, SceInt64 itemId,
					SceInt64 listId)
{
	sce_paf_printf_dummy();
	paf::string sql = paf::string() +
		"SELECT id FROM tbl_avcontentitem WHERE list_id=" +
		Int64ToString(listId) + " AND item_id=" + Int64ToString(itemId);

	dbutil::RowidResult result;
	if (executeQuery(conn, sql, &result) != 0 || getRowidCount(result) <= 0)
		return false;
	return true;
}

void VideoCopyHandler::InsertVideoListItem(dbutil::Connection *conn, SceInt64 itemId,
					   SceInt64 listId)
{
	if (itemId == -1)
		return;
	if (HasVideoListItem(conn, itemId, listId))
		return;

	paf::string sql = paf::string() +
		"INSERT INTO tbl_AVContentItem ( list_id, item_id, item_type ) values ( ?, ?, ? )";
	dbutil::RefPtr<dbutil::Statement> stmt;

	int ret = conn->Prepare(sql, &stmt);
	if (ret < 0) {
		sce_paf_printf_dummy();
		return;
	}

	dbutil::Value vals[3];
	vals[0].type = SQLITE_INTEGER;
	vals[0].data.integer = listId;
	vals[1].type = SQLITE_INTEGER;
	vals[1].data.integer = itemId;
	vals[2].type = SQLITE_INTEGER;
	vals[2].data.integer = 5;

	ret = stmt->BindAll(vals, 3);
	if (ret < 0) {
		sce_paf_printf_dummy();
		return;
	}

	ret = stmt->Step(1);
	if (ret < 0)
		sce_paf_printf_dummy();
}

int VideoCopyHandler::ReadDuplicateData(const ContentOperationReadParam *param,
					paf::vector<unsigned char> *outData)
{
	unsigned char *buf = NULL;
	int result = 1;
	VideoCopyHandler *self = (VideoCopyHandler *)param->arg;
	if (self == NULL)
		return 1;

	HostAvchFileStream *stream = (HostAvchFileStream *)operator new(12);
	if (stream != NULL)
		stream = SceHostAvch_F9B44AA1(stream);

	HostAvchFileOpenParam openParam;
	SceHostAvch_56AF04B6(&openParam);
	openParam.ohfi = self->m_currentOhfi;

	int openRet = 0;
	for (int i = 0; ; i++) {
		openRet = stream->Open(&openParam);
		if (openRet == 0 || i >= 3)
			break;
		sce_paf_printf_dummy();
		paf::thread::Sleep(500);
	}

	if (openRet == 0) {
		for (int i = 0; stream->Seek((SceInt64)param->offset, 0) != (SceInt64)param->offset &&
			        i < 3; i++) {
			sce_paf_printf_dummy();
			paf::thread::Sleep(500);
		}
		buf = new unsigned char[param->size + 1];
		if (buf != NULL) {
			for (int i = 0; stream->Read(buf, param->size) < 0 && i < 3; i++) {
				sce_paf_printf_dummy();
				paf::thread::Sleep(500);
			}
			for (unsigned int i = 0; i < param->size; i++)
				outData->push_back(buf[i]);
			result = 0;
		}
	}

	if (buf != NULL)
		delete[] buf;
	if (stream != NULL)
		delete stream;
	return result;
}
