/*
 * Debug/dummy data importers invoked when DebugFlags::IsDebugMode() is true.
 * Reimplemented from NPXS10025 W7-W8 (0x8100d1b6..0x81011b64).
 */
#include "near_core_internal.h"
#include "near_gift_server_api.h"

#include <common/string_util.h>
#include <file/localfile.h>
#include <image/image.h>
#include <np/np_common.h>
#include <np/np_error.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/vector>
#include <vsh/app/common/src/dbutil/connection.h>
#include <vsh/app/common/src/dbutil/record.h>
#include <vsh/app/common/src/dbutil/rowid_result.h>
#include <vsh/app/common/src/np/np_community/np_community.h>
#include "../near_common/near_common.h"
#include "../near_common/near_common_ext.h"
#include "../near_common/near_db_helpers.h"
#include "../near_common/near_db_manager.h"

extern "C" {
int sceNpManagerGetNpId(SceNpId *npId);
int SceNpUtility_16954FFF(void);
int SceNpUtility_A0991531(SceInt32 id, SceInt32 resolveRetry, SceUInt32 resolveTimeout,
			  SceUInt32 connTimeout, SceUInt32 sendTimeout, SceUInt32 recvTimeout);
}

using namespace near_common;

static const char kGiftImportDir[] = "ux0:data/near/gift_import/";
static const char kGiftImportFile[] = "ux0:data/near/gift_import/gift_import.txt";
static const char kGiftImportFailedFile[] = "ux0:data/near/gift_import/gift_import_failed.txt";

static dbutil::Connection *s_giftImportDb = NULL;

struct NearGiftImportLine {
	paf::string onlineId;
	int giftId;
	bool limited;
	int units;
	SceUInt16 radius;
	SceUInt16 duration;
	SceUInt8 probability;
	SceUInt8 shareMode;
	paf::string iconPath;
	paf::string dataPath;

	NearGiftImportLine()
		: giftId(0), limited(false), units(0)
		, radius(0), duration(0), probability(0), shareMode(0)
	{
	}
};

struct NearGiftImportRecord {
	paf::string ownerJid;
	paf::string npCommId;
	paf::string titleId;
	paf::string postTime;
	paf::string cond;
	paf::string info;
	int giftId;
	bool limited;
	int units;
	paf::vector<SceUInt8> iconData;
	paf::vector<SceUInt8> payloadData;
	paf::string expire;

	NearGiftImportRecord()
		: giftId(0), limited(false), units(0)
	{
	}
};

/* 0x8100d1b6: appends or creates an error log file. */
static int writeErrorLog(NearCore *core, const char *path, const paf::string &message)
{
	(void)core;
	if (path == NULL)
		return -2;

	int openErr = 0;
	paf::common::SharedPtr<paf::File> file;
	if (paf::LocalFile::Exists(path)) {
		file = paf::LocalFile::Open(path, SCE_O_WRONLY | SCE_O_APPEND, 0606, &openErr);
	} else {
		file = paf::LocalFile::Open(path, SCE_O_WRONLY | SCE_O_CREAT, 0606, &openErr);
	}
	if (file.get() == NULL || openErr != 0)
		return -2;

	int written = file->Write(message.c_str(), message.size());
	file->Close();
	return (written == (int)message.size()) ? 0 : -2;
}

/* 0x8100d474: writes dummy icon (.png) and gift payload (.gft) files. */
static int writeDummyGiftFiles(const NearGiftImportRecord &rec)
{
	if (nearEnsureDummyGiftDir(rec.ownerJid.c_str(), rec.npCommId.c_str()) != 0)
		return -2;

	paf::string iconPath;
	if (nearGetDummyGiftIconPath(rec.ownerJid.c_str(), rec.npCommId.c_str(),
				     rec.giftId, &iconPath) != 0)
		return -2;

	int openErr = 0;
	paf::common::SharedPtr<paf::File> iconFile =
		paf::LocalFile::Open(iconPath.c_str(), SCE_O_RDWR | SCE_O_CREAT, 0606, &openErr);
	if (openErr != 0 || iconFile.get() == NULL)
		return -2;
	if (writeFileWithPowerLock(iconFile, &rec.iconData[0], rec.iconData.size()) < 0)
		return -2;

	paf::string dataPath;
	if (nearGetDummyGiftDataPath(rec.ownerJid.c_str(), rec.npCommId.c_str(),
				     rec.giftId, &dataPath) != 0)
		return -2;

	paf::common::SharedPtr<paf::File> dataFile =
		paf::LocalFile::Open(dataPath.c_str(), SCE_O_RDWR | SCE_O_CREAT, 0606, &openErr);
	if (openErr != 0 || dataFile.get() == NULL)
		return -2;
	if (writeFileWithPowerLock(dataFile, &rec.payloadData[0], rec.payloadData.size()) < 0)
		return -2;

	return 0;
}

/* 0x8100d816: inserts a gift row into giftdata.db, pruning oldest entries at >=100 rows. */
static int insertGiftRecord(paf::string *outError, const NearGiftImportRecord &rec, int lineNo)
{
	paf::string dbErr = formatString("ERROR: Database error detected: Abort line=%d\n", lineNo);
	paf::string sql;
	paf::vector<dbutil::Value> params;
	dbutil::RowidResult res;

	sql = formatString("SELECT rowid FROM tbl_gift WHERE owner = ? AND gift_index = 1;");
	appendStringParam(params, rec.ownerJid);
	logSqlWithParams(sql, params);
	if (s_giftImportDb->Execute(sql, params.size(), &params[0], &res, NULL, NULL) != 0) {
		*outError = dbErr;
		return -2;
	}

	int slot = 1;
	if (res.m_rowids.size() != 0) {
		slot = 0;
		for (int candidate = 2; candidate <= 5; ++candidate) {
			sql = formatString("SELECT rowid FROM tbl_gift WHERE owner = ? AND gift_index = ?;");
			params.clear();
			appendStringParam(params, rec.ownerJid);
			appendIntParam(params, candidate);
			if (s_giftImportDb->Execute(sql, params.size(), &params[0], &res, NULL, NULL) != 0) {
				*outError = dbErr;
				return -2;
			}
			if (res.m_rowids.size() == 0) {
				slot = candidate;
				break;
			}
		}
		if (slot == 0) {
			*outError = formatString("ERROR: No area for this gift: GiftID=0x%08x, line=%d\n",
						 rec.giftId, lineNo);
			return -1;
		}
	}

	NearGiftCondition cond;
	nearDecodeGiftCondition(&cond, rec.cond);
	paf::string expire = cond.toTime;

	if (s_giftImportDb->Begin(1) != 0) {
		*outError = dbErr;
		return -2;
	}

	sql = formatString("SELECT rowid FROM tbl_gift;");
	if (s_giftImportDb->Execute(sql, 0, NULL, &res, NULL, NULL) != 0) {
		s_giftImportDb->Rollback();
		*outError = dbErr;
		return -2;
	}

	if (res.m_rowids.size() >= 100) {
		int pruneCount = (int)res.m_rowids.size() - 99;
		sql = formatString("SELECT rowid FROM tbl_gift ORDER BY post_time ASC LIMIT ?;");
		params.clear();
		appendIntParam(params, pruneCount);
		logSqlWithParams(sql, params);
		if (s_giftImportDb->Execute(sql, params.size(), &params[0], &res, NULL, NULL) != 0 ||
		    (int)res.m_rowids.size() != pruneCount) {
			s_giftImportDb->Rollback();
			*outError = dbErr;
			return -2;
		}

		for (int i = 0; i < pruneCount; ++i) {
			dbutil::RefPtr<dbutil::Record> record;
			if (res.OpenRecord(i, paf::string("*"), &record) != 0) {
				s_giftImportDb->Rollback();
				*outError = dbErr;
				return -2;
			}
			paf::string oldNpCommId;
			paf::string oldOwner;
			int oldGiftId = 0;
			if (getRecordString(record, "npcommid", &oldNpCommId) != 0 ||
			    getRecordString(record, "owner", &oldOwner) != 0 ||
			    getRecordInt(record, "giftid", &oldGiftId) != 0) {
				s_giftImportDb->Rollback();
				*outError = dbErr;
				return -2;
			}

			paf::string path;
			if (nearGetDummyGiftIconPath(oldOwner.c_str(), oldNpCommId.c_str(),
						     oldGiftId, &path) != 0) {
				s_giftImportDb->Rollback();
				*outError = formatString("ERROR: Delete file error detected: Abort line=%d\n", lineNo);
				return -2;
			}
			int rmRet = removeFileWithPowerLock(path.c_str());
			if (rmRet != 0 && rmRet != (int)0x80AF5022u) {
				s_giftImportDb->Rollback();
				*outError = formatString("ERROR: Delete file error detected: Abort line=%d\n", lineNo);
				return -2;
			}

			path.assign(NULL, 0);
			if (nearGetDummyGiftDataPath(oldOwner.c_str(), oldNpCommId.c_str(),
						     oldGiftId, &path) != 0) {
				s_giftImportDb->Rollback();
				*outError = formatString("ERROR: Delete file error detected: Abort line=%d\n", lineNo);
				return -2;
			}
			rmRet = removeFileWithPowerLock(path.c_str());
			if (rmRet != 0 && rmRet != (int)0x80AF5022u) {
				s_giftImportDb->Rollback();
				*outError = formatString("ERROR: Delete file error detected: Abort line=%d\n", lineNo);
				return -2;
			}

			sql = formatString("DELETE FROM tbl_gift WHERE rowid = ?;");
			params.clear();
			appendInt64Param(params, res.GetRowid(i));
			if (s_giftImportDb->Execute(sql, params.size(), &params[0], NULL, NULL, NULL) != 0) {
				s_giftImportDb->Rollback();
				*outError = dbErr;
				return -2;
			}
		}
	}

	params.clear();
	appendStringParam(params, rec.npCommId);
	appendIntParam(params, rec.giftId);
	appendStringParam(params, rec.titleId);
	appendIntParam(params, rec.limited ? 1 : 0);
	appendIntParam(params, rec.units);
	appendStringParam(params, rec.expire);
	appendStringParam(params, rec.cond);
	appendStringParam(params, rec.info);
	appendIntParam(params, (int)rec.iconData.size());
	appendIntParam(params, (int)rec.payloadData.size());
	appendStringParam(params, expire);
	appendStringParam(params, rec.ownerJid);
	appendIntParam(params, slot);

	sql = formatString(
		"INSERT INTO tbl_gift(npcommid, giftid, titleid, limited, units, expire, cond, "
		"info, iconsize, datasize, post_time, owner, gift_index ) "
		"VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ? );");
	logSqlWithParams(sql, params);
	if (s_giftImportDb->Execute(sql, params.size(), &params[0], NULL, NULL, NULL) != 0) {
		s_giftImportDb->Rollback();
		*outError = dbErr;
		return -2;
	}

	int fileRet = writeDummyGiftFiles(rec);
	if (fileRet != 0) {
		s_giftImportDb->Rollback();
		*outError = formatString("ERROR: Create file error detected: Abort line=%d\n", lineNo);
		return fileRet;
	}

	if (s_giftImportDb->Commit() != 0) {
		s_giftImportDb->Rollback();
		*outError = dbErr;
		return -2;
	}
	return 0;
}

/* 0x8100e348: verifies PNG format, 128x128 dimensions, and pixel mode 22. */
static int validateGiftIcon(const void *data, SceSize size)
{
	if (paf::image::Image::DetectFormat((void *)data, size) != paf::image::ImageFormat_Png)
		return -1;

	paf::common::SharedPtr<paf::image::Image> img =
		paf::image::Image::Open((void *)data, size, NULL, paf::image::ImageFormat_None);
	if (img.get() == NULL)
		return -1;

	paf::image::ImageExtent extent = img->GetExtent();
	if (extent.w != 128 || extent.h != 128)
		return -1;
	if (img->GetMode() != ImageMode_index8)
		return -1;
	return 0;
}

/* 0x8100e4b0: loads and validates icon (<=8 KB) and gift payload (<=100 KB). */
static int loadGiftAssets(NearGiftImportRecord *rec, paf::string *outError,
			  const NearGiftImportLine &line, int lineNo)
{
	int openErr = 0;
	paf::common::SharedPtr<paf::File> iconFile =
		paf::LocalFile::Open(line.iconPath.c_str(), SCE_O_RDONLY, 0606, &openErr);
	if (openErr == 0 && iconFile.get() != NULL) {
		SceOff fileSize = iconFile->GetFileSize();
		if (fileSize > 0 && fileSize <= 0x2000) {
			rec->iconData.resize((SceSize)fileSize, 0);
			int readBytes = iconFile->Read(&rec->iconData[0], rec->iconData.size());
			iconFile->Close();
			if (readBytes <= 0 || readBytes != (int)fileSize)
				openErr = readBytes;
		} else {
			openErr = (int)fileSize;
		}
	}
	if (openErr != 0) {
		*outError = formatString("ERROR: Failed to Read Icon file: line=%d\n", lineNo);
		return -1;
	}

	if (validateGiftIcon(&rec->iconData[0], rec->iconData.size()) != 0) {
		*outError = formatString("ERROR: invalid icon format: line=%d\n", lineNo);
		return -1;
	}

	paf::common::SharedPtr<paf::File> dataFile =
		paf::LocalFile::Open(line.dataPath.c_str(), SCE_O_RDONLY, 0606, &openErr);
	if (openErr == 0 && dataFile.get() != NULL) {
		SceOff fileSize = dataFile->GetFileSize();
		if (fileSize > 0 && fileSize <= 102400) {
			rec->payloadData.resize((SceSize)fileSize, 0);
			int readBytes = dataFile->Read(&rec->payloadData[0], rec->payloadData.size());
			dataFile->Close();
			if (readBytes <= 0 || readBytes != (int)fileSize)
				openErr = readBytes;
		} else {
			openErr = (int)fileSize;
		}
	}
	if (openErr != 0) {
		*outError = formatString("ERROR: Failed to Read Gift file: line=%d\n", lineNo);
		return -1;
	}
	return 0;
}

/* 0x8100e98a: encodes NearGiftInfo title/desc into base64 string. */
static int buildGiftInfoBase64(paf::string *outBase64, const paf::string &title,
			       const paf::string &desc)
{
	NearGiftInfo info;
	info.title = title;
	info.desc = desc;
	return (nearEncodeGiftInfo(&info, outBase64) == 0) ? 0 : -1;
}

/* 0x8100eab4: builds base64-encoded NearGiftCondition from RFC3339 time and line fields. */
static int buildGiftConditionBase64(paf::string *outBase64, const NearGiftImportLine &line,
				    const paf::string &nowStr, SceUInt32 sdkVersion)
{
	paf::string toTime = nowStr;
	SceSize dotPos = toTime.find(".");
	SceSize zPos = toTime.find("Z");
	toTime.erase(dotPos, zPos - dotPos);

	NearGiftCondition cond;
	cond.playerRelation = sdkVersion;
	cond.toTime = toTime;
	cond.radius = line.radius;
	cond.duration = line.duration;
	cond.probability = line.probability;
	cond.shareMode = line.shareMode;
	return (nearEncodeGiftCondition(&cond, 0x02100000u, outBase64) == 0) ? 0 : -1;
}

/* 0x8100ec66: strips all ASCII space characters from a string. */
static int stripSpaces(NearCore *core, paf::string *str)
{
	(void)core;
	paf::string out("");
	for (SceSize i = 0; i < str->size(); ++i) {
		if (str->at(i) != ' ')
			out.append(1, str->at(i));
	}
	*str = out;
	return 0;
}

/* 0x8100ed0e: parses one CSV line of gift_import.txt into NearGiftImportLine. */
static int parseGiftImportLine(NearGiftImportLine *line, paf::string *outError,
			       const paf::string &rawLine, int lineNo)
{
	paf::string text = rawLine;
	if (text.size() > 0x80) {
		*outError = formatString("ERROR: Length error detected: Abort line=%d\n", lineNo);
		return -2;
	}
	stripSpaces(NULL, &text);
	paf::common::String cs(text);
	paf::vector<paf::common::String> parts = cs.Split(paf::string(","));
	if (parts.size() < 9) {
		*outError = formatString("ERROR: Format error detected: line=%d\n", lineNo);
		return -1;
	}

	line->onlineId = parts[0].GetString();
	if (line->onlineId.size() < 3 || line->onlineId.size() > 0x10) {
		*outError = formatString("ERROR: online_id length error: line=%d\n", lineNo);
		return -1;
	}

	line->giftId = (int)sce_paf_strtoll(parts[1].GetString().c_str(), NULL, 0);
	line->units = (int)sce_paf_strtoll(parts[2].GetString().c_str(), NULL, 0);
	if (line->units < -1) {
		*outError = formatString("ERROR: Invalid Units: line=%d\n", lineNo);
		return -1;
	}
	line->limited = (line->units != -1);
	line->radius = (SceUInt16)sce_paf_strtoll(parts[3].GetString().c_str(), NULL, 0);
	line->duration = (SceUInt16)sce_paf_strtoll(parts[4].GetString().c_str(), NULL, 0);
	line->probability = (SceUInt8)sce_paf_strtoll(parts[5].GetString().c_str(), NULL, 0);
	if (line->probability > 100) {
		*outError = formatString("ERROR: Invalid Probability: line=%d\n", lineNo);
		return -1;
	}
	line->shareMode = (SceUInt8)sce_paf_strtoll(parts[6].GetString().c_str(), NULL, 0);
	paf::string iconName = parts[7].GetString();
	line->iconPath = formatString("%s%s", kGiftImportDir, iconName.c_str());
	paf::string dataName = parts[8].GetString();
	line->dataPath = formatString("%s%s", kGiftImportDir, dataName.c_str());
	return 0;
}

/* 0x8100f388: validates NP communication ID format [A-Z]{4}[0-9]{5}_[0-9]{2}. */
static int isValidNpCommId(const char *npCommId)
{
	if (npCommId == NULL)
		return -1;
	for (int i = 0; i < 4; ++i) {
		if (npCommId[i] < 'A' || npCommId[i] > 'Z')
			return -1;
	}
	for (int i = 4; i < 9; ++i) {
		if (npCommId[i] < '0' || npCommId[i] > '9')
			return -1;
	}
	if (npCommId[9] != '_')
		return -1;
	for (int i = 10; i < 12; ++i) {
		if (npCommId[i] < '0' || npCommId[i] > '9')
			return -1;
	}
	return (npCommId[12] == '\0') ? 0 : -1;
}

/* 0x8100f406: normalizes CRLF/CR line endings to LF. */
static int normalizeLineEndings(NearCore *core, paf::string *outText, const char *buf, int len)
{
	(void)core;
	if (buf == NULL)
		return -2;
	outText->assign(NULL, 0);
	const char *p = buf;
	for (int i = 0; i < len; ) {
		char ch = *p;
		const char *next = p + 1;
		int nextIdx = i + 1;
		switch (ch) {
		case '\r':
			if (p[1] == '\n') {
				next = p + 2;
				nextIdx = i + 2;
			}
			/* fall through */
		case '\n':
			*outText += "\n";
			break;
		default:
			outText->append(1, ch);
			break;
		}
		i = nextIdx;
		p = next;
	}
	return (int)outText->size();
}

static int lookupOnlineIdToJid(int titleCtxId, const paf::string &onlineId, paf::string *outJid)
{
	int reqId = npCommunityCreateRequest(titleCtxId);
	if (reqId < 0)
		return -2;

	SceNpOnlineId npOnlineId;
	SceNpId npId;
	sce_paf_memset(&npOnlineId, 0, sizeof(npOnlineId));
	sce_paf_memset(&npId, 0, sizeof(npId));
	sce_paf_snprintf(npOnlineId.data, sizeof(npOnlineId.data), "%s", onlineId.c_str());

	int ret = npCommunityLookupNpId(reqId, &npOnlineId, &npId, NULL);
	int result = 0;
	if (ret == (int)SCE_NP_COMMUNITY_SERVER_ERROR_NO_SUCH_USER_NPID)
		result = -1;
	else if (ret >= 0)
		result = (npIdToJidString(&npId, outJid) == 0) ? 0 : -1;
	else
		result = -2;

	if (npCommunityDeleteRequest(reqId) != 0)
		result = -2;
	return result;
}

/* 0x8101163a: imports ux0:data/near_status.txt (items,titles,users,distance) into tbl_status. */
void nearRunDebugStatusSeed(NearCore *core)
{
	(void)core;
	NearDbManager *dbMgr = NearDbManager::GetInstance();
	if (dbMgr == NULL)
		return;

	int openErr = 0;
	paf::common::SharedPtr<paf::File> file =
		paf::LocalFile::Open("ux0:data/near_status.txt", SCE_O_RDONLY, 6, &openErr);
	if (file.get() == NULL || openErr != 0)
		return;

	char buf[0x100];
	sce_paf_memset(buf, 0, sizeof(buf));
	int readBytes = file->Read(buf, sizeof(buf));
	file->Close();
	if (readBytes <= 0 || readBytes >= (int)sizeof(buf))
		return;

	paf::LocalFile::RemoveFile("ux0:data/near_status.txt");

	paf::string raw(buf, (SceSize)readBytes);
	paf::common::String line(raw);
	paf::vector<paf::common::String> parts = line.Split(paf::string(","));
	if (parts.size() < 4)
		return;

	SceInt64 items = sce_paf_atoll(parts[0].GetString().c_str());
	SceInt64 titles = sce_paf_atoll(parts[1].GetString().c_str());
	SceInt64 users = sce_paf_atoll(parts[2].GetString().c_str());
	double distance = sce_paf_atof(parts[3].GetString().c_str());

	dbutil::Connection *conn = dbMgr->GetConnection(15);
	if (conn == NULL)
		return;

	paf::vector<dbutil::Value> params;
	appendInt64Param(params, items);
	appendInt64Param(params, titles);
	appendInt64Param(params, users);
	appendDoubleParam(params, distance);

	paf::string sql(
		"UPDATE tbl_status SET number_of_items=?, number_of_titles=?, "
		"number_of_users=?, travel_distance=? ");
	conn->Execute(sql, params.size(), &params[0], NULL, NULL, NULL);
}

/* 0x81010e5c: imports ux0:data/near_neighbors.txt online IDs into tbl_user. */
void nearRunDebugDbSeed(NearCore *core)
{
	(void)core;
	NearDbManager *dbMgr = NearDbManager::GetInstance();
	if (dbMgr == NULL)
		return;

	paf::LocalFile::RemoveFile("ux0:data/near_neighbors_failed.txt");
	int openErr = 0;
	paf::common::SharedPtr<paf::File> file =
		paf::LocalFile::Open("ux0:data/near_neighbors.txt", SCE_O_RDONLY, 390, &openErr);
	if (file.get() == NULL || openErr != 0)
		return;

	char buf[3200];
	sce_paf_memset(buf, 0, sizeof(buf));
	int readBytes = file->Read(buf, sizeof(buf));
	file->Close();
	if (readBytes <= 0 || readBytes > (int)sizeof(buf)) {
		paf::string err = formatString(
			"ERROR: Read error or File size is too big(contentSize = %d)\n", readBytes);
		writeErrorLog(core, "ux0:data/near_neighbors_failed.txt", err);
		return;
	}

	paf::LocalFile::RemoveFile("ux0:data/near_neighbors.txt");

	dbutil::Connection *conn = dbMgr->GetConnection(7);
	if (conn == NULL) {
		writeErrorLog(core, "ux0:data/near_neighbors_failed.txt",
			      paf::string("ERROR: Database error detected: Abort\n"));
		return;
	}

	paf::string now;
	getCurrentNetworkTimeString(&now, 0, 0);

	paf::string content;
	normalizeLineEndings(core, &content, buf, readBytes);
	paf::common::String text(content);
	paf::vector<paf::common::String> lines = text.Split(paf::string("\n"));

	int ret = beginDbTransaction(conn, 1);
	if (ret != 0) {
		writeErrorLog(core, "ux0:data/near_neighbors_failed.txt",
			      paf::string("ERROR: Database error detected: Abort\n"));
		return;
	}

	for (SceSize i = 0; i < lines.size(); ++i) {
		paf::string onlineId = lines[i].GetString();
		stripSpaces(core, &onlineId);
		if (onlineId.size() == 0)
			continue;
		if (onlineId.size() < 3 || onlineId.size() > 16) {
			paf::string err = formatString(
				"ERROR: online_id length error: online_id=%s\n", onlineId.c_str());
			writeErrorLog(core, "ux0:data/near_neighbors_failed.txt", err);
			continue;
		}
		paf::string userJid;
		SceNpId selfNpId;
		if (sceNpManagerGetNpId(&selfNpId) == 0) {
			int titleCtxId = npCommunityCreateTitleCtx(NULL, &selfNpId);
			if (titleCtxId >= 0) {
				int lookupRet = lookupOnlineIdToJid(titleCtxId, onlineId, &userJid);
				npCommunityDeleteTitleCtx(titleCtxId);
				if (lookupRet == -1) {
					paf::string err = formatString(
						"ERROR: Failed to look up online_id: online_id=%s\n", onlineId.c_str());
					writeErrorLog(core, "ux0:data/near_neighbors_failed.txt", err);
					continue;
				}
			}
		}
		paf::vector<dbutil::Value> params;
		appendStringParam(params, onlineId);
		appendStringParam(params, now);
		paf::string sql("INSERT INTO tbl_user (user_id, encounter_time) VALUES (?, ?);");
		dbutil::RowidResult res;
		ret = conn->Execute(sql, params.size(), &params[0], &res, NULL, NULL);
		if (ret != 0) {
			paf::string err = formatString(
				"ERROR: Database error detected: Abort line=%d\n", (int)(i + 1));
			writeErrorLog(core, "ux0:data/near_neighbors_failed.txt", err);
			break;
		}
	}
	endDbTransaction(conn, ret);
}

/* 0x8100f4d8: imports dummy gifts from ux0:data/near/gift_import/gift_import.txt. */
void nearRunDebugGiftImport(NearCore *core)
{
	(void)core;
	paf::string errMsg;
	paf::LocalFile::RemoveFile(kGiftImportFailedFile);

	int openErr = 0;
	paf::common::SharedPtr<paf::File> file =
		paf::LocalFile::Open(kGiftImportFile, SCE_O_RDONLY, 0606, &openErr);
	if (file.get() == NULL || openErr != 0)
		return;

	SceOff fileSize = file->GetFileSize();
	if (fileSize <= 0 || fileSize > 12928) {
		errMsg = formatString(
			"ERROR: File size is too big(fileSize = %lld), %s should be less than %d\n",
			fileSize, kGiftImportFile, 12928);
		writeErrorLog(core, kGiftImportFailedFile, errMsg);
		return;
	}

	paf::vector<char> buf;
	buf.resize((SceSize)fileSize, 0);
	int readBytes = file->Read(&buf[0], buf.size());
	file->Close();
	if (readBytes <= 0 || readBytes > 12928) {
		errMsg = formatString("ERROR: Read error or File size is too big(contentSize = %d)\n",
				      readBytes);
		writeErrorLog(core, kGiftImportFailedFile, errMsg);
		return;
	}

	paf::string content;
	normalizeLineEndings(core, &content, &buf[0], readBytes);
	paf::LocalFile::RemoveFile(kGiftImportFile);

	paf::common::String text(content);
	paf::vector<paf::common::String> lines = text.Split(paf::string("\n"));
	if (lines.size() == 0)
		return;

	paf::string header = lines[0].GetString();
	if (header.size() > 0x80) {
		errMsg = formatString("ERROR: Format error detected: Abort line=0, (ret=0x%08x)\n", -2);
		writeErrorLog(core, kGiftImportFailedFile, errMsg);
		return;
	}
	stripSpaces(core, &header);
	paf::common::String headerCs(header);
	paf::vector<paf::common::String> headerParts = headerCs.Split(paf::string(","));
	if (headerParts.size() < 3) {
		errMsg = formatString("ERROR: Format error detected: Abort line=0, (ret=0x%08x)\n", -2);
		writeErrorLog(core, kGiftImportFailedFile, errMsg);
		return;
	}

	paf::string npCommId = headerParts[0].GetString();
	if (isValidNpCommId(npCommId.c_str()) != 0) {
		errMsg = formatString("ERROR: Format error detected: Abort line=0, (ret=0x%08x)\n", -2);
		writeErrorLog(core, kGiftImportFailedFile, errMsg);
		return;
	}

	paf::string titleId = headerParts[1].GetString();
	bool validTitle = (titleId.size() == 9);
	for (int i = 0; validTitle && i < 4; ++i) {
		if (titleId[i] < 'A' || titleId[i] > 'Z')
			validTitle = false;
	}
	for (int i = 4; validTitle && i < 9; ++i) {
		if (titleId[i] < '0' || titleId[i] > '9')
			validTitle = false;
	}
	if (!validTitle) {
		errMsg = formatString("ERROR: Format error detected: Abort line=0, (ret=0x%08x)\n", -2);
		writeErrorLog(core, kGiftImportFailedFile, errMsg);
		return;
	}

	SceUInt32 sdkVersion = (SceUInt32)sce_paf_atoll(headerParts[2].GetString().c_str());

	SceNpId selfNpId;
	int titleCtxId = -1;
	paf::string expireStr;
	int ret = sceNpManagerGetNpId(&selfNpId);
	if (ret >= 0) {
		titleCtxId = npCommunityCreateTitleCtx(NULL, &selfNpId);
		if (titleCtxId < 0) {
			writeErrorLog(core, kGiftImportFailedFile,
				      paf::string("ERROR: Network error detected: Abort\n"));
			return;
		}
		if (SceNpUtility_16954FFF() == 1)
			ret = SceNpUtility_A0991531(titleCtxId, 0, 0, 30000000u, 60000000u, 60000000u);
		else
			ret = (int)SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;
		if (ret >= 0)
			ret = getCurrentNetworkTimeString(&expireStr, 1, 90);
	}
	if (ret != 0) {
		if (titleCtxId >= 0)
			npCommunityDeleteTitleCtx(titleCtxId);
		writeErrorLog(core, kGiftImportFailedFile,
			      paf::string("ERROR: Network error detected: Abort\n"));
		return;
	}

	s_giftImportDb = new dbutil::Connection();
	if (s_giftImportDb != NULL) {
		paf::string dbPath;
		if (nearGetGiftDataDbPath(&dbPath) != 0) {
			errMsg = formatString("ERROR: Database error detected:\n");
			writeErrorLog(core, kGiftImportFailedFile, errMsg);
		} else {
			s_giftImportDb->Open(dbPath, 0x10000006);
			for (SceSize i = 1; i < lines.size() && i < 101; ++i) {
				int lineNo = (int)(i + 1);
				NearGiftImportLine parsed;
				if (parseGiftImportLine(&parsed, &errMsg, lines[i].GetString(), lineNo) != 0) {
					writeErrorLog(core, kGiftImportFailedFile, errMsg);
					continue;
				}
				paf::string ownerJid;
				int lookupRet = lookupOnlineIdToJid(titleCtxId, parsed.onlineId, &ownerJid);
				if (lookupRet == -1) {
					errMsg = formatString("ERROR: Failed to look up online_id: line=%d\n",
							      lineNo);
					writeErrorLog(core, kGiftImportFailedFile, errMsg);
					continue;
				}
				if (lookupRet == -2) {
					errMsg = formatString("ERROR: Network error detected: Abort line=%d\n",
							      lineNo);
					writeErrorLog(core, kGiftImportFailedFile, errMsg);
					continue;
				}
				paf::string nowStr;
				if (getCurrentNetworkTimeString(&nowStr, 0, 0) < 0)
					continue;
				paf::string condB64;
				if (buildGiftConditionBase64(&condB64, parsed, nowStr, sdkVersion) != 0) {
					errMsg = formatString("Failed to Get Condition: line=%d\n", lineNo);
					writeErrorLog(core, kGiftImportFailedFile, errMsg);
					continue;
				}
				paf::string title = formatString("giftID = 0x%08x", parsed.giftId);
				paf::string desc = formatString(
					"TitleID = %s, NPCommunicationID = %s, Version = %d, giftID = 0x%08x",
					titleId.c_str(), npCommId.c_str(), (int)sdkVersion, parsed.giftId);
				paf::string infoEncoded;
				if (buildGiftInfoBase64(&infoEncoded, title, desc) != 0) {
					errMsg = formatString("ERROR: Failed to Get GiftInfo: line=%d\n",
							      lineNo);
					writeErrorLog(core, kGiftImportFailedFile, errMsg);
					continue;
				}

				NearGiftImportRecord rec;
				rec.ownerJid = ownerJid;
				rec.npCommId = npCommId;
				rec.titleId = titleId;
				rec.expire = expireStr;
				rec.cond = condB64;
				rec.info = infoEncoded;
				rec.giftId = parsed.giftId;
				rec.limited = parsed.limited;
				rec.units = parsed.units;

				if (loadGiftAssets(&rec, &errMsg, parsed, lineNo) != 0) {
					writeErrorLog(core, kGiftImportFailedFile, errMsg);
					continue;
				}
				if (insertGiftRecord(&errMsg, rec, lineNo) != 0)
					writeErrorLog(core, kGiftImportFailedFile, errMsg);
			}
			s_giftImportDb->Close();
		}
		delete s_giftImportDb;
		s_giftImportDb = NULL;
	}

	npCommunityDeleteTitleCtx(titleCtxId);
}
