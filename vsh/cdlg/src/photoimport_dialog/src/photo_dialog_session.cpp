/*
 * ScePhotoImportDialogPlugin: Dialog session state machine, import parameter
 * validation, mount-point management (ux0:/picture <-> photo0:), DB recovery
 * coordination, and ScePhotoImportDialogItemData packaging (0x8100000A..0x8100267C).
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <file/localfile.h>
#include <common/char_encoding.h>
#include "photo_dialog_session.h"
#include "photo_category_views.h"

extern "C" {
int sceAppMgrMmsMount(int id, char *mountPoint);
int sceAppMgrUmount(const char *mountPoint);
}

using namespace paf;

static const char *const kDefaultPhotoDbPath = "ux0:/mms/photo/AVContent.db";
static const char *const kDefaultPhotoMount = "photo0:";
static const char *const kFallbackPictureRoot = "ux0:/picture";

PhotoImportDialogSession::PhotoImportDialogSession(Plugin *plugin)
	: m_plugin(plugin)
	, m_state(PHOTO_SESSION_UNINITIALIZED)
	, m_config()
	, m_activeMountPoint()
	, m_lastError(SCE_OK)
	, m_recoveryAttempts(0)
	, m_frameCounter(0)
	, m_elapsedSeconds(0.0f)
	, m_storageMounted(false)
	, m_committedResult()
	, m_committedItemData()
{
	sce_paf_memset(&m_committedResult, 0, sizeof(m_committedResult));
	sce_paf_memset(&m_committedItemData, 0, sizeof(m_committedItemData));
	m_committedResult.result = SCE_COMMON_DIALOG_RESULT_USER_CANCELED;
}

PhotoImportDialogSession::~PhotoImportDialogSession()
{
	UnmountPhotoStorage();
}

SceInt32 PhotoImportDialogSession::ValidateImportParam(
	const ScePhotoImportDialogParam *param)
{
	if (param == NULL)
		return -1;
	if (param->mode < 0 || param->mode > 2)
		return -1;
	if (param->visibleCategory > 0xFFu)
		return -1;
	if (param->itemCount == 0 || param->itemCount > 64)
		return -1;
	return SCE_OK;
}

SceUInt32 PhotoImportDialogSession::ResolveVisibleCategories(
	const ScePhotoImportDialogParam *param)
{
	if (param == NULL)
		return SCE_PHOTOIMPORT_DIALOG_CATEGORY_DEFAULT;
	SceUInt32 mask = (SceUInt32)param->visibleCategory;
	if (mask == 0)
		mask = SCE_PHOTOIMPORT_DIALOG_CATEGORY_DEFAULT;
	return mask;
}

SceUInt32 PhotoImportDialogSession::ResolveAllowedCodecs(
	const ScePhotoImportDialogParam *param)
{
	if (param == NULL)
		return 0xFFFFFFFFu;
	if (param->mode == 1)
		return 0x0000001Fu;
	return 0xFFFFFFFFu;
}

ScePhotoImportDialogFormatType PhotoImportDialogSession::CodecToFormatType(
	SceInt32 codecType)
{
	switch (codecType) {
	case 1:
		return SCE_PHOTOIMPORT_DIALOG_FORMAT_TYPE_JPEG;
	case 2:
		return SCE_PHOTOIMPORT_DIALOG_FORMAT_TYPE_PNG;
	case 3:
		return SCE_PHOTOIMPORT_DIALOG_FORMAT_TYPE_GIF;
	case 4:
		return SCE_PHOTOIMPORT_DIALOG_FORMAT_TYPE_BMP;
	case 5:
		return SCE_PHOTOIMPORT_DIALOG_FORMAT_TYPE_TIFF;
	case 6:
		return SCE_PHOTOIMPORT_DIALOG_FORMAT_TYPE_MPO;
	default:
		return SCE_PHOTOIMPORT_DIALOG_FORMAT_TYPE_UNKNOWN;
	}
}

ScePhotoImportDialogOrientation PhotoImportDialogSession::IntToOrientation(
	SceInt32 orientationType)
{
	if (orientationType >= SCE_PHOTOIMPORT_DIALOG_ORIENTATION_TOP_LEFT &&
	    orientationType <= SCE_PHOTOIMPORT_DIALOG_ORIENTATION_LEFT_BOTTOM) {
		return (ScePhotoImportDialogOrientation)orientationType;
	}
	return SCE_PHOTOIMPORT_DIALOG_ORIENTATION_UNKNOWN;
}

SceInt32 PhotoImportDialogSession::ConfigureFromPluginArgs(
	const ScePhotoImportDialogParam *param, SceInt32 drawPriority,
	const SceCommonDialogColor *bgColor)
{
	m_config = PhotoImportNormalizedConfig();
	m_config.drawPriority = drawPriority;
	if (bgColor != NULL)
		m_config.bgColor = *bgColor;
	m_config.dbPath = kDefaultPhotoDbPath;
	m_config.mountPoint = kDefaultPhotoMount;

	if (m_plugin != NULL) {
		SceInt32 selectMode = (SceInt32)m_plugin->GetArg("select_mode", NULL);
		if (selectMode == 1) {
			m_config.multiSelect = true;
			m_config.maxSelectCount = 16;
		}
		SceInt32 catArg = (SceInt32)m_plugin->GetArg("category", NULL);
		if (catArg > 0)
			m_config.visibleCategoryMask = (SceUInt32)catArg;
	}

	if (param != NULL) {
		SceInt32 vErr = ValidateImportParam(param);
		if (vErr < 0) {
			m_lastError = vErr;
			TransitionTo(PHOTO_SESSION_SHOWING_ERROR);
			return vErr;
		}
		m_config.dialogMode = (SceInt32)param->mode;
		m_config.visibleCategoryMask = ResolveVisibleCategories(param);
		m_config.allowedCodecMask = ResolveAllowedCodecs(param);
		m_config.usePhotoMount = (param->mode == 0);
	}

	TransitionTo(PHOTO_SESSION_MOUNTING);
	return SCE_OK;
}

SceInt32 PhotoImportDialogSession::MountPhotoStorage()
{
	if (m_storageMounted)
		return SCE_OK;

	TransitionTo(PHOTO_SESSION_MOUNTING);
	char mountBuf[32];
	sce_paf_memset(mountBuf, 0, sizeof(mountBuf));
	SceInt32 err = sceAppMgrMmsMount(0x100, mountBuf);
	if (err == SCE_OK && mountBuf[0] != '\0') {
		m_activeMountPoint = mountBuf;
		m_storageMounted = true;
		TransitionTo(PHOTO_SESSION_OPENING_DB);
		return SCE_OK;
	}

	m_activeMountPoint = kFallbackPictureRoot;
	m_storageMounted = false;
	TransitionTo(PHOTO_SESSION_OPENING_DB);
	return err;
}

void PhotoImportDialogSession::UnmountPhotoStorage()
{
	if (!m_storageMounted)
		return;
	if (!m_activeMountPoint.empty())
		sceAppMgrUmount(m_activeMountPoint.c_str());
	m_storageMounted = false;
	m_activeMountPoint.clear();
}

bool PhotoImportDialogSession::ProbeDatabaseReadable(const char *path) const
{
	if (path == NULL || path[0] == '\0')
		return false;
	SceInt32 openErr = 0;
	common::SharedPtr<File> dbFile = LocalFile::Open(path, 1, 0, &openErr);
	return (dbFile.get() != NULL && openErr >= 0);
}

SceInt32 PhotoImportDialogSession::OpenAndVerifyDatabase(PhotoDBManager *dbManager)
{
	if (dbManager == NULL) {
		m_lastError = -1;
		TransitionTo(PHOTO_SESSION_SHOWING_ERROR);
		return -1;
	}

	TransitionTo(PHOTO_SESSION_OPENING_DB);
	if (!ProbeDatabaseReadable(m_config.dbPath.c_str())) {
		m_lastError = -2;
		return HandleDatabaseError(dbManager, m_lastError);
	}

	string mountDb = m_activeMountPoint;
	if (!mountDb.empty())
		mountDb += "/AVContent.db";
	else
		mountDb = m_config.dbPath;

	SceInt32 openErr = dbManager->Open(mountDb, m_config.dbPath, 30000);
	if (openErr < 0) {
		m_lastError = openErr;
		return HandleDatabaseError(dbManager, openErr);
	}

	TransitionTo(PHOTO_SESSION_BROWSING);
	SceInt32 totalCount = 0, cameraCount = 0, ssCount = 0, plCount = 0;
	QueryDatabaseSummaryCounts(dbManager, totalCount, cameraCount, ssCount, plCount);
	string tzSql;
	BuildTimezoneGroupedQuery(0, true, PHOTO_SORT_CREATED_TIME_DESC, tzSql);
	vector<SceInt64> previewMrids;
	CollectCategoryPreviewMrids(dbManager, string("content_type='1'"), 4, previewMrids);
	vector<PhotoSortOrder> sortOrders;
	vector<wstring> sortLabels;
	BuildSortMenuOptions(0, sortOrders, sortLabels);
	return SCE_OK;
}

SceInt32 PhotoImportDialogSession::HandleDatabaseError(PhotoDBManager *dbManager,
						       SceInt32 dbError)
{
	m_lastError = dbError;
	if (dbManager != NULL && m_recoveryAttempts < 2) {
		++m_recoveryAttempts;
		TransitionTo(PHOTO_SESSION_RECOVERING_DB);
		dbManager->RequestRecovery(0);
		SceInt32 retryErr = dbManager->Open(m_config.dbPath, m_config.dbPath, 30000);
		if (retryErr == SCE_OK) {
			m_lastError = SCE_OK;
			TransitionTo(PHOTO_SESSION_BROWSING);
			return SCE_OK;
		}
		m_lastError = retryErr;
	}
	TransitionTo(PHOTO_SESSION_SHOWING_ERROR);
	return m_lastError;
}

void PhotoImportDialogSession::FillItemDataFromRecord(
	const PhotoRecordInfo &record, ScePhotoImportDialogItemData &outItemData)
{
	sce_paf_memset(&outItemData, 0, sizeof(outItemData));
	if (!record.contentPath.empty()) {
		sce_paf_strncpy((char *)outItemData.fileData.fileName,
				record.contentPath.c_str(),
				sizeof(outItemData.fileData.fileName) - 1);
	}
	if (!record.title.empty()) {
		sce_paf_strncpy((char *)outItemData.fileData.photoTitle,
				record.title.c_str(),
				sizeof(outItemData.fileData.photoTitle) - 1);
	}
	outItemData.dataSub.width = (SceUInt32)(record.width > 0 ? record.width : 0);
	outItemData.dataSub.height = (SceUInt32)(record.height > 0 ? record.height : 0);
	outItemData.dataSub.format = CodecToFormatType(record.codecType);
	outItemData.dataSub.orientation = IntToOrientation(record.orientationType);
}

SceInt32 PhotoImportDialogSession::CommitSelection(
	PhotoDBManager *dbManager, SceInt64 mrid,
	ScePhotoImportDialogResult &outResult,
	ScePhotoImportDialogItemData &outItemData)
{
	TransitionTo(PHOTO_SESSION_RESOLVING_RESULT);
	PhotoRecordInfo rec;
	const char *mount = m_activeMountPoint.empty()
		? kDefaultPhotoMount : m_activeMountPoint.c_str();
	SceInt32 err = PhotoQueryBuilder::ValidateAndFillImportResult(
		dbManager, mount, mrid, m_config.allowedCodecMask, outResult, rec);
	if (err < 0) {
		m_lastError = err;
		TransitionTo(PHOTO_SESSION_SHOWING_ERROR);
		return err;
	}

	outResult.importedItemNum = 1;
	FillItemDataFromRecord(rec, outItemData);
	m_committedResult = outResult;
	m_committedItemData = outItemData;
	m_lastError = SCE_OK;
	TransitionTo(PHOTO_SESSION_COMPLETED);
	return SCE_OK;
}

void PhotoImportDialogSession::CancelSession()
{
	m_committedResult.result = SCE_COMMON_DIALOG_RESULT_USER_CANCELED;
	m_committedResult.importedItemNum = 0;
	m_lastError = SCE_OK;
	TransitionTo(PHOTO_SESSION_CANCELED);
}

void PhotoImportDialogSession::OnFrameUpdate(float deltaSeconds)
{
	++m_frameCounter;
	if (deltaSeconds > 0.0f)
		m_elapsedSeconds += deltaSeconds;
	else
		m_elapsedSeconds += 0.016f;
}

bool PhotoImportDialogSession::IsFinished() const
{
	return (m_state == PHOTO_SESSION_COMPLETED ||
		m_state == PHOTO_SESSION_CANCELED);
}

void PhotoImportDialogSession::TransitionTo(PhotoDialogSessionState nextState)
{
	m_state = nextState;
}

SceInt32 PhotoImportDialogSession::BuildSortMenuOptions(
	SceInt32 viewKind, vector<PhotoSortOrder> &outOrders,
	vector<wstring> &outLabels) const
{
	outOrders.clear();
	outLabels.clear();

	static const PhotoSortOrder kGridOrders[6] = {
		PHOTO_SORT_CREATED_TIME_DESC,
		PHOTO_SORT_CREATED_TIME_ASC,
		PHOTO_SORT_IMPORTED_TIME_DESC,
		PHOTO_SORT_IMPORTED_TIME_ASC,
		PHOTO_SORT_TITLE_ASC,
		PHOTO_SORT_TITLE_DESC
	};
	static const char *const kGridLabels[6] = {
		"msg_sort_date_newest",
		"msg_sort_date_oldest",
		"msg_sort_imported_newest",
		"msg_sort_imported_oldest",
		"msg_sort_title_asc",
		"msg_sort_title_desc"
	};
	static const PhotoSortOrder kAppOrders[2] = {
		PHOTO_SORT_APPLI_TITLE_ASC,
		PHOTO_SORT_APPLI_TITLE_DESC
	};
	static const char *const kAppLabels[2] = {
		"msg_sort_appli_asc",
		"msg_sort_appli_desc"
	};
	static const PhotoSortOrder kMonthOrders[2] = {
		PHOTO_SORT_LOCAL_MONTH_DESC,
		PHOTO_SORT_LOCAL_MONTH_ASC
	};
	static const char *const kMonthLabels[2] = {
		"msg_sort_month_newest",
		"msg_sort_month_oldest"
	};

	const PhotoSortOrder *orders = kGridOrders;
	const char *const *keys = kGridLabels;
	SceUInt32 count = 6;
	if (viewKind == 6) {
		orders = kAppOrders;
		keys = kAppLabels;
		count = 2;
	} else if (viewKind == 1 || viewKind == 2) {
		orders = kMonthOrders;
		keys = kMonthLabels;
		count = 2;
	}

	for (SceUInt32 i = 0; i < count; ++i) {
		outOrders.push_back(orders[i]);
		wstring label;
		if (m_plugin != NULL) {
			const wchar_t *res = m_plugin->GetString(IDParam(keys[i]));
			if (res != NULL && res[0] != 0)
				label = wstring(res);
		}
		if (label.empty())
			common::Utf8ToUtf16(string(keys[i]), &label, 8);
		outLabels.push_back(label);
	}
	return SCE_OK;
}

SceInt32 PhotoImportDialogSession::BuildTimezoneGroupedQuery(
	SceInt32 tzOffsetMinutes, bool groupByYear,
	PhotoSortOrder sortOrder, string &outSql) const
{
	char tzBuf[48];
	if (tzOffsetMinutes >= 0) {
		sce_paf_snprintf(tzBuf, sizeof(tzBuf), "+%d minutes",
				 (int)tzOffsetMinutes);
	} else {
		sce_paf_snprintf(tzBuf, sizeof(tzBuf), "%d minutes",
				 (int)tzOffsetMinutes);
	}

	outSql.clear();
	if (groupByYear) {
		outSql = "SELECT strftime('%Y',created_time,'";
		outSql += tzBuf;
		outSql += "'),count(*) FROM tbl_vpcontent WHERE content_type='1'"
			  " AND supported_version < '1800' GROUP BY "
			  "strftime('%Y',created_time,'";
		outSql += tzBuf;
		outSql += "')";
	} else {
		outSql = "SELECT created_local_time_month,count(*) FROM tbl_vpcontent"
			 " WHERE content_type='1' AND supported_version < '1800'"
			 " GROUP BY created_local_time_month";
	}

	outSql += PhotoDBManager::SortOrderClause(sortOrder);
	return SCE_OK;
}

SceInt32 PhotoImportDialogSession::CollectCategoryPreviewMrids(
	PhotoDBManager *dbManager, const string &whereClause,
	SceUInt32 maxThumbs, vector<SceInt64> &outMrids) const
{
	outMrids.clear();
	if (dbManager == NULL || dbManager->GetConnection() == NULL || maxThumbs == 0)
		return -1;
	if (maxThumbs > 8)
		maxThumbs = 8;

	char limitBuf[32];
	sce_paf_snprintf(limitBuf, sizeof(limitBuf), " LIMIT %u OFFSET 0",
			 (unsigned int)maxThumbs);
	string sql = "SELECT mrid FROM tbl_vpcontent";
	if (!whereClause.empty()) {
		sql += " WHERE ";
		sql += whereClause.c_str();
	}
	sql += " ORDER BY created_time,imported_time DESC";
	sql += limitBuf;

	dbutil::RefPtr<dbutil::Statement> stmt;
	if (dbManager->GetConnection()->Prepare(sql.c_str(), &stmt) != 0 ||
	    stmt.m_ptr == NULL) {
		return -1;
	}

	dbutil::RowidResult rids;
	rids.Load(dbManager->GetConnection(), stmt);
	SceUInt32 n = (SceUInt32)rids.m_rowids.size();
	if (n > maxThumbs)
		n = maxThumbs;
	for (SceUInt32 i = 0; i < n; ++i)
		outMrids.push_back(rids.GetRowid((SceInt32)i));
	return SCE_OK;
}

SceInt32 PhotoImportDialogSession::QueryDatabaseSummaryCounts(
	PhotoDBManager *dbManager, SceInt32 &outTotalPhotos,
	SceInt32 &outCameraPhotos, SceInt32 &outScreenshots,
	SceInt32 &outPlaylists) const
{
	outTotalPhotos = 0;
	outCameraPhotos = 0;
	outScreenshots = 0;
	outPlaylists = 0;
	if (dbManager == NULL || dbManager->GetConnection() == NULL)
		return -1;

	static const char *const kCountQueries[4] = {
		"SELECT mrid FROM tbl_vpcontent WHERE content_type='1' AND supported_version < '1800'",
		"SELECT mrid FROM tbl_vpcontent WHERE genre_type='1' AND content_type='1' AND supported_version < '1800'",
		"SELECT mrid FROM tbl_vpcontent WHERE genre_type='4' AND content_type='1' AND supported_version < '1800'",
		"SELECT id FROM tbl_avcontentlist WHERE type='1'"
	};
	SceInt32 *targets[4] = {
		&outTotalPhotos,
		&outCameraPhotos,
		&outScreenshots,
		&outPlaylists
	};

	for (SceInt32 i = 0; i < 4; ++i) {
		dbutil::RefPtr<dbutil::Statement> stmt;
		if (dbManager->GetConnection()->Prepare(kCountQueries[i], &stmt) == 0 &&
		    stmt.m_ptr != NULL) {
			dbutil::RowidResult rids;
			rids.Load(dbManager->GetConnection(), stmt);
			*targets[i] = (SceInt32)rids.m_rowids.size();
		}
	}
	return SCE_OK;
}
