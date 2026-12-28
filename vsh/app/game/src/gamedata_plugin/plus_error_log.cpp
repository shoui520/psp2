/*
 * SceGameDataPlugin: PlayStation Plus Auto-Upload error log & backup helpers
 * (0x810a08e6..0x810a4be4).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/string>
#include <common/string_util.h>
#include <datetime/datetime.h>
#include <file/localfile.h>
#include <dir/dir.h>
#include <thread/thread.h>

#include "plus_local_backup.h"

extern "C" {
int32_t sceAppMgrGetUserDirPath(int32_t type, char *buf, uint32_t bufSize);
}

#define PLUS_ERR_INVALID_ARG    ((int32_t)0x801048C0u)
#define PLUS_ERR_INTERNAL       ((int32_t)0x801048C1u)
#define PLUS_ERR_IO             ((int32_t)0x801048C2u)
#define PLUS_ERR_COUNT_OVERFLOW ((int32_t)0x801048C4u)
#define PLUS_ERR_BAD_MAGIC      ((int32_t)0x801048C5u)
#define PLUS_ERR_NOT_FOUND      ((int32_t)0x801048DCu)
#define PLUS_ERR_BAD_TITLE_ID   ((int32_t)0x801048E1u)

#define ERROR_LOG_MAX_ENTRIES   100u

struct PlusErrorLogHeader {
	PlusErrorLogHeader() : version(0), count(0), dateTime(0, 0, 0, 0, 0, 0, 0) {}

	char magic[4];
	uint32_t version;
	uint32_t count;
	paf::datetime::DateTime dateTime;
	uint8_t reserved[32];
};
typedef char PlusErrorLogHeaderSize[sizeof(PlusErrorLogHeader) == 0x44 ? 1 : -1];

struct PlusErrorLogRecord {
	PlusErrorLogRecord() : dateTime(0, 0, 0, 0, 0, 0, 0) {}

	uint8_t header[0x50];
	int32_t errorCode;
	paf::datetime::DateTime dateTime;
	uint8_t tail[0x16C - 0x54 - sizeof(paf::datetime::DateTime)];
};
typedef char PlusErrorLogRecordSize[sizeof(PlusErrorLogRecord) == 0x16C ? 1 : -1];

#ifndef PLUS_AUTO_UPLOAD_ENABLE_ERROR_LOG
static paf::thread::RMutex s_errorLogSdMutex("SceGameDataSDList", 0);
#endif

#ifndef PLUS_AUTO_UPLOAD_ENABLE_ERROR_LOG
static
#endif
int32_t plusGetSavedataPlusDir(paf::string *outPath)
{
	char userDir[32];
	sce_paf_memset(userDir, 0, sizeof(userDir));
	int32_t ret = sceAppMgrGetUserDirPath(2, userDir, sizeof(userDir));
	if (ret < 0)
		return ret;
	*outPath = userDir;
	*outPath += "/savedata_plus";
	return 0;
}

static inline __attribute__((always_inline)) int32_t plusGenerateTrashName(const char *dirPath, const char *prefix,
				     char *outName, uint32_t outSize)
{
	paf::datetime::DateTime now = paf::datetime::DateTime::UTC();
	sce_paf_snprintf(outName, outSize, "%s%04u%02u%02u%02u%02u%02u%08u",
			 prefix, now.m_year, now.m_month, now.m_day,
			 now.m_hour, now.m_minute, now.m_second, now.m_microsecond);
	(void)dirPath;
	return 0;
}

static bool plusValidateTitleId(const paf::string &titleId)
{
	if (titleId.size() != 9)
		return false;
	const char *s = titleId.c_str();
	for (int32_t i = 0; i < 4; ++i) {
		if (s[i] < 'A' || s[i] > 'Z')
			return false;
	}
	for (int32_t i = 4; i < 9; ++i) {
		if (s[i] < '0' || s[i] > '9')
			return false;
	}
	return true;
}

__attribute__((noinline))
int32_t plusRebuildAllErrorLog(uint8_t *outIoError)
{
	paf::string baseDir;
	int32_t ret = plusGetSavedataPlusDir(&baseDir);
	if (ret < 0)
		return ret;

#if defined(PLUS_ERROR_LOG_STRING_PATHS)
	paf::string autoUploadDir = baseDir + paf::string("/auto_upload");
	paf::string allPath = autoUploadDir + paf::string("/all_error_log.dat", sce_paf_strlen("/all_error_log.dat"));
	paf::string oldPath = autoUploadDir + paf::string("/old_error_log.dat", sce_paf_strlen("/old_error_log.dat"));
	paf::string upPath = autoUploadDir + paf::string("/up_error_log.dat");
#else
	paf::string autoUploadDir = baseDir + "/auto_upload";
	paf::string allPath = autoUploadDir + "/all_error_log.dat";
	paf::string oldPath = autoUploadDir + "/old_error_log.dat";
	paf::string upPath = autoUploadDir + "/up_error_log.dat";
#endif

	paf::LocalFileStat st;
	bool hasExistingAll = true;
	if (paf::LocalFile::Getstat(oldPath.c_str(), &st) != 0) {
		hasExistingAll = (paf::LocalFile::Getstat(allPath.c_str(), &st) >= 0);
	} else {
		if (paf::LocalFile::Getstat(allPath.c_str(), &st) != 0)
			ret = paf::LocalFile::RenameFile(oldPath.c_str(), allPath.c_str());
		else
			ret = paf::LocalFile::RemoveFile(oldPath.c_str());
		if (ret < 0)
			return ret;
	}

	ret = paf::LocalFile::Getstat(upPath.c_str(), &st);
	if (ret < 0)
		return 0;

	paf::common::SharedPtr<paf::File> upFile =
		paf::LocalFile::Open(upPath.c_str(), 515, 6, &ret);
	if (ret < 0) {
		if (outIoError != NULL)
			*outIoError = 1;
		return ret;
	}

	PlusErrorLogHeader upHdr;
	sce_paf_memset(&upHdr, 0, sizeof(upHdr));
	int32_t nread = upFile->Read(&upHdr, sizeof(upHdr));
	if (nread != (int32_t)sizeof(upHdr)) {
		upFile->Close();
		ret = (nread < 0) ? nread : PLUS_ERR_IO;
		if (outIoError != NULL)
			*outIoError = 1;
		return ret;
	}

	paf::common::SharedPtr<paf::File> allFile;
	uint32_t existingCount = 0;
	if (hasExistingAll) {
		allFile = paf::LocalFile::Open(allPath.c_str(), 515, 6, &ret);
#if defined(PLUS_ERROR_LOG_STRING_PATHS)
		if (ret < 0) {
			if (outIoError != NULL)
				*outIoError = 1;
			return ret;
		}
		PlusErrorLogHeader allHdr;
		sce_paf_memset(&allHdr, 0, sizeof(allHdr));
		int32_t hdrRead = allFile->Read(&allHdr, sizeof(allHdr));
		if (hdrRead != (int32_t)sizeof(allHdr)) {
			upFile->Close();
			allFile->Close();
			if (outIoError != NULL)
				*outIoError = 1;
			return hdrRead < 0 ? hdrRead : PLUS_ERR_IO;
		}
		if (!(allHdr.dateTime < upHdr.dateTime)) {
			allFile->Close();
			upFile->Close();
			return 0;
		}
		existingCount = allHdr.count;
#else
		if (ret >= 0) {
			PlusErrorLogHeader allHdr;
			sce_paf_memset(&allHdr, 0, sizeof(allHdr));
			int32_t hdrRead = allFile->Read(&allHdr, sizeof(allHdr));
			if (hdrRead == (int32_t)sizeof(allHdr) &&
			    sce_paf_strncmp(allHdr.magic, "SDAE", 4) == 0 &&
			    allHdr.count <= ERROR_LOG_MAX_ENTRIES) {
				existingCount = allHdr.count;
			} else {
				allFile->Close();
				allFile = paf::common::SharedPtr<paf::File>();
				hasExistingAll = false;
			}
		} else {
			hasExistingAll = false;
		}
#endif
	}

#if defined(PLUS_ERROR_LOG_STRING_PATHS)
	paf::string workDir = baseDir + paf::string("/work", sce_paf_strlen("/work"));
#else
	paf::string workDir = baseDir + "/work";
#endif
	if (!paf::LocalFile::Exists(workDir.c_str())) {
		extern int plusCreateDirRecursive(const char *path);
		ret = plusCreateDirRecursive(workDir.c_str());
		if (ret < 0) {
			if (allFile.get() != NULL)
				allFile->Close();
			upFile->Close();
			return ret;
		}
	}

#if defined(PLUS_ERROR_LOG_STRING_PATHS)
	paf::string workAllPath = workDir + paf::string("/all_error_log.dat", sce_paf_strlen("/all_error_log.dat"));
#else
	paf::string workAllPath = workDir + "/all_error_log.dat";
#endif
	if (paf::LocalFile::Getstat(workAllPath.c_str(), &st) == 0) {
		ret = paf::LocalFile::RemoveFile(workAllPath.c_str());
		if (ret < 0) {
			char trashName[32];
			ret = plusGenerateTrashName(workAllPath.c_str(), "_SDAE_", trashName, sizeof(trashName));
			if (ret < 0) {
				if (allFile.get() != NULL)
					allFile->Close();
				upFile->Close();
				return ret;
			}
#if defined(PLUS_ERROR_LOG_STRING_PATHS)
			paf::string trashPath = workDir + paf::string("/", sce_paf_strlen("/")) + paf::string(trashName, sce_paf_strlen(trashName));
#else
			paf::string trashPath = workDir + "/" + trashName;
#endif
			ret = paf::LocalFile::RenameFile(workAllPath.c_str(), trashPath.c_str());
			if (ret < 0) {
				if (allFile.get() != NULL)
					allFile->Close();
				upFile->Close();
				return ret;
			}
		}
	}

	paf::common::SharedPtr<paf::File> outFile =
		paf::LocalFile::Open(workAllPath.c_str(), 515, 6, &ret);
	if (ret < 0) {
		if (allFile.get() != NULL)
			allFile->Close();
		upFile->Close();
		return ret;
	}

	PlusErrorLogRecord rec;
	PlusErrorLogHeader outHdr;
	paf::LocalFileStat chst;
	sce_paf_memset(&chst, 0, sizeof(chst));
	chst.st_size = sizeof(PlusErrorLogHeader) + ERROR_LOG_MAX_ENTRIES * sizeof(PlusErrorLogRecord);
	ret = paf::LocalFile::Chstat(workAllPath.c_str(), &chst, 4);
	if (ret < 0) {
		if (allFile.get() != NULL)
			allFile->Close();
		upFile->Close();
		outFile->Close();
		return ret;
	}

	sce_paf_memset(&outHdr, 0, sizeof(outHdr));
	int32_t nw = outFile->Write(&outHdr, sizeof(outHdr));
	if (nw != (int32_t)sizeof(outHdr)) {
		ret = (nw < 0) ? nw : PLUS_ERR_IO;
		if (outIoError != NULL)
			*outIoError = 1;
		if (allFile.get() != NULL)
			allFile->Close();
		upFile->Close();
		outFile->Close();
		return ret;
	}

	sce_paf_memset(&rec, 0, sizeof(rec));
	for (uint32_t i = 0; i < ERROR_LOG_MAX_ENTRIES; ++i) {
		nw = outFile->Write(&rec, sizeof(rec));
		if (nw != (int32_t)sizeof(rec)) {
			ret = (nw < 0) ? nw : PLUS_ERR_IO;
			if (outIoError != NULL)
				*outIoError = 1;
			if (allFile.get() != NULL)
				allFile->Close();
			upFile->Close();
			outFile->Close();
			return ret;
		}
	}

	if (outFile->Seek(0, 0) < 0) {
		if (outIoError != NULL)
			*outIoError = 1;
		if (allFile.get() != NULL)
			allFile->Close();
		upFile->Close();
		outFile->Close();
		return PLUS_ERR_IO;
	}

	sce_paf_memset(&outHdr, 0, sizeof(outHdr));
	sce_paf_memcpy(outHdr.magic, "SDAE", 4);
	outHdr.version = 1;
	outHdr.dateTime = upHdr.dateTime;
	nw = outFile->Write(&outHdr, sizeof(outHdr));
	if (nw != (int32_t)sizeof(outHdr)) {
		ret = (nw < 0) ? nw : PLUS_ERR_IO;
		if (outIoError != NULL)
			*outIoError = 1;
		if (allFile.get() != NULL)
			allFile->Close();
		upFile->Close();
		outFile->Close();
		return ret;
	}

	int64_t upSize = upFile->Seek(0, 2);
	if (upSize < 0) {
		if (outIoError != NULL)
			*outIoError = 1;
		if (allFile.get() != NULL)
			allFile->Close();
		upFile->Close();
		outFile->Close();
		return (int32_t)upSize;
	}

	uint32_t writtenCount = 0;
	for (uint32_t i = 0; i < upHdr.count; ++i) {
		if (upSize < (int64_t)(sizeof(PlusErrorLogHeader) + sizeof(PlusErrorLogRecord))) {
			if (outIoError != NULL)
				*outIoError = 1;
			if (allFile.get() != NULL)
				allFile->Close();
			upFile->Close();
			outFile->Close();
			return PLUS_ERR_IO;
		}
		upSize = upFile->Seek((int64_t)(sizeof(PlusErrorLogHeader) + i * sizeof(PlusErrorLogRecord)), 0);
		if (upSize < 0) {
			if (outIoError != NULL)
				*outIoError = 1;
			if (allFile.get() != NULL)
				allFile->Close();
			upFile->Close();
			outFile->Close();
			return (int32_t)upSize;
		}
		sce_paf_memset(&rec, 0, sizeof(rec));
		nread = upFile->Read(&rec, sizeof(rec));
		if (nread != (int32_t)sizeof(rec)) {
			ret = (nread < 0) ? nread : PLUS_ERR_IO;
			if (outIoError != NULL)
				*outIoError = 1;
			if (allFile.get() != NULL)
				allFile->Close();
			upFile->Close();
			outFile->Close();
			return ret;
		}
		if (rec.errorCode != 0) {
			nw = outFile->Write(&rec, sizeof(rec));
			if (nw != (int32_t)sizeof(rec)) {
				ret = (nw < 0) ? nw : PLUS_ERR_IO;
				if (outIoError != NULL)
					*outIoError = 1;
				if (allFile.get() != NULL)
					allFile->Close();
				upFile->Close();
				outFile->Close();
				return ret;
			}
			++writtenCount;
			if (writtenCount == ERROR_LOG_MAX_ENTRIES)
				break;
		}
	}

	uint32_t copyOld = ERROR_LOG_MAX_ENTRIES - writtenCount;
	if (existingCount < copyOld)
		copyOld = existingCount;
	if (hasExistingAll && copyOld != 0) {
		for (uint32_t i = 0; i < copyOld; ++i) {
			sce_paf_memset(&rec, 0, sizeof(rec));
			nread = allFile->Read(&rec, sizeof(rec));
			if (nread != (int32_t)sizeof(rec)) {
				ret = (nread < 0) ? nread : PLUS_ERR_IO;
				if (outIoError != NULL)
					*outIoError = 1;
				allFile->Close();
				upFile->Close();
				outFile->Close();
				return ret;
			}
			if (outFile->Write(&rec, sizeof(rec)) != (int32_t)sizeof(rec)) {
				if (outIoError != NULL)
					*outIoError = 1;
				allFile->Close();
				upFile->Close();
				outFile->Close();
				return PLUS_ERR_IO;
			}
		}
	}

	if (outFile->Seek(0, 0) < 0) {
		if (outIoError != NULL)
			*outIoError = 1;
		if (allFile.get() != NULL)
			allFile->Close();
		upFile->Close();
		outFile->Close();
		return PLUS_ERR_IO;
	}
	outHdr.count = writtenCount + copyOld;
	nw = outFile->Write(&outHdr, sizeof(outHdr));
	if (nw != (int32_t)sizeof(outHdr)) {
		ret = (nw < 0) ? nw : PLUS_ERR_IO;
		if (outIoError != NULL)
			*outIoError = 1;
		if (allFile.get() != NULL)
			allFile->Close();
		upFile->Close();
		outFile->Close();
		return ret;
	}

	if (allFile.get() != NULL)
		allFile->Close();
	upFile->Close();
	outFile->Close();

	if (hasExistingAll) {
		ret = paf::LocalFile::RenameFile(allPath.c_str(), oldPath.c_str());
		if (ret < 0)
			return ret;
	}
	return paf::LocalFile::RenameFile(workAllPath.c_str(), allPath.c_str());
}

int32_t plusGetErrorLogEntry(uint32_t index, void *outEntry, uint8_t mode, uint8_t *outIoError)
{
	paf::string baseDir;
	int32_t ret = plusGetSavedataPlusDir(&baseDir);
	if (ret < 0)
		return ret;

	paf::string path = baseDir + "/auto_upload";
	if (mode != 0)
		path += "/all_error_log.dat";
	else
		path += "/up_error_log.dat";

	paf::LocalFileStat st;
	ret = paf::LocalFile::Getstat(path.c_str(), &st);
	if (ret != 0) {
		if (outIoError != NULL)
			*outIoError = 1;
		return ret;
	}

	paf::common::SharedPtr<paf::File> file =
		paf::LocalFile::Open(path.c_str(), 515, 6, &ret);
	if (ret < 0) {
		if (outIoError != NULL)
			*outIoError = 1;
		return ret;
	}

	PlusErrorLogHeader hdr;
	sce_paf_memset(&hdr, 0, sizeof(hdr));
	int32_t nread = file->Read(&hdr, sizeof(hdr));
	if (nread != (int32_t)sizeof(hdr)) {
		file->Close();
		if (outIoError != NULL)
			*outIoError = 1;
		return (nread < 0) ? nread : PLUS_ERR_IO;
	}

	const char *expectedMagic = (mode != 0) ? "SDAE" : "SDUE";
	if (sce_paf_strncmp(hdr.magic, expectedMagic, 4) != 0) {
		file->Close();
		return PLUS_ERR_BAD_MAGIC;
	}
	if (hdr.count > ERROR_LOG_MAX_ENTRIES) {
		file->Close();
		return PLUS_ERR_COUNT_OVERFLOW;
	}
	if (index >= hdr.count) {
		file->Close();
		return PLUS_ERR_NOT_FOUND;
	}

	for (uint32_t i = 0; i <= index; ++i) {
		PlusErrorLogRecord rec;
		sce_paf_memset(&rec, 0, sizeof(rec));
		nread = file->Read(&rec, sizeof(rec));
		if (nread != (int32_t)sizeof(rec)) {
			file->Close();
			if (outIoError != NULL)
				*outIoError = 1;
			return (nread < 0) ? nread : PLUS_ERR_IO;
		}
		if (i == index) {
			if (outEntry != NULL)
				sce_paf_memcpy(outEntry, &rec, sizeof(rec));
			break;
		}
	}

	file->Close();
	return 0;
}

int32_t plusGetErrorLogHeader(void *outHeader, uint8_t *outIoError)
{
	if (outHeader == NULL)
		return PLUS_ERR_INVALID_ARG;

	paf::string baseDir;
	int32_t ret = plusGetSavedataPlusDir(&baseDir);
	if (ret < 0)
		return ret;

	paf::LocalFileStat st;
	uint8_t ioErr = 0;

	paf::string upPath = baseDir + "/auto_upload/up_error_log.dat";
	int32_t upRet = PLUS_ERR_NOT_FOUND;
	if (paf::LocalFile::Getstat(upPath.c_str(), &st) == 0) {
		paf::common::SharedPtr<paf::File> upFile =
			paf::LocalFile::Open(upPath.c_str(), 515, 6, &upRet);
		if (upRet >= 0) {
			PlusErrorLogHeader upHdr;
			sce_paf_memset(&upHdr, 0, sizeof(upHdr));
			int32_t nread = upFile->Read(&upHdr, sizeof(upHdr));
			upFile->Close();
			if (nread != (int32_t)sizeof(upHdr)) {
				upRet = (nread < 0) ? nread : PLUS_ERR_IO;
				ioErr = 1;
			} else if (sce_paf_strncmp(upHdr.magic, "SDUE", 4) != 0) {
				upRet = PLUS_ERR_BAD_MAGIC;
			} else if (upHdr.count > ERROR_LOG_MAX_ENTRIES) {
				upRet = PLUS_ERR_COUNT_OVERFLOW;
			} else {
				sce_paf_memset(outHeader, 0, sizeof(upHdr));
				sce_paf_memcpy(outHeader, &upHdr, sizeof(upHdr));
				if (upHdr.count != 0)
					return 0;
			}
		} else {
			ioErr = 1;
		}
	}

	paf::string allPath = baseDir + "/auto_upload/all_error_log.dat";
	if (paf::LocalFile::Getstat(allPath.c_str(), &st) == 0) {
		int32_t allRet = 0;
		paf::common::SharedPtr<paf::File> allFile =
			paf::LocalFile::Open(allPath.c_str(), 515, 6, &allRet);
		if (allRet >= 0) {
			PlusErrorLogHeader allHdr;
			sce_paf_memset(&allHdr, 0, sizeof(allHdr));
			int32_t nread = allFile->Read(&allHdr, sizeof(allHdr));
			allFile->Close();
			if (nread == (int32_t)sizeof(allHdr) &&
			    sce_paf_strncmp(allHdr.magic, "SDAE", 4) == 0 &&
			    allHdr.count <= ERROR_LOG_MAX_ENTRIES) {
				sce_paf_memset(outHeader, 0, sizeof(allHdr));
				sce_paf_memcpy(outHeader, &allHdr, sizeof(allHdr));
				return 0;
			}
		} else {
			ioErr = 1;
		}
	}

	if (outIoError != NULL)
		*outIoError = ioErr;
	return upRet;
}

int32_t plusGetErrorLogCount(uint8_t *inOutMode, uint32_t *outCount, uint8_t *outIoError)
{
	*inOutMode = 1;
	*outCount = 0;

	paf::string baseDir;
	if (plusGetSavedataPlusDir(&baseDir) < 0)
		return PLUS_ERR_INTERNAL;

	paf::string autoUploadDir = baseDir + "/auto_upload";
	paf::string allPath = autoUploadDir + "/all_error_log.dat";
	paf::string upPath = autoUploadDir + "/up_error_log.dat";
	paf::LocalFileStat st;
	uint8_t ioErr = 0;

	int32_t ret = plusRebuildAllErrorLog(&ioErr);
	if (ret >= 0 && paf::LocalFile::Getstat(allPath.c_str(), &st) == 0) {
		paf::common::SharedPtr<paf::File> allFile =
			paf::LocalFile::Open(allPath.c_str(), 515, 6, &ret);
		if (ret >= 0) {
			PlusErrorLogHeader allHdr;
			sce_paf_memset(&allHdr, 0, sizeof(allHdr));
			int32_t nread = allFile->Read(&allHdr, sizeof(allHdr));
			allFile->Close();
			if (nread == (int32_t)sizeof(allHdr) &&
			    sce_paf_strncmp(allHdr.magic, "SDAE", 4) == 0 &&
			    allHdr.count <= ERROR_LOG_MAX_ENTRIES) {
				if (allHdr.count != 0)
					*outCount = allHdr.count;
				return 0;
			}
		}
	}

	if (paf::LocalFile::Getstat(upPath.c_str(), &st) == 0) {
		int32_t upRet = 0;
		paf::common::SharedPtr<paf::File> upFile =
			paf::LocalFile::Open(upPath.c_str(), 515, 6, &upRet);
		if (upRet >= 0) {
			PlusErrorLogHeader upHdr;
			sce_paf_memset(&upHdr, 0, sizeof(upHdr));
			int32_t nread = upFile->Read(&upHdr, sizeof(upHdr));
			upFile->Close();
			if (nread == (int32_t)sizeof(upHdr) &&
			    sce_paf_strncmp(upHdr.magic, "SDUE", 4) == 0 &&
			    upHdr.count <= ERROR_LOG_MAX_ENTRIES &&
			    upHdr.count != 0) {
				*inOutMode = 0;
				*outCount = upHdr.count;
				return 0;
			}
		} else {
			ioErr = 1;
		}
	}

	if (outIoError != NULL)
		*outIoError = ioErr;
	return (ret < 0) ? ret : PLUS_ERR_NOT_FOUND;
}

int32_t plusDeleteLocalBackupAllUsers(const paf::string &titleId)
{
	if (!plusValidateTitleId(titleId))
		return PLUS_ERR_BAD_TITLE_ID;

	for (int32_t i = 0; i < 64; ++i) {
		paf::string userId = paf::common::FormatString("%02d", i);
		plusLocalBackupDeleteForUser(titleId, userId);
	}
	return 0;
}
