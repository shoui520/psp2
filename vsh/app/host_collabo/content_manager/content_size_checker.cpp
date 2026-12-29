/*
 * content_size_checker.cpp: Background size-calculation JobItem classes for
 * SceContentManager (vs0:app/NPXS10026/eboot.bin, 3.650.011-TOOL 0x8101b5b4..0x8101e9ec).
 */
#include "content_size_checker.h"

#include <kernel/libkernel.h>
#include <kernel/iofilemgr.h>
#include <kernel/sysmodule.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <dir/dir.h>
#include <common/path.h>
#include <dbutil/connection.h>
#include <dbutil/statement.h>
#include <livespace_db/appinfo_sclient_g.h>
#include <livespace_db/lsdb_keys.h>
#include "appinfo_ipc_client.h"

PAF_VECTOR_NOINLINE_PUSH_BACK_GROWN(LsdbValue, paf::allocator<LsdbValue>)

extern "C" {
int sceAppMgrWorkDirMount(int id, char *mountPoint);
int sceAppMgrUmount(const char *mountPoint);
int scePromoterUtilityInit(void);
int scePromoterUtilityExit(void);
int scePromoterUtilityGetSize(const char *titleId, SceUInt64 *outSize);
int ScePromoterUtil_6A547384(const char *titleId, int flags, void *outInfo);
int ScePromoterUtil_B27DA268(const char *titleId, void *outInfo);
}

extern int32_t gamedataCalcSaveDataDirSize(const char *dirPath, uint64_t *outSize,
					   int32_t (*cancelCb)(void *), void *cancelArg);

#define CM_SIZE_BLOCK_SIZE		0x8000u
#define CM_APPSIZE_UNIT_SHIFT		15
#define CM_APPSIZE_APP_MASK		0xFFFFFu
#define CM_APPSIZE_PATCH_MASK		0xFFFFFu
#define CM_APPSIZE_ADDCONT_MASK		0x1FFFFFu
#define CM_APPSIZE_VALUE_MASK		0x1FFFFFFFFFFFFFFFULL
#define CM_MEDIA_DB_OVERHEAD		3276800LL
#define CM_MEDIA_DB_COUNT_THRESHOLD	100
#define CM_WORK_DIR_MOUNT_ID		202
#define CM_DEVCTL_GET_FS_INFO		0x3001
#define CM_LSDB_ERROR_NOT_FOUND		((int)0x80101005u)

#define CM_SYSMOD_DBUTIL		((SceSysmoduleInternalModuleId)0x8000000Au)
#define CM_SYSMOD_PROMOTER_UTIL		((SceSysmoduleInternalModuleId)0x80000024u)

#define CM_PROMOTER_FLAG_APP		1
#define CM_PROMOTER_FLAG_PATCH		2
#define CM_PROMOTER_FLAG_ADDCONT	4
#define CM_PROMOTER_FLAG_SAVE		8

#define CM_DBUTIL_OPEN_READONLY		0x10000006u

#define CM_MEDIA_PHOTO			0
#define CM_MEDIA_MUSIC			1
#define CM_MEDIA_VIDEO			2

struct CmPromoterAppSizeInfo {
	SceUInt64 appSize;
	SceUInt64 patchSize;
	SceUInt64 addcontSize;
	SceUInt64 saveSize;
	SceUInt64 reserved;
	SceUInt32 hasAddcont;
	SceUInt32 pad;
};

struct CmPromoterExtraSizeInfo {
	SceUInt32 type;
	SceUInt32 pad;
	SceUInt64 size;
};

/* 0x8108e580 */
int cmGetDeviceFreeSpace(const char *devName, SceUInt64 *outMaxSize, SceUInt64 *outFreeSize)
{
	SceUInt64 info[3];
	sceClibMemset(info, 0, sizeof(info));
	int ret = sceIoDevctl(devName, CM_DEVCTL_GET_FS_INFO, NULL, 0, info, sizeof(info));
	if (ret == 0) {
		*outMaxSize = info[0];
		*outFreeSize = info[1];
	}
	return ret;
}

/* 0x8101de56 */
static int calcDirSizeRecursive(const paf::string *dirPath, SceUInt64 *totalSize,
				paf::job::JobItem *job, bool countFilesInRoot)
{
	paf::string entryName;
	paf::Dir dir;

	if (job->IsCanceled()) {
		dir.Close();
		return CM_SIZE_ERROR_CANCELED;
	}

	int ret = dir.Open(dirPath->c_str());
	if (ret != 0) {
		sce_paf_printf_dummy();
		dir.Close();
		return ret;
	}

	for (;;) {
		if (job->IsCanceled()) {
			ret = CM_SIZE_ERROR_CANCELED;
			break;
		}

		paf::DirEnt entry;
		ret = dir.Read(&entry);
		if (ret == SCE_PAF_ERROR_DIR_NO_MORE_ENTRY) {
			ret = 0;
			break;
		}
		if (ret != 0) {
			sce_paf_printf_dummy();
			break;
		}

		entryName = entry.name;
		paf::string fullPath = *dirPath + "/" + entryName;

		SceIoStat stat;
		sce_paf_memset(&stat, 0, sizeof(stat));
		if (sceIoGetstat(fullPath.c_str(), &stat) == 0 &&
		    (countFilesInRoot || entry.type != paf::DirEnt::Type_Dir)) {
			SceInt64 rounded = (stat.st_size + (SceInt64)(CM_SIZE_BLOCK_SIZE - 1)) &
					   ~(SceInt64)(CM_SIZE_BLOCK_SIZE - 1);
			*totalSize += (SceUInt64)rounded;
		}

		if (entry.type == paf::DirEnt::Type_Dir) {
			paf::string subPath = paf::common::path::Join(*dirPath, entryName);
			ret = calcDirSizeRecursive(&subPath, totalSize, job, true);
			if (ret != 0)
				break;
		}
	}

	dir.Close();
	return ret;
}

/* 0x8101c9a0 */
static int isValidPsTitleId(const char *name)
{
	size_t len = sce_paf_strlen(name);
	if (len != 9)
		return 0;

	if (name[0] != 'S' && name[0] != 'P')
		return 0;

	if (name[1] < 'A' || name[1] > 'Z' ||
	    name[2] < 'A' || name[2] > 'Z' ||
	    name[3] < 'A' || name[3] > 'Z')
		return 0;

	for (size_t i = 4; i < len; ++i) {
		if (name[i] == '\0')
			break;
		if (name[i] < '0' || name[i] > '9')
			return 0;
	}
	return 1;
}

/* 0x8101ca2e / 0x8101cd56 / 0x8101d2f0 / 0x8101d618 */
template<bool MatchValidTitleId>
static inline __attribute__((always_inline)) int calcPspOrPs1DirSize(
	paf::job::JobItem *job, SceUInt64 *outSize,
	const char *basePath, int32_t (*cancelCb)(void *))
{
	paf::string subPath;
	paf::Dir dir;
	char mountPoint[16];
	sce_paf_memset(mountPoint, 0, sizeof(mountPoint));

	if (sceAppMgrWorkDirMount(CM_WORK_DIR_MOUNT_ID, mountPoint) != 0)
		return 0;

	if (dir.Open(basePath) != 0) {
		sceAppMgrUmount(mountPoint);
		return 0;
	}

	int ret = 0;
	for (;;) {
		if (job->IsCanceled()) {
			ret = CM_SIZE_ERROR_CANCELED;
			break;
		}

		paf::DirEnt entry;
		if (dir.Read(&entry) != 0)
			break;

		const char *name = entry.name.c_str();
		if (sce_paf_strcmp(name, ".") == 0 || sce_paf_strcmp(name, "..") == 0)
			continue;

		if (entry.type == paf::DirEnt::Type_Dir) {
			if (sce_paf_strcmp(name, "sce_sys") == 0 ||
			    sce_paf_strcmp(name, "sce_pfs") == 0)
				continue;

			int valid = isValidPsTitleId(name);
			if (MatchValidTitleId ? (valid == 0) : (valid == 1))
				continue;
		}

		subPath = paf::string(basePath) + entry.name;
		uint64_t entrySize = 0;
		ret = gamedataCalcSaveDataDirSize(subPath.c_str(), &entrySize, cancelCb, job);
		if (ret < 0) {
			sce_paf_printf_dummy();
			break;
		}
		*outSize += entrySize;
	}

	dir.Close();
	sceAppMgrUmount(mountPoint);
	return ret;
}

static inline SceUInt64 bytesToAppSizeUnits(SceUInt64 bytes)
{
	if (bytes == 0)
		return 0;
	if (bytes < CM_SIZE_BLOCK_SIZE)
		return 1;
	if (bytes == CM_APPSIZE_APP_MASK || bytes == CM_APPSIZE_ADDCONT_MASK)
		return bytes;
	SceUInt64 units = bytes >> CM_APPSIZE_UNIT_SHIFT;
	if ((bytes & (CM_SIZE_BLOCK_SIZE - 1)) != 0)
		++units;
	return units;
}

static inline SceUInt64 appSizeUnitsToBytes(SceUInt64 units)
{
	if (units == CM_APPSIZE_APP_MASK || units == CM_APPSIZE_ADDCONT_MASK)
		return units;
	return units << CM_APPSIZE_UNIT_SHIFT;
}

static const char kAppSizeKey[] = "#appsize";

/* 0x8101b846 */
static int readCachedAppSize(const paf::string *titleId,
			     bool *needApp, bool *needPatch, bool *needAddcont,
			     SceUInt64 *outPacked,
			     SceUInt64 *outApp, SceUInt64 *outPatch, SceUInt64 *outAddcont)
{
	*needApp = false;
	*needPatch = false;
	*needAddcont = false;
	*outPacked = 0;
	*outApp = 0;
	*outPatch = 0;
	*outAddcont = 0;

	int ret;
	{
		AppInfoSClientG client;
		ret = client.Initialize();
		if (ret == 0) {
			LsdbValue value;
			ret = client.GetAppInfoValue(titleId, LsdbKeyHasher<8>::Hash(kAppSizeKey), &value);
			if (ret == 0) {
				SceInt64 raw = (value.type == LSDB_VALUE_INTEGER) ?
					value.integer : 0;
				if (((SceUInt64)raw >> 61) != 0) {
					ret = -1;
				} else {
					*outPacked = (SceUInt64)raw;
					ret = 0;
				}
			}
		}
	}

	if (ret == CM_LSDB_ERROR_NOT_FOUND) {
		*needApp = true;
		*needPatch = true;
		*needAddcont = true;
		return 0;
	}
	if (ret < 0)
		return ret;

	SceUInt64 packed = *outPacked;
	if ((packed >> 61) != 0) {
		*needApp = true;
		*needPatch = true;
		*needAddcont = true;
	} else {
		*outApp = appSizeUnitsToBytes(packed & CM_APPSIZE_APP_MASK);
		*outPatch = appSizeUnitsToBytes((packed >> 20) & CM_APPSIZE_PATCH_MASK);
		*outAddcont = appSizeUnitsToBytes((packed >> 40) & CM_APPSIZE_ADDCONT_MASK);
	}

	if (*outApp == CM_APPSIZE_APP_MASK)
		*needApp = true;
	if (*outPatch == CM_APPSIZE_PATCH_MASK)
		*needPatch = true;
	if (*outAddcont == CM_APPSIZE_ADDCONT_MASK)
		*needAddcont = true;

	return 0;
}

/* 0x8101bbb8 */
static int calcPsp2AppSize(paf::job::JobItem *job, const paf::string *titleId, SceUInt64 *outSize)
{
	(void)job;
	*outSize = 0;

	bool needApp = false;
	bool needPatch = false;
	bool needAddcont = false;
	SceUInt64 packed = 0;
	SceUInt64 cachedApp = 0;
	SceUInt64 cachedPatch = 0;
	SceUInt64 cachedAddcont = 0;

	int ret = readCachedAppSize(titleId, &needApp, &needPatch, &needAddcont,
				    &packed, &cachedApp, &cachedPatch, &cachedAddcont);
	if (ret < 0)
		return ret;

	int flags = CM_PROMOTER_FLAG_SAVE;
	if (needApp)
		flags |= CM_PROMOTER_FLAG_APP;
	if (needPatch)
		flags |= CM_PROMOTER_FLAG_PATCH;
	if (needAddcont)
		flags |= CM_PROMOTER_FLAG_ADDCONT;

	CmPromoterAppSizeInfo info;
	sce_paf_memset(&info, 0, sizeof(info));
	ret = ScePromoterUtil_6A547384(titleId->c_str(), flags, &info);
	if (ret < 0)
		return ret;

	SceUInt64 total = *outSize;
	if (needApp) {
		total += info.appSize;
		SceUInt64 units = bytesToAppSizeUnits(info.appSize);
		if (units <= CM_APPSIZE_APP_MASK) {
			packed = (packed & ~(SceUInt64)CM_APPSIZE_APP_MASK) |
				 (units & CM_APPSIZE_APP_MASK);
			packed &= CM_APPSIZE_VALUE_MASK;
		}
	} else {
		total += cachedApp;
	}

	if (needPatch) {
		total += info.patchSize;
		SceUInt64 units = bytesToAppSizeUnits(info.patchSize);
		if (units <= CM_APPSIZE_PATCH_MASK) {
			packed = (packed & ~((SceUInt64)CM_APPSIZE_PATCH_MASK << 20)) |
				 ((units & CM_APPSIZE_PATCH_MASK) << 20);
			packed &= CM_APPSIZE_VALUE_MASK;
		}
	} else {
		total += cachedPatch;
	}

	if (needAddcont) {
		total += info.addcontSize + info.saveSize;
		SceUInt64 units = info.hasAddcont ?
			bytesToAppSizeUnits(info.addcontSize) : CM_APPSIZE_ADDCONT_MASK;
		if (units <= CM_APPSIZE_ADDCONT_MASK) {
			packed = (packed & ~((SceUInt64)CM_APPSIZE_ADDCONT_MASK << 40)) |
				 ((units & CM_APPSIZE_ADDCONT_MASK) << 40);
			packed &= CM_APPSIZE_VALUE_MASK;
		}
	} else {
		total += cachedAddcont + info.saveSize;
	}

	*outSize = total;

	if (needApp || needPatch || needAddcont) {
		LsdbValue val;
		val.SetInteger((SceInt64)(packed & CM_APPSIZE_VALUE_MASK));
		appInfoIpcSetAppInfoValue(titleId, LsdbKeyHasher<8>::Hash(kAppSizeKey), &val, -1LL);
	}

	return 0;
}

/* 0x8101e0c4 */
paf::string getMediaTableName(int mediaType)
{
	paf::string name;
	switch (mediaType) {
	case CM_MEDIA_PHOTO:
		name.assign("tbl_VPContent");
		break;
	case CM_MEDIA_MUSIC:
		name.assign("tbl_Music");
		break;
	case CM_MEDIA_VIDEO:
		name.assign("tbl_VPContent");
		break;
	default:
		break;
	}
	return name;
}

/* 0x8101e138 */
paf::string getMediaDbPath(int mediaType)
{
	paf::string path;
	switch (mediaType) {
	case CM_MEDIA_PHOTO:
		path.assign("ux0:/mms/photo/AVContent.db");
		break;
	case CM_MEDIA_MUSIC:
		path.assign("ux0:/mms/music/AVContent.db");
		break;
	case CM_MEDIA_VIDEO:
		path.assign("ux0:/mms/video/AVContent.db");
		break;
	default:
		break;
	}
	return path;
}

/* 0x8101e1ac */
static int openMediaDatabase(dbutil::Connection **outConn, int mediaType)
{
	int ret = sceSysmoduleLoadModuleInternal(CM_SYSMOD_DBUTIL);
	if (ret != 0)
		return ret;

	dbutil::Connection *conn = new dbutil::Connection();
	*outConn = conn;
	if (conn == NULL) {
		sceSysmoduleUnloadModuleInternal(CM_SYSMOD_DBUTIL);
		return CM_SIZE_ERROR_OUT_OF_MEMORY;
	}

	paf::string dbPath = getMediaDbPath(mediaType);
	ret = conn->Open(dbPath, CM_DBUTIL_OPEN_READONLY);
	if (ret != 0) {
		conn->Close();
		delete conn;
		*outConn = NULL;
		sceSysmoduleUnloadModuleInternal(CM_SYSMOD_DBUTIL);
	}
	return ret;
}

/* 0x8101e26c */
static int calcMediaDbSize(int mediaType, SceUInt64 *outSize, paf::job::JobItem *job)
{
	dbutil::Connection *conn = NULL;
	int ret = openMediaDatabase(&conn, mediaType);
	if (ret != 0)
		return ret;

	if (job->IsCanceled()) {
		if (conn != NULL) {
			conn->Close();
			delete conn;
		}
		sceSysmoduleUnloadModuleInternal(CM_SYSMOD_DBUTIL);
		return CM_SIZE_ERROR_CANCELED;
	}

	char blockStr[64];
	sce_paf_snprintf(blockStr, sizeof(blockStr), "%lld", (long long)CM_SIZE_BLOCK_SIZE);

	paf::string sql = paf::string("SELECT SUM((size+") + blockStr + "-1)/" + blockStr + "*" +
			  blockStr + "), COUNT(mrid) from " + getMediaTableName(mediaType);

	dbutil::RefPtr<dbutil::Statement> stmt;
	ret = conn->Prepare(sql, &stmt);
	if (ret != 0) {
		sce_paf_printf_dummy();
	} else {
		ret = stmt->Step(1);
		if (ret != 0) {
			sce_paf_printf_dummy();
		} else {
			dbutil::Value val;
			if (stmt->GetValue(0, &val) == 0 && val.type == SQLITE_INTEGER) {
				*outSize = (SceUInt64)val.data.integer;
			} else {
				sce_paf_printf_dummy();
				*outSize = 0;
			}
			ret = stmt->GetValue(1, &val);
			if ((ret != 0 || val.type == SQLITE_INTEGER) &&
			    val.data.integer > CM_MEDIA_DB_COUNT_THRESHOLD)
				*outSize += CM_MEDIA_DB_OVERHEAD;
		}
		stmt->Finalize();
	}

	if (conn != NULL) {
		conn->Close();
		delete conn;
	}
	sceSysmoduleUnloadModuleInternal(CM_SYSMOD_DBUTIL);
	return ret;
}

/* 0x8101ddd2 */
ContentSizeJobBase::ContentSizeJobBase(const char *name, CmSizeCheckCallback cb, void *userData)
	: paf::job::JobItem(name, NULL),
	  m_size(0),
	  m_callback(cb),
	  m_userData(userData)
{
}

/* 0x8101ddfc / 0x8101de18 / 0x8101de38 */
ContentSizeJobBase::~ContentSizeJobBase()
{
}

/* 0x8101b5b4 */
SceContentSizeDirectorySizeChecker::SceContentSizeDirectorySizeChecker(
	const paf::string &path, CmSizeCheckCallback cb, void *userData)
	: ContentSizeJobBase("SceContentSizeDirectorySizeChecker", cb, userData),
	  m_path(path)
{
}

/* 0x8101b5f0 / 0x8101b624 */
SceContentSizeDirectorySizeChecker::~SceContentSizeDirectorySizeChecker()
{
}

/* 0x8101b65c */
int32_t SceContentSizeDirectorySizeChecker::Run()
{
	if (IsCanceled())
		return CM_SIZE_ERROR_CANCELED;
	if (m_path.empty())
		return CM_SIZE_ERROR_NO_CALLBACK;
	m_size = 0;
	if (!paf::Dir::IsExist(m_path.c_str()))
		return 0;
	return calcDirSizeRecursive(&m_path, &m_size, this, true);
}

/* 0x8101b6aa */
void SceContentSizeDirectorySizeChecker::Finish(int32_t result)
{
	if (IsCanceled())
		result = CM_SIZE_ERROR_CANCELED;
	if (m_callback != NULL)
		m_callback(m_size, result, m_userData);
}

/* 0x8101b6d4 */
SceMcFreeSpaceSizeChecker::SceMcFreeSpaceSizeChecker(CmMcFreeSpaceCallback cb, void *userData)
	: paf::job::JobItem("SceMcFreeSpaceSizeChecker", NULL),
	  m_maxSize(0),
	  m_freeSize(0),
	  m_callback(cb),
	  m_userData(userData)
{
}

/* 0x8101b70c / 0x8101b728 */
SceMcFreeSpaceSizeChecker::~SceMcFreeSpaceSizeChecker()
{
}

/* 0x8101b748 */
int32_t SceMcFreeSpaceSizeChecker::Run()
{
	SceUInt64 maxSize = 0;
	SceUInt64 freeSize = 0;
	int ret = cmGetDeviceFreeSpace("ux0:", &maxSize, &freeSize);
	if (ret == 0) {
		m_maxSize = maxSize;
		m_freeSize = freeSize;
	}
	return ret;
}

/* 0x8101b79c */
void SceMcFreeSpaceSizeChecker::Finish(int32_t result)
{
	if (IsCanceled())
		result = CM_SIZE_ERROR_CANCELED;
	if (m_callback != NULL)
		m_callback(m_maxSize, m_freeSize, result, m_userData);
}

/* 0x8101b7ce */
SceContentSizePsp2SizeChecker::SceContentSizePsp2SizeChecker(CmPsp2SizeCallback cb, void *userData)
	: paf::job::JobItem("SceContentSizePsp2SizeChecker", NULL),
	  m_appSize(0),
	  m_umassSize(0),
	  m_bookSize(0),
	  m_callback(cb),
	  m_userData(userData)
{
}

/* 0x8101b80a / 0x8101b826 */
SceContentSizePsp2SizeChecker::~SceContentSizePsp2SizeChecker()
{
}

/* 0x8101c014 */
int32_t SceContentSizePsp2SizeChecker::Run()
{
	paf::vector<paf::string> titleIds;
	AppInfoSClientG client;
	bool hasUmass = false;
	bool hasBook = false;

	if (client.Initialize() == 0) {
		LsdbQueryCondition cond;
		cond.key = LSDB_KEY_ORG_PATH;
		cond.op = LSDB_QUERY_OP_LIKE;
		cond.mask = 0;
		cond.next = NULL;
		cond.values.push_back(LsdbValue("gro0:app"));
		cond.values.push_back(LsdbValue("ux0:app"));
		client.FindTitles(&cond, &titleIds, 0);
	}

	int ret = sceSysmoduleLoadModuleInternal(CM_SYSMOD_PROMOTER_UTIL);
	if (ret == 0) {
		ret = scePromoterUtilityInit();
		if (ret == 0) {
			for (paf::vector<paf::string>::iterator it = titleIds.begin();
			     it != titleIds.end(); ++it) {
				if (IsCanceled()) {
					ret = CM_SIZE_ERROR_CANCELED;
					break;
				}
				SceUInt64 appSize = 0;
				ret = calcPsp2AppSize(this, &*it, &appSize);
				if (ret < 0) {
					sce_paf_printf_dummy();
					break;
				}
				m_appSize += appSize;

				if (IsCanceled()) {
					ret = CM_SIZE_ERROR_CANCELED;
					break;
				}
				CmPromoterExtraSizeInfo extra;
				sce_paf_memset(&extra, 0, sizeof(extra));
				ret = ScePromoterUtil_B27DA268(it->c_str(), &extra);
				if (ret != 0) {
					sce_paf_printf_dummy();
					break;
				}
				if (extra.type == 1) {
					if (!hasUmass)
						m_appSize += extra.size;
					hasUmass = true;
				} else if (extra.type == 2) {
					if (!hasBook)
						m_appSize += extra.size;
					hasBook = true;
				}
			}
		}

		if (scePromoterUtilityExit() < 0)
			sce_paf_printf_dummy();
		int unloadRet = sceSysmoduleUnloadModuleInternal(CM_SYSMOD_PROMOTER_UTIL);
		if (ret == 0 && unloadRet < 0)
			ret = unloadRet;
	}

	SceUInt64 saveTotal = 0;
	for (int i = 0; i < 16; ++i) {
		char idxStr[3];
		sce_paf_snprintf(idxStr, sizeof(idxStr), "%02d", i);
		paf::string savePath = paf::string("ux0:") + "user/" + idxStr + "/savedata/";
		if (paf::Dir::IsExist(savePath.c_str())) {
			ret = calcDirSizeRecursive(&savePath, &saveTotal, this, true);
			if (ret < 0)
				return ret;
		}
	}
	m_appSize += saveTotal;

	if (!hasUmass) {
		paf::string umassPath = paf::string("ux0:") + "umass/";
		if (paf::Dir::IsExist(umassPath.c_str())) {
			ret = calcDirSizeRecursive(&umassPath, &m_umassSize, this, true);
			if (ret < 0)
				return ret;
		}
	}

	if (!hasBook) {
		paf::string bookPath = paf::string("ux0:") + "book/";
		if (paf::Dir::IsExist(bookPath.c_str())) {
			ret = calcDirSizeRecursive(&bookPath, &m_bookSize, this, true);
			if (ret < 0)
				return ret;
		}
	}

	return ret;
}

/* 0x8101c8f6 */
void SceContentSizePsp2SizeChecker::Finish(int32_t result)
{
	if (IsCanceled())
		result = CM_SIZE_ERROR_CANCELED;
	if (m_callback != NULL)
		m_callback(m_appSize, m_umassSize, m_bookSize, result, m_userData);
}

/* 0x8101c930 */
SceContentSizePspSizeChecker::SceContentSizePspSizeChecker(CmSizeCheckCallback cb, void *userData)
	: paf::job::JobItem("SceContentSizePspSizeChecker", NULL),
	  m_size(0),
	  m_callback(cb),
	  m_userData(userData)
{
}

SceContentSizePspSizeChecker::~SceContentSizePspSizeChecker()
{
}

/* 0x8101dbf0 */
static int32_t pspCancelCheckCb(void *arg)
{
	if (arg != NULL)
		return static_cast<paf::job::JobItem *>(arg)->IsCanceled();
	return 0;
}

int32_t SceContentSizePspSizeChecker::Run()
{
	return calcPspOrPs1DirSize<false>(this, &m_size, "ux0:pspemu/PSP/GAME/", pspCancelCheckCb);
}

void SceContentSizePspSizeChecker::Finish(int32_t result)
{
	if (IsCanceled())
		result = CM_SIZE_ERROR_CANCELED;
	if (m_callback != NULL)
		m_callback(m_size, result, m_userData);
}

/* 0x8101cce6 */
SceContentSizePs1SizeChecker::SceContentSizePs1SizeChecker(CmSizeCheckCallback cb, void *userData)
	: paf::job::JobItem("SceContentSizePs1SizeChecker", NULL),
	  m_size(0),
	  m_callback(cb),
	  m_userData(userData)
{
}

SceContentSizePs1SizeChecker::~SceContentSizePs1SizeChecker()
{
}

/* 0x8101dbfe */
static int32_t ps1CancelCheckCb(void *arg)
{
	if (arg != NULL)
		return static_cast<paf::job::JobItem *>(arg)->IsCanceled();
	return 0;
}

int32_t SceContentSizePs1SizeChecker::Run()
{
	return calcPspOrPs1DirSize<true>(this, &m_size, "ux0:pspemu/PSP/GAME/", ps1CancelCheckCb);
}

void SceContentSizePs1SizeChecker::Finish(int32_t result)
{
	if (IsCanceled())
		result = CM_SIZE_ERROR_CANCELED;
	if (m_callback != NULL)
		m_callback(m_size, result, m_userData);
}

/* 0x8101d00e */
SceContentSizePsmSizeChecker::SceContentSizePsmSizeChecker(CmSizeCheckCallback cb, void *userData)
	: paf::job::JobItem("SceContentSizePsmSizeChecker", NULL),
	  m_size(0),
	  m_callback(cb),
	  m_userData(userData)
{
}

SceContentSizePsmSizeChecker::~SceContentSizePsmSizeChecker()
{
}

/* 0x8101d07e */
int32_t SceContentSizePsmSizeChecker::Run()
{
	paf::vector<paf::string> titleIds;
	AppInfoSClientG client;

	if (client.Initialize() == 0) {
		LsdbQueryCondition cond;
		cond.key = LSDB_KEY_ORG_PATH;
		cond.op = LSDB_QUERY_OP_LIKE;
		cond.mask = 0;
		cond.next = NULL;
		cond.values.push_back(LsdbValue("ux0:psm"));
		client.FindTitles(&cond, &titleIds, 0);
	}

	int ret = sceSysmoduleLoadModuleInternal(CM_SYSMOD_PROMOTER_UTIL);
	if (ret == 0) {
		ret = scePromoterUtilityInit();
		if (ret == 0) {
			for (paf::vector<paf::string>::iterator it = titleIds.begin();
			     it != titleIds.end(); ++it) {
				if (IsCanceled()) {
					ret = CM_SIZE_ERROR_CANCELED;
					break;
				}
				SceUInt64 size = 0;
				ret = scePromoterUtilityGetSize(it->c_str(), &size);
				if (ret < 0) {
					sce_paf_printf_dummy();
					break;
				}
				m_size += size;
			}
		}

		if (scePromoterUtilityExit() < 0)
			sce_paf_printf_dummy();
		int unloadRet = sceSysmoduleUnloadModuleInternal(CM_SYSMOD_PROMOTER_UTIL);
		if (ret == 0 && unloadRet < 0)
			ret = unloadRet;
	}
	return ret;
}

void SceContentSizePsmSizeChecker::Finish(int32_t result)
{
	if (IsCanceled())
		result = CM_SIZE_ERROR_CANCELED;
	if (m_callback != NULL)
		m_callback(m_size, result, m_userData);
}

/* 0x8101d280 */
SceContentSizePspSavedataSizeChecker::SceContentSizePspSavedataSizeChecker(
	CmSizeCheckCallback cb, void *userData)
	: paf::job::JobItem("SceContentSizePspSavedataSizeChecker", NULL),
	  m_size(0),
	  m_callback(cb),
	  m_userData(userData)
{
}

SceContentSizePspSavedataSizeChecker::~SceContentSizePspSavedataSizeChecker()
{
}

/* 0x8101dc0c */
static int32_t pspSavedataCancelCheckCb(void *arg)
{
	if (arg != NULL)
		return static_cast<paf::job::JobItem *>(arg)->IsCanceled();
	return 0;
}

int32_t SceContentSizePspSavedataSizeChecker::Run()
{
	return calcPspOrPs1DirSize<false>(this, &m_size, "ux0:pspemu/PSP/SAVEDATA/",
					  pspSavedataCancelCheckCb);
}

void SceContentSizePspSavedataSizeChecker::Finish(int32_t result)
{
	if (IsCanceled())
		result = CM_SIZE_ERROR_CANCELED;
	if (m_callback != NULL)
		m_callback(m_size, result, m_userData);
}

/* 0x8101d5a8 */
SceContentSizePs1SavedataSizeChecker::SceContentSizePs1SavedataSizeChecker(
	CmSizeCheckCallback cb, void *userData)
	: paf::job::JobItem("SceContentSizePs1SavedataSizeChecker", NULL),
	  m_size(0),
	  m_callback(cb),
	  m_userData(userData)
{
}

SceContentSizePs1SavedataSizeChecker::~SceContentSizePs1SavedataSizeChecker()
{
}

/* 0x8101dc1a */
static int32_t ps1SavedataCancelCheckCb(void *arg)
{
	if (arg != NULL)
		return static_cast<paf::job::JobItem *>(arg)->IsCanceled();
	return 0;
}

int32_t SceContentSizePs1SavedataSizeChecker::Run()
{
	return calcPspOrPs1DirSize<true>(this, &m_size, "ux0:pspemu/PSP/SAVEDATA/",
					 ps1SavedataCancelCheckCb);
}

void SceContentSizePs1SavedataSizeChecker::Finish(int32_t result)
{
	if (IsCanceled())
		result = CM_SIZE_ERROR_CANCELED;
	if (m_callback != NULL)
		m_callback(m_size, result, m_userData);
}

/* 0x8101d8d0 */
SceContentSizeDownloadDirSizeChecker::SceContentSizeDownloadDirSizeChecker(
	CmSizeCheckCallback cb, void *userData)
	: ContentSizeJobBase("SceContentSizeDownloadDirSizeChecker", cb, userData)
{
	sce_paf_memset(m_mountPoint, 0, sizeof(m_mountPoint));
}

SceContentSizeDownloadDirSizeChecker::~SceContentSizeDownloadDirSizeChecker()
{
}

/* 0x8101d9b6 */
int32_t SceContentSizeDownloadDirSizeChecker::Run()
{
	if (sceAppMgrWorkDirMount(CM_WORK_DIR_MOUNT_ID, m_mountPoint) != 0)
		return 0;

	if (IsCanceled())
		return CM_SIZE_ERROR_CANCELED;

	int ret = 0;
	m_size = 0;
	if (paf::Dir::IsExist("ux0:bgdl")) {
		paf::string bgdlPath("ux0:bgdl");
		ret = calcDirSizeRecursive(&bgdlPath, &m_size, this, true);
	}
	if (ret == 0 && paf::Dir::IsExist("ux0:pspemu/bgdl")) {
		paf::string pspBgdlPath("ux0:pspemu/bgdl");
		ret = calcDirSizeRecursive(&pspBgdlPath, &m_size, this, true);
	}
	return ret;
}

/* 0x8101dac8 */
void SceContentSizeDownloadDirSizeChecker::Finish(int32_t result)
{
	if (m_mountPoint != NULL)
		sceAppMgrUmount(m_mountPoint);
	if (IsCanceled())
		result = CM_SIZE_ERROR_CANCELED;
	if (m_callback != NULL)
		m_callback(m_size, result, m_userData);
}

/* 0x8101dafc */
SceContentSizeThemeSizeChecker::SceContentSizeThemeSizeChecker(
	CmSizeCheckCallback cb, void *userData)
	: paf::job::JobItem("SceContentSizeThemeSizeChecker", NULL),
	  m_size(0),
	  m_callback(cb),
	  m_userData(userData)
{
}

SceContentSizeThemeSizeChecker::~SceContentSizeThemeSizeChecker()
{
}

/* 0x8101db6c */
int32_t SceContentSizeThemeSizeChecker::Run()
{
	AppInfoSClientG client;
	int ret = client.Initialize();
	if (ret == 0) {
		SceInt64 themeSize = client.GetThemesSize();
		if (themeSize >= 0) {
			m_size = (SceUInt64)themeSize;
			ret = 0;
		} else {
			ret = (int)themeSize;
		}
	}
	return ret;
}

void SceContentSizeThemeSizeChecker::Finish(int32_t result)
{
	if (IsCanceled())
		result = CM_SIZE_ERROR_CANCELED;
	if (m_callback != NULL)
		m_callback(m_size, result, m_userData);
}

/* 0x8101dc98 */
SceContentSizeMediaSizeChecker::SceContentSizeMediaSizeChecker(
	int mediaType, CmSizeCheckCallback cb, void *userData)
	: ContentSizeJobBase("SceContentSizeMediaSizeChecker", cb, userData),
	  m_mediaType(mediaType)
{
}

SceContentSizeMediaSizeChecker::~SceContentSizeMediaSizeChecker()
{
}

/* 0x8101dcf8 */
int32_t SceContentSizeMediaSizeChecker::Run()
{
	if (IsCanceled())
		return CM_SIZE_ERROR_CANCELED;

	m_size = 0;
	if (m_mediaType == CM_MEDIA_VIDEO) {
		if (!paf::Dir::IsExist("ux0:video/"))
			return 0;
		paf::string videoPath("ux0:video/");
		return calcDirSizeRecursive(&videoPath, &m_size, this, false);
	}
	return calcMediaDbSize(m_mediaType, &m_size, this);
}

/* 0x8101dda8 */
void SceContentSizeMediaSizeChecker::Finish(int32_t result)
{
	if (IsCanceled())
		result = CM_SIZE_ERROR_CANCELED;
	if (m_callback != NULL)
		m_callback(m_size, result, m_userData);
}
