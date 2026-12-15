/*
 * safemode_mtp_proto2.cpp: SafeMode's MtpResponderProto2 (0x811ceed0..0x811cf5b8)
 * calling static libmtp directly, plus iniValueGetSet for ur0:mtp/pspmtp.ini.
 */
#include <stddef.h>
#include <scetypes.h>
#include <kernel/iofilemgr.h>
#include <kernel/threadmgr.h>
#include <libkernel/libkernel.h>
#include <std/stdlib.h>
#include <std/string.h>

#include "mtpr2_internal.h"
#include "libmtp.h"
#include "mtp_internal.h"

extern "C" {
int sceMtpStartSafeMode(int ifType, const MtpNetHost *host, MtpSpecIniCallback iniCallback,
			int run);
int sceMtpStopSafeMode(void);
}

using namespace mtpr2;

#define PROTO2_CLOSE_DONE		0x2001
#define PROTO2_CLOSE_FAILED		0x2002
#define PROTO2_CLOSE_DELAY_US		300000
#define PROTO2_CONNECT_TIMEOUT_US	30000000
#define PROTO2_CONNECT_POLL_US		10000
#define PROTO2_ERROR_CLOSE		((int)0x8054001A)
#define PROTO2_ERROR_STATUS		((int)0x80243007)

static int s_mtpInitialized = 0;

static int setupMtpDirectory(void)
{
	SceIoStat stat;
	int ret = sceIoGetstat("ur0:mtp", &stat);
	if (ret == (int)0x80010002) {
		ret = sceIoMkdir("ur0:mtp", 7);
		if (ret < 0)
			sceClibPrintf("%s(%u) Error: Mkdir failed: 0x%x\n",
				      "setupMtpDirectory", 124, ret);
	} else if (ret < 0) {
		sceClibPrintf("%s(%u) Error: Getstat failed: 0x%x\n",
			      "setupMtpDirectory", 127, ret);
	}
	return ret;
}

static int iniValueGetSet(MtpSpecIniData *data, int load)
{
	SceSSize ret = 0;

	if (load == 1) {
		SceIoStat stat;
		if (sceIoGetstat("ur0:mtp/pspmtp.ini", &stat) >= 0) {
			SceUID fd = sceIoOpen("ur0:mtp/pspmtp.ini", SCE_O_RDONLY, 6);
			if (fd >= 0) {
				ret = sceIoRead(fd, data, sizeof(*data));
				if (ret == (SceSSize)sizeof(*data)) {
					if (sceClibStrcmp(data->storages[0].path, "ux0:") != 0)
						sceClibPrintf("%s(%u) Warning: Root Folder was changed!! (%s -> %s)",
							      "iniValueGetSet", 163,
							      data->storages[0].path, "ux0:");
				}
				sceIoClose(fd);
			} else {
				sceClibPrintf("%s(%u) Error: Open [%s] failed: 0x%x\n",
					      "iniValueGetSet", 157, "ur0:mtp/pspmtp.ini", fd);
				ret = -1;
			}
		} else {
			sceClibSnprintf(data->manufacturer, sizeof(data->manufacturer),
					"Sony Computer Entertainment Inc.");
			sceClibSnprintf(data->model, sizeof(data->model), "VITA-0000");
			sceClibSnprintf(data->deviceVersion, sizeof(data->deviceVersion), "0.9");
			sceClibSnprintf(data->friendlyName, sizeof(data->friendlyName), "VITA");
			sceClibSnprintf(data->syncPartner, sizeof(data->syncPartner),
					"Windows Media Player");
			sceClibSnprintf(data->deviceIconPath, sizeof(data->deviceIconPath),
					"vs0:vsh/mtpresponder/DevIcon.fil");
			sceClibMemset(data->storages, 0, sizeof(data->storages));
			data->storages[0].attribute = 1;
			sceClibSnprintf(data->storages[0].path, sizeof(data->storages[0].path),
					"ux0:");
			sceClibSnprintf(data->storageFile, sizeof(data->storageFile),
					"storage.hds");
		}
	} else {
		ret = setupMtpDirectory();
		if (ret >= 0) {
			SceUID fd = sceIoOpen("ur0:mtp/pspmtp.ini",
					      SCE_O_RDWR | SCE_O_CREAT | SCE_O_TRUNC, 6);
			if (fd >= 0) {
				ret = sceIoWrite(fd, data, sizeof(*data));
				if (ret < 0)
					sceClibPrintf("%s(%u) Error: Write [%s] failed: 0x%x\n",
						      "iniValueGetSet", 191,
						      "ur0:mtp/pspmtp.ini", ret);
				sceIoClose(fd);
			} else {
				sceClibPrintf("%s(%u) Error: Create [%s] failed: 0x%x\n",
					      "iniValueGetSet", 176, "ur0:mtp/pspmtp.ini", fd);
				ret = -1;
			}
		}
	}
	return (int)ret;
}

static inline int mtpWrapperInitialize(void *unusedArg)
{
	if (s_mtpInitialized != 0)
		return SCE_MTP_ERROR_ALREADY;

	SceMtpInitParam param;
	sce_paf_memset(&param, 0, sizeof(param));
	param.devThreadPriority = 0x10000100;
	param.devThreadCpuAffinityMask = 0;
	param.xferThreadPriority = 0x10000100;
	param.xferThreadCpuAffinityMask = 0;
	param.reserved = (int)unusedArg;

	int ret = sceMtpInit(&param);
	if (ret < 0) {
		sceClibPrintf("%s(%u) Error: sceMtpInit failed: 0x%x\n",
			      "mtpWrapperInitialize", 269, ret);
		return ret;
	}
	ret = sceMtpStartSafeMode(1, NULL, iniValueGetSet, 1);
	if (ret < 0) {
		sceClibPrintf("%s(%u) Error: sceMtpStart failed: 0x%x\n",
			      "mtpWrapperInitialize", 278, ret);
		sceMtpEnd();
		return ret;
	}
	s_mtpInitialized = 1;
	return ret;
}

static inline void mtpWrapperFinalize(void)
{
	if (s_mtpInitialized == 0)
		return;
	int ret = sceMtpStopSafeMode();
	if (ret < 0)
		sceClibPrintf("%s(%u) Error: sceMtpStop failed: 0x%x\n",
			      "mtpWrapperFinalize", 301, ret);
	ret = sceMtpEnd();
	if (ret < 0)
		sceClibPrintf("%s(%u) Error: sceMtpEnd failed: 0x%x\n",
			      "mtpWrapperFinalize", 306, ret);
	s_mtpInitialized = 0;
}

MtpResponderProto2::MtpResponderProto2()
{
	started = true;
	handle = -1;
	offset = 0;
	remaining = 0;
	aborted = false;
}

int MtpResponderProto2::endDownload(void)
{
	if (started == false)
		return MTPR2_ERROR_NOT_STARTED;

	int mode = PROTO2_CLOSE_DONE;
	if (failed != false)
		mode = PROTO2_CLOSE_FAILED;
	MTPR2_PRINT_ERROR();
	sceMtpSetResponse((SceUInt32)handle, mode);
	sceKernelDelayThread(PROTO2_CLOSE_DELAY_US);
	int ret = mtpIfEndCommon((SceUInt32)handle, NULL, NULL);
	sceKernelDelayThread(PROTO2_CLOSE_DELAY_US);
	if (ret < 0) {
		if (ret == PROTO2_ERROR_CLOSE)
			MTPR2_PRINT_ERROR();
		else
			MTPR2_PRINT_ERROR();
	}
	failed = false;
	started = false;
	if (ret != 0)
		return ret;
	return 0;
}

MtpResponderProto2::~MtpResponderProto2()
{
	if (started != false)
		endDownload();
	started = false;
}

int MtpResponderProto2::startDownload(const char *url, long long offset, int *kind,
				      unsigned int *size, unsigned int *time)
{
	MtpStatus connection;
	MtpStatus status;
	char data[4];
	SceSize received;

	*size = 0;
	failed = false;
	*time = 0;
	this->offset = offset;
	sce_paf_printf_dummy();

	int ret = mtpWrapperInitialize(size);
	if (ret != 0 && ret != SCE_MTP_ERROR_ALREADY) {
		MTPR2_PRINT_ERROR();
		return ret;
	}

	sce_paf_memset(&connection, 0, sizeof(connection));
	SceInt64 start = sceKernelGetSystemTimeWide();
	ret = 0;
	while (sceKernelGetSystemTimeWide() - start <= PROTO2_CONNECT_TIMEOUT_US) {
		ret = sceMtpGetHostInfo(&connection);
		if (ret != 0)
			break;
		if (connection.state > 2 && connection.state <= 4)
			break;
		if (aborted == true)
			break;
		sceKernelDelayThread(PROTO2_CONNECT_POLL_US);
	}
	if (ret != 0) {
		MTPR2_PRINT_ERROR();
		return ret;
	}
	if (aborted != false)
		return MTPR2_ERROR_CANCELED;

	MTPR2_PRINT_ERROR();
	ret = sceMtpGetHostInfo(&status);
	if (ret != 0) {
		MTPR2_PRINT_ERROR();
		if (ret == PROTO2_ERROR_STATUS)
			MTPR2_PRINT_ERROR();
		return ret;
	}
	switch (status.platformClass) {
	case 1:
		*kind = 1;
		break;
	case 2:
		*kind = 2;
		break;
	default:
		MTPR2_PRINT_ERROR();
		*kind = 3;
		break;
	}

	ret = sceMtpBeginHttpGetDataWithUrl(url, (int)sce_paf_strlen(url) + 1, 0,
					    (SceUInt32 *)&handle);
	if (ret != 0) {
		MTPR2_PRINT_ERROR();
		mtpWrapperFinalize();
		return ret;
	}

	ret = SceLibMtp_CA704934((SceUInt32)handle, data, 0, &received, &remaining);
	if (ret != 0) {
		MTPR2_PRINT_ERROR();
		failed = true;
		int err = endDownload();
		if (err != 0) {
			MTPR2_PRINT_ERROR();
			ret = err;
		}
	}
	MTPR2_PRINT_ERROR();
	*size = (unsigned int)remaining;
	return ret;
}

int MtpResponderProto2::receiveData(void *buf, unsigned int size, unsigned int *received)
{
	if (remaining == 0) {
		MTPR2_PRINT_ERROR();
		*received = 0;
		return 0;
	}
	int ret = SceLibMtp_CA704934((SceUInt32)handle, buf, size, received, &remaining);
	if (ret >= 0)
		return 0;
	MTPR2_PRINT_ERROR();
	*received = 0;
	failed = true;
	int err = endDownload();
	if (err != 0) {
		MTPR2_PRINT_ERROR();
		return err;
	}
	return ret;
}

int MtpResponderProto2::abortDownload(void)
{
	if (started == false)
		return MTPR2_ERROR_CANCELED;
	aborted = true;
	MTPR2_PRINT_ERROR();
	int ret = sceMtpCancelExecution((SceUInt32)handle);
	if (ret < 0)
		MTPR2_PRINT_ERROR();
	return ret;
}
