/*
 * grief_report_launch.cpp: writes the reported message to grief_report.tmp,
 * copies its attachment next to it and opens psgr:send
 * (ScePsnMail 0x810A39A8..0x810A4C2C).
 */
#include "grief_report_launch.h"

#include <appmgr.h>
#include <std/string>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <common/shared_ptr.h>
#include <file/localfile.h>

extern "C" {
int sceAppMgrWorkDirMount(unsigned int mountId, char *mountPoint);
int sceAppMgrUmount(const char *mountPoint);
}

enum {
	GRIEF_REPORT_WORKDIR_ID = 203,
	GRIEF_REPORT_APPMGR_ALREADY_MOUNTED = (int)0x80800003,
	GRIEF_REPORT_LAUNCH_FLAGS = 0x60000,
	GRIEF_REPORT_COPY_BUFFER_SIZE = 0x1000,
	GRIEF_REPORT_TYPE_GROUP_MESSAGE = 1,
	GRIEF_REPORT_TYPE_INVITATION = 4,
	GRIEF_REPORT_TYPE_GAME_ALERT = 5
};

static char s_mountPoint[16];
static paf::common::SharedPtr<paf::File> s_reportFile;

static paf::string MountWorkDir()
{
	sce_paf_memset(s_mountPoint, 0, sizeof(s_mountPoint));
	int ret = sceAppMgrWorkDirMount(GRIEF_REPORT_WORKDIR_ID, s_mountPoint);
	if (ret < 0 && ret != GRIEF_REPORT_APPMGR_ALREADY_MOUNTED)
		return paf::string(static_cast<const char *>(NULL));
	return paf::string(s_mountPoint);
}

static int CopyFile(const char *srcPath, const char *dstPath)
{
	int srcErr = 0;
	int dstErr = 0;
	paf::common::SharedPtr<paf::File> src = paf::LocalFile::Open(srcPath, 1, 0, &srcErr);
	paf::common::SharedPtr<paf::File> dst = paf::LocalFile::Open(dstPath, 0x603, 6, &dstErr);

	if (src.get() == NULL)
		return srcErr;
	if (dst.get() == NULL)
		return dstErr;

	void *buf = sce_paf_malloc(GRIEF_REPORT_COPY_BUFFER_SIZE);
	if (buf == NULL)
		return GRIEF_REPORT_ERR_NO_MEMORY;

	for (;;) {
		sce_paf_memset(buf, 0, sizeof(buf));
		int readSize = src->Read(buf, GRIEF_REPORT_COPY_BUFFER_SIZE);
		if (readSize <= 0) {
			srcErr = 0;
			break;
		}
		if (dst->Write(buf, readSize) != readSize) {
			srcErr = GRIEF_REPORT_ERR_WRITE;
			break;
		}
	}
	src->Close();
	dst->Close();
	sce_paf_free(buf);
	return 0;
}

static int WriteGroupMessage(const GriefInputGroupMessage *data, int *outSize)
{
	int err = 0;
	paf::string path;

	path = MountWorkDir();
	if (path.size() == 0)
		return GRIEF_REPORT_ERR_STATE;

	path.append("grief_report.tmp");
	paf::common::SharedPtr<paf::File> file;
	file = paf::LocalFile::Open(path.c_str(), 0x602, 6, &err);
	if (err == 0) {
		int written = 0;
		if (file.get() != NULL && (written = file->Write(data, sizeof(*data))) <= 0) {
			err = written;
		} else {
			*outSize = written;
			if (data != NULL && sce_paf_strlen(data->attachPath) != 0 &&
			    data->attachSize != 0)
				err = CopyFile(data->attachPath,
					       "ur0:/temp/grief_report/grief_report_attach.tmp");
		}
	}
	if (file.get() != NULL)
		file->Close();
	sceAppMgrUmount(s_mountPoint);
	return err;
}

static int LaunchApp(const char *reportPath, int reportSize, int reportType)
{
	(void)reportPath;
	char numBuf[64];
	sce_paf_memset(numBuf, 0, sizeof(numBuf));

	paf::string uri;
	uri = "psgr:send";
	uri.append("?");
	uri.append("type");
	uri.append("=");
	sce_paf_snprintf(numBuf, sizeof(numBuf), "%d", reportType);
	uri.append(numBuf);
	uri.append("&");
	uri.append("temppath");
	uri.append("=");
	uri.append("grief_report.tmp");
	uri.append("&");
	uri.append("tempsize");
	uri.append("=");
	sce_paf_snprintf(numBuf, sizeof(numBuf), "%d", reportSize);
	uri.append(numBuf);

	sceAppMgrLaunchAppByUri(GRIEF_REPORT_LAUNCH_FLAGS, uri.c_str());
	return 0;
}

int griefReportLaunchGroupMessage(const GriefInputGroupMessage *data)
{
	if (data == NULL)
		return GRIEF_REPORT_ERR_INVALID_ARG;

	int size = 0;
	paf::string path;
	int ret = WriteGroupMessage(data, &size);
	if (ret != 0)
		return ret;

	path = "ur0:/temp/grief_report/";
	path.append("grief_report.tmp");
	ret = LaunchApp(path.c_str(), size, GRIEF_REPORT_TYPE_GROUP_MESSAGE);
	if (ret != 0)
		return ret;
	return 0;
}

static int WriteInvitation(const GriefInputInvitation *data, int *outSize)
{
	int err = 0;
	paf::string path;

	path = MountWorkDir();
	if (path.size() == 0)
		return GRIEF_REPORT_ERR_STATE;

	path.append("grief_report.tmp");
	paf::common::SharedPtr<paf::File> file;
	file = paf::LocalFile::Open(path.c_str(), 0x602, 6, &err);
	if (err == 0) {
		int written = 0;
		if (file.get() != NULL && (written = file->Write(data, sizeof(*data))) <= 0) {
			err = written;
		} else {
			*outSize = written;
			if (data != NULL && sce_paf_strlen(data->attachPath) != 0 &&
			    data->attachSize != 0)
				err = CopyFile(data->attachPath,
					       "ur0:/temp/grief_report/grief_report_attach.tmp");
		}
	}
	if (file.get() != NULL)
		file->Close();
	sceAppMgrUmount(s_mountPoint);
	return err;
}

int griefReportLaunchInvitation(const GriefInputInvitation *data)
{
	if (data == NULL)
		return GRIEF_REPORT_ERR_INVALID_ARG;

	int size = 0;
	paf::string path;
	int ret = WriteInvitation(data, &size);
	if (ret != 0)
		return ret;

	path = "ur0:/temp/grief_report/";
	path.append("grief_report.tmp");
	ret = LaunchApp(path.c_str(), size, GRIEF_REPORT_TYPE_INVITATION);
	if (ret != 0)
		return ret;
	return 0;
}

static int WriteGameAlert(const GriefInputGameAlert *data, int *outSize)
{
	int err = 0;
	paf::string path;

	path = MountWorkDir();
	if (path.size() == 0)
		return GRIEF_REPORT_ERR_STATE;

	path.append("grief_report.tmp");
	paf::common::SharedPtr<paf::File> file;
	file = paf::LocalFile::Open(path.c_str(), 0x602, 6, &err);
	if (err == 0) {
		int written = 0;
		if (file.get() != NULL && (written = file->Write(data, sizeof(*data))) <= 0) {
			err = written;
		} else {
			*outSize = written;
			if (data != NULL && sce_paf_strlen(data->attachPath) != 0 &&
			    data->attachSize != 0)
				err = CopyFile(data->attachPath,
					       "ur0:/temp/grief_report/grief_report_attach.tmp");
		}
	}
	if (file.get() != NULL)
		file->Close();
	sceAppMgrUmount(s_mountPoint);
	return err;
}

int griefReportLaunchGameAlert(const GriefInputGameAlert *data)
{
	if (data == NULL)
		return GRIEF_REPORT_ERR_INVALID_ARG;

	int size = 0;
	paf::string path;
	int ret = WriteGameAlert(data, &size);
	if (ret != 0)
		return ret;

	path = "ur0:/temp/grief_report/";
	path.append("grief_report.tmp");
	ret = LaunchApp(path.c_str(), size, GRIEF_REPORT_TYPE_GAME_ALERT);
	if (ret != 0)
		return ret;
	return 0;
}
