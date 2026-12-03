/*
 * PhotoCopyHandler: SceHostAvch folder handler for photo albums/folders,
 * handling duplicate detection via SceContentOperation and album/item insertion
 * into AVContent.db with Collator-generated title_for_sort keys.
 */
#include "host_collabo_service.h"

PhotoCopyHandler::PhotoCopyHandler()
	: m_contentOp(NULL), m_folderProps(dbutil::Allocator<HostAvchPropertyValue>(NULL)),
	  m_dupEntries(), m_pendingList(), m_connection(NULL)
{
}

int PhotoCopyHandler::OnBegin(const HostAvchHandlerInitInfo *info,
			      HostAvchPropertyRequest *req)
{
	m_connection = info->connection;
	m_contentOp = (ContentOperation *)operator new(sizeof(ContentOperation) + 4);
	if (m_contentOp != NULL)
		SceContentOperation_668CB1E5(m_contentOp);
	SceContentOperation_1A67467D(m_contentOp, m_connection, NULL);

	req->folderProps->push_back(2);
	req->folderProps->push_back(49);
	req->itemProps->push_back(8);

	SetDuplicateMode(3);
	m_hasDupAction = false;
	m_dupActionValue = 0;
	return HOST_AVCH_STATUS_OK;
}

int PhotoCopyHandler::OnEnd()
{
	if (m_contentOp != NULL) {
		SceContentOperation_AF89DF37(m_contentOp);
		operator delete(m_contentOp);
		m_contentOp = NULL;
	}
	m_dupEntries.clear();
	return HOST_AVCH_STATUS_OK;
}

int PhotoCopyHandler::OnPrepare(const HostAvchFolderPrepareInfo *info,
				HostAvchFolderPrepareOption *opt)
{
	if (info->flags == 1)
		opt->checkDuplicate = true;
	m_pendingList.listId = 0;
	m_pendingList.title = "";
	m_pendingList.useExisting = false;
	m_pendingList.pendingCreate = true;
	return HOST_AVCH_STATUS_OK;
}

int PhotoCopyHandler::OnFindFolder(const HostAvchFolderLookupInfo *info, SceInt64 *outListId)
{
	m_folderProps = info->props;
	if (IsUnknownFolder()) {
		SceInt64 listId = 0;
		if (SceContentOperation_CDCC7DBD(m_contentOp, paf::string("Unknown"), &listId) == 0)
			m_existingListId = listId;
	} else {
		HostAvchPropertyValue titleProp;
		SceHostAvch_333341C0(&m_folderProps, 2, &titleProp);
		paf::string title(titleProp.strVal);
		SceInt64 listId = 0;
		if (SceContentOperation_CDCC7DBD(m_contentOp, title, &listId) == 0) {
			if (info->isExisting != 0)
				*outListId = listId;
			else
				m_existingListId = listId;
		}
	}
	return HOST_AVCH_STATUS_OK;
}

int PhotoCopyHandler::OnCheckDuplicate(const SceUInt64 *ohfi, ContentOperationEntry *outEntry)
{
	int dupMode = GetDuplicateMode();
	if (dupMode == 2 || dupMode == 258)
		return HOST_AVCH_STATUS_OK;

	HostAvchPropertyValue titleProp;
	SceHostAvch_333341C0(&m_folderProps, 2, &titleProp);
	paf::string title(titleProp.strVal);

	SceInt64 listId = 0;
	int ret = 0;
	if (IsUnknownFolder()) {
		if (m_existingListId == 0)
			return HOST_AVCH_STATUS_OK;
		listId = m_existingListId;
	} else {
		ret = SceContentOperation_CDCC7DBD(m_contentOp, title, &listId);
	}

	if (ret == 0) {
		HostAvchPropertyFilter filter(0);
		filter.propertyId = 8;
		HostAvchPropertyValue sizeProp;
		m_currentOhfi = *ohfi;
		SceHostAvch_8B39FF4E(&filter, *ohfi, &sizeProp);

		ContentOperationQuery query;
		query.type = CONTENT_OPERATION_TYPE_PHOTO;
		query.size = sizeProp.intVal;
		query.read = ReadDuplicateData;
		query.readArg = this;
		query.listId = listId;
		query.maxCount = 100;
		query.codecType = 0;

		ContentOperationEntry found;
		if (SceContentOperation_52DCED70(m_contentOp, &query, &found) == 0) {
			outEntry->id = found.id;
			outEntry->path = found.path;

			HostAvchDuplicateEntry dup;
			dup.ohfi = *ohfi;
			if (m_hasDupAction)
				dup.dupAction = m_dupActionValue;
			m_dupEntries.push_back(dup);
		}
	}
	return HOST_AVCH_STATUS_OK;
}

int PhotoCopyHandler::OnCreateFolder(const void *info, SceInt64 *outListId)
{
	(void)info;
	(void)outListId;
	m_pendingList.pendingCreate = true;
	m_pendingList.useExisting = false;

	if (IsUnknownFolder()) {
		if (m_existingListId != 0) {
			m_pendingList.listId = m_existingListId;
			m_pendingList.useExisting = true;
			m_existingListId = 0;
		} else {
			m_pendingList.title = "Unknown";
			m_pendingList.useExisting = false;
		}
		return HOST_AVCH_STATUS_OK;
	}

	HostAvchPropertyValue titleProp;
	SceHostAvch_333341C0(&m_folderProps, 2, &titleProp);
	paf::string title(titleProp.strVal);
	m_pendingList.title = title;
	paf::string uniqueTitle(title);

	SceInt64 listId = 0;
	if (SceContentOperation_CDCC7DBD(m_contentOp, title, &listId) == 0) {
		int dupMode = GetDuplicateMode();
		if (dupMode == 3 || dupMode == 259) {
			m_pendingList.listId = listId;
			m_pendingList.useExisting = true;
			return HOST_AVCH_STATUS_OK;
		}
		if (m_existingListId != 0) {
			m_pendingList.listId = m_existingListId;
			m_pendingList.useExisting = true;
			m_existingListId = 0;
			return HOST_AVCH_STATUS_OK;
		}
		if (SceContentOperation_0D35D892(m_contentOp, title, &uniqueTitle) != 0)
			return HOST_AVCH_STATUS_SKIP;
		m_pendingList.title = uniqueTitle;
		m_pendingList.useExisting = false;
	}
	return HOST_AVCH_STATUS_OK;
}

int PhotoCopyHandler::OnItemCopied(const HostAvchCopiedItemInfo *info, SceInt64 *outItemId)
{
	dbutil::Connection *conn = m_connection;
	conn->Begin(DBUTIL_TRANSACTION_DEFERRED);

	SceInt64 listId = 0;
	if (m_pendingList.pendingCreate) {
		m_pendingList.pendingCreate = false;
		if (!m_pendingList.useExisting) {
			if (InsertPhotoList(m_pendingList.title, &listId) != 0) {
				conn->Rollback();
				return HOST_AVCH_STATUS_SKIP;
			}
			m_pendingList.listId = listId;
		}
	}

	int dupAction = -1;
	if (GetDuplicateAction(info->ohfi, &dupAction) &&
	    (dupAction == 3 || dupAction == 259)) {
		conn->Commit();
		return HOST_AVCH_STATUS_OK;
	}

	paf::string subQuery = paf::string() +
		"SELECT created_time FROM tbl_VPContent WHERE mrid = " +
		Int64ToString(info->itemId);
	paf::string sql = paf::string() +
		"INSERT INTO tbl_AVContentItem ( list_id, item_id, item_type, created_time )" +
		" VALUES ( ?, ?, ?, (" + subQuery + ") )";

	dbutil::Value vals[3];
	vals[0].type = SQLITE_INTEGER;
	vals[0].data.integer = m_pendingList.listId;
	vals[1].type = SQLITE_INTEGER;
	vals[1].data.integer = info->itemId;
	vals[2].type = SQLITE_INTEGER;
	vals[2].data.integer = 1;

	SceInt64 lastRowid = 0;
	int ret = conn->Execute(sql, 3, vals, NULL, &lastRowid, NULL);
	if (ret == 0)
		*outItemId = lastRowid;

	if (ret != 0)
		conn->Rollback();
	else
		conn->Commit();
	return HOST_AVCH_STATUS_OK;
}

int PhotoCopyHandler::ReadDuplicateData(const ContentOperationReadParam *param,
					paf::vector<unsigned char> *outData)
{
	unsigned char *buf = NULL;
	int result = 1;
	PhotoCopyHandler *self = (PhotoCopyHandler *)param->arg;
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
		paf::thread::Sleep(500);
	}

	if (openRet == 0) {
		for (int i = 0; stream->Seek((SceInt64)param->offset, 0) != (SceInt64)param->offset &&
			        i < 3; i++) {
			paf::thread::Sleep(500);
		}
		buf = new unsigned char[param->size + 1];
		if (buf != NULL) {
			for (int i = 0; stream->Read(buf, param->size) < 0 && i < 3; i++)
				paf::thread::Sleep(500);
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

int PhotoCopyHandler::InsertPhotoList(const paf::string &title, SceInt64 *outListId)
{
	dbutil::Connection *conn = m_connection;
	conn->Begin(DBUTIL_TRANSACTION_DEFERRED);

	paf::string sql = paf::string() +
		"INSERT INTO tbl_AVContentList ( type, title, title_for_sort )" +
		" VALUES ( ?, ?, ? )";

	dbutil::Value vals[3];
	vals[0].type = SQLITE_INTEGER;
	vals[0].data.integer = 3;

	vals[1].type = SQLITE_TEXT;
	vals[1].data.text = title.c_str();
	vals[1].size = (int)title.size();

	SceSize keySize = 0;
	void *keyBuf = NULL;
	if (GetFolderSortKeySize(title, &keySize) != 0 ||
	    (keyBuf = sce_paf_malloc(keySize),
	     BuildFolderSortKey(title, keySize, keyBuf) != 0)) {
		vals[2].type = SQLITE_TEXT;
		vals[2].data.text = title.c_str();
		vals[2].size = (int)title.size();
	} else {
		vals[2].type = SQLITE_BLOB;
		vals[2].data.blob = keyBuf;
		vals[2].size = (int)keySize;
	}

	SceInt64 lastRowid = 0;
	int ret = conn->Execute(sql, 3, vals, NULL, &lastRowid, NULL);
	if (ret == 0)
		*outListId = lastRowid;

	if (keyBuf != NULL)
		sce_paf_free(keyBuf);

	if (ret != 0)
		conn->Rollback();
	else
		conn->Commit();
	return ret;
}

bool PhotoCopyHandler::GetDuplicateAction(SceUInt64 ohfi, int *outAction)
{
	unsigned int idx = 0;
	bool found = FindDuplicateEntry(ohfi, &idx);
	if (found)
		*outAction = m_dupEntries.at(idx).dupAction;
	return found;
}

bool PhotoCopyHandler::FindDuplicateEntry(SceUInt64 ohfi, unsigned int *outIndex)
{
	for (unsigned int i = 0; i < m_dupEntries.size(); i++) {
		if (ohfi == m_dupEntries.at(i).ohfi) {
			*outIndex = i;
			return true;
		}
	}
	return false;
}

bool PhotoCopyHandler::IsUnknownFolder()
{
	HostAvchPropertyValue flagProp;
	SceHostAvch_333341C0(&m_folderProps, 49, &flagProp);
	if (m_folderProps.empty())
		return false;
	HostAvchFlags flags((SceUInt32)flagProp.intVal);
	return flags.IsUnknownFolder();
}
