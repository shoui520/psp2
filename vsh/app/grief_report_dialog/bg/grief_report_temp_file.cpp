/*
 * Temporary grief report payload file reader: mounts work directory 203,
 * reads grief_report.tmp into the caller's typed buffer, removes the file,
 * and unmounts (0x81001614..0x81002818).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string.h>
#include <std/string>
#include <common/shared_ptr.h>
#include <file/localfile.h>
#include "grief_report_bg.h"

extern "C" {
int sceAppMgrWorkDirMount(int id, char *mountPoint);
int sceAppMgrUmount(const char *mountPoint);
}

using namespace paf;

namespace {

enum {
	GRIEF_WORKDIR_ID = 203,
	GRIEF_APPMGR_ALREADY_MOUNTED = (int)0x80800003
};

char s_mountPoint[16];
common::SharedPtr<File> s_tempFile;

__attribute__((noinline)) string mountGriefWorkDir()
{
	sce_paf_memset(s_mountPoint, 0, sizeof(s_mountPoint));
	int ret = sceAppMgrWorkDirMount(GRIEF_WORKDIR_ID, s_mountPoint);
	if (ret >= 0 || ret == GRIEF_APPMGR_ALREADY_MOUNTED)
		return string(s_mountPoint);
	return string((const char *)NULL);
}

template <size_t MaxSize, bool StrictLess>
__attribute__((always_inline)) inline int readTempFileImpl(const char *path, int expectedSize,
							   void *outBuf)
{
	(void)path;
	int err = 0;
	common::SharedPtr<File> file;
	string filePath;
	filePath = mountGriefWorkDir();
	if (filePath.size() == 0)
		return GRIEF_BG_ERR_MOUNT_FAILED;

	filePath += "grief_report.tmp";
	file = LocalFile::Open(filePath.c_str(), 1, 6, &err);

	int readBytes = 0;
	if (err == 0) {
		int64_t fileSize = file->GetFileSize();
		bool withinLimit = StrictLess ? (fileSize < (int64_t)MaxSize)
					      : (fileSize <= (int64_t)MaxSize);
		if (withinLimit) {
			if (fileSize != 0) {
				if (file.get() != NULL) {
					readBytes = file->Read(outBuf, MaxSize);
					if (readBytes <= 0)
						err = readBytes;
				}
			} else {
				err = GRIEF_BG_ERR_TEMP_EMPTY;
			}
		} else {
			err = GRIEF_BG_ERR_TEMP_TOO_LARGE;
		}
	}

	if (file.get() != NULL)
		file->Close();

	if (LocalFile::IsFile(filePath.c_str()))
		LocalFile::RemoveFile(filePath.c_str());

	sceAppMgrUmount(s_mountPoint);

	if (err != 0)
		return err;

	if (readBytes != expectedSize) {
		sce_paf_memset(outBuf, 0, MaxSize);
		return GRIEF_BG_ERR_TEMP_SIZE_MISMATCH;
	}
	return err;
}

} /* namespace */

int griefReadGroupMessageTempFile(const char *path, int expectedSize, void *outBuf)
{
	return readTempFileImpl<GRIEF_DATA_SIZE_GROUP_MESSAGE, false>(path, expectedSize, outBuf);
}

int griefReadUserProfileTempFile(const char *path, int expectedSize, void *outBuf)
{
	return readTempFileImpl<GRIEF_DATA_SIZE_USER_PROFILE, false>(path, expectedSize, outBuf);
}

int griefReadGameAlertTempFile(const char *path, int expectedSize, void *outBuf)
{
	return readTempFileImpl<GRIEF_DATA_SIZE_GAME_ALERT, false>(path, expectedSize, outBuf);
}

int griefReadActivityTempFile(const char *path, int expectedSize, void *outBuf)
{
	return readTempFileImpl<GRIEF_DATA_SIZE_ACTIVITY, true>(path, expectedSize, outBuf);
}

int griefReadGeneralTempFile(const char *path, int expectedSize, void *outBuf)
{
	return readTempFileImpl<GRIEF_DATA_SIZE_GENERAL, false>(path, expectedSize, outBuf);
}
