/*
 * content_manager_mtp.cpp: Singleton MtpClient wrapper for SceContentManager
 * (vs0:app/NPXS10026/eboot.bin, 3.650.011-TOOL 0x8100cf34..0x8100d090).
 */
#include "content_manager_mtp.h"

#include <std/stdlib.h>
#include <std/string.h>

extern "C" {
int SceMtpClient_D637EAE2(MtpClient *self, int storageId, int *outHandle);
int SceMtpClient_6F043EE9(MtpClient *self, int handle, void *out28);
int SceMtpClient_B0C21E0C(MtpClient *self, void *out36);
int SceMtpClient_54FD4700(MtpClient *self, int active);
}

static MtpClient s_mtpClient;

/* 0x8100cf34 */
MtpClient *cmGetMtpClient(void)
{
	return &s_mtpClient;
}

/* 0x8100cf3e */
int cmMtpInit(void)
{
	int ret = s_mtpClient.Bgdl_81137CF0();
	if (ret < 0)
		return ret;
	SceMtpClient_54FD4700(&s_mtpClient, 0);
	return ret;
}

/* 0x8100cf68 */
int cmMtpTerm(void)
{
	SceMtpClient_54FD4700(&s_mtpClient, 1);
	return s_mtpClient.Bgdl_81137ADE();
}

/* 0x8100cf82 */
int cmMtpGetHostStatus(void *outStatus, SceSize size)
{
	MtpClientStatus status;
	sce_paf_memset(&status, 0, sizeof(status));
	int ret = s_mtpClient.Bgdl_81138432(&status);
	if (outStatus != NULL)
		sce_paf_memcpy(outStatus, &status, size);
	return ret;
}

/* 0x8100cfd6 */
int cmMtpGetHostStorageSize(int storageId, void *outInfo)
{
	int handle;
	int ret = SceMtpClient_D637EAE2(&s_mtpClient, storageId, &handle);
	if (ret >= 0)
		ret = SceMtpClient_6F043EE9(&s_mtpClient, handle, outInfo);
	return ret;
}

/* 0x8100d020 */
int cmMtpGetHostMode(void)
{
	int mode;
	s_mtpClient.Bgdl_81138498(&mode);
	return mode;
}

/* 0x8100d052 */
int cmMtpGetHostVersion(void *outVersion36)
{
	return SceMtpClient_B0C21E0C(&s_mtpClient, outVersion36);
}
