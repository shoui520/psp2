/*
 * dbsetup_recovery.cpp: static database recovery helpers linked with dbsetup
 * into VSH services (e.g. SceAvMediaService).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <file/localfile.h>
#include <thread/thread.h>
#include "dbsetup.h"

#define DBRECOVERY_ERR_INVALID_ARG	(-2146411007)	/* 0x80105E01 */
#define DBRECOVERY_ERR_PATH_TOO_LONG	(-2146411006)	/* 0x80105E02 */

#define DBRECOVERY_ERR_SETUP_CORRUPT_0	(-2146411025)	/* 0x80105DEF */
#define DBRECOVERY_ERR_SETUP_CORRUPT_1	(-2146411023)	/* 0x80105DF1 */

#define DBRECOVERY_ERRFILE_PATH		"ur0:shell/db/dbr.db-err"
#define DBRECOVERY_FLAG_CORRUPT		((int)0xCAFE0200)
#define DBRECOVERY_CORRUPT_MAGIC	((int)0xFEE10001)

static paf::thread::Mutex s_dbRecoveryIntegrityMutex("SceDbRecoveryCheckIntegrity", 0);

static __attribute__((noinline)) int dbRecoverySetErrorFlags(int flags)
{
	paf::LocalFile file;
	paf::LocalFile::OpenArg arg;
	int val = 0;

	arg.file_type = paf::File::Type_Local;
	arg.filename = DBRECOVERY_ERRFILE_PATH;
	arg.flag = 0x203;	/* SCE_O_RDWR | SCE_O_CREAT */
	arg.mode = 0x106;	/* 0606 / RW */

	int err = file.Open(&arg);
	if (err != 0)
		return err;

	file.Read(&val, sizeof(val));
	val |= flags;
	file.Seek(0, 0);
	int wr = file.Write(&val, sizeof(val));
	file.Close();
	return wr;
}

static __attribute__((noinline)) int dbRecoveryClassifySetupError(int err, int *outAction)
{
	if (outAction == NULL)
		return err;

	if ((unsigned char)err == 10) {
		*outAction = 1;
		return 1;
	}
	if (err > DBRECOVERY_ERR_SETUP_CORRUPT_1) {
		switch (err) {
		case 0:
			*outAction = 3;
			return 3;
		case 11:
		case 14:
		case 16:
		case 24:
		case 26:
			*outAction = 1;
			return 1;
		default:
			*outAction = 2;
			return 2;
		}
	}
	if (err <= DBRECOVERY_ERR_SETUP_CORRUPT_0) {
		*outAction = 2;
		return 2;
	}
	*outAction = 1;
	return 1;
}

static __attribute__((noinline)) int dbRecoveryWriteCorruptMarker(const char *dbPath, int writeMagic)
{
	paf::LocalFile file;
	paf::LocalFile::OpenArg arg;
	char markerPath[140];

	if (dbPath == NULL)
		return DBRECOVERY_ERR_INVALID_ARG;
	if (sce_paf_strlen(dbPath) > 0x80)
		return DBRECOVERY_ERR_PATH_TOO_LONG;

	sce_paf_memset(markerPath, 0, 0x8A);
	sce_paf_strncpy(markerPath, dbPath, 0x89);
	size_t len = sce_paf_strlen(markerPath);
	sce_paf_strncat(markerPath, "-corrupt", 137 - len);

	arg.file_type = paf::File::Type_Local;
	arg.filename = markerPath;
	arg.flag = 0x603;	/* SCE_O_RDWR | SCE_O_CREAT | SCE_O_TRUNC */
	arg.mode = 0x106;

	int err = file.Open(&arg);
	if (err != 0)
		return err;

	if (writeMagic != 0) {
		int magic = DBRECOVERY_CORRUPT_MAGIC;
		int wr = file.Write(&magic, sizeof(magic));
		if (wr < 0)
			return wr;
	}
	file.Close();
	return 0;
}

extern "C" int dbSetupHandleRecoveryError(int setupError, const char *dbPath, int *outAction)
{
	if (outAction == NULL)
		return DBRECOVERY_ERR_INVALID_ARG;

	dbRecoveryClassifySetupError(setupError, outAction);
	if (*outAction != 1)
		return 0;

	int err = dbRecoveryWriteCorruptMarker(dbPath, 0);
	if (err >= 0) {
		dbRecoverySetErrorFlags(DBRECOVERY_FLAG_CORRUPT);
		return 0;
	}
	return err;
}
