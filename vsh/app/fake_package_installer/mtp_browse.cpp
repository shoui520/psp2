/*
 * fake_package_installer (vs0:app/NPXS10031/eboot.bin): MTP browser client
 * wrapper (MTPBRW, 0x8100ACAA..0x8100B1FA).
 */
#include <scetypes.h>
#include <datetime/datetime.h>
#include <libkernel/libkernel.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <mtp_client/mtp_client_internal.h>
#include "fpkg_common.h"

#define FPKG_MTP_BUF_SIZE	0x4000
#define FPKG_MTP_ERR_NOT_INIT	((int)0x80540002)

extern "C" {
int SceMtpClient_51AC1C9D(MtpClient *self, int capId, void *out32);
int SceMtpClient_54FD4700(MtpClient *self, int active);
int SceMtpClient_B69C2081(MtpClient *self);
int SceMtpClient_2580EB16(MtpClient *self, const void *in200);
int SceMtpClient_406E3F0E(MtpClient *self, void *out200);
}

static MtpClient s_mtpClient;

int FpkgMtpBrowseInit(void)
{
	int ret = SceMtpClient_99E4CEED(&s_mtpClient);
	if (ret != 0)
		return ret;

	ret = SceMtpClient_B69C2081(&s_mtpClient);
	if (ret != 0 && ret != FPKG_MTP_ERR_NOT_INIT)
		return ret;

	uint8_t capBuf[32];
	sce_paf_memset(capBuf, 0, sizeof(capBuf));
	paf::datetime::DateTime dt(0, 0, 0, 0, 0, 0, 0);

	ret = SceMtpClient_51AC1C9D(&s_mtpClient, 1, capBuf);
	if (ret != 0)
		return ret;

	if (capBuf[0] != 0)
		return SceMtpClient_54FD4700(&s_mtpClient, 1);

	int handle = 0;
	int count = 0;
	uint8_t hostInfo[0xC8];
	sce_paf_memset(hostInfo, 0, sizeof(hostInfo));

	ret = SceMtpClient_406E3F0E(&s_mtpClient, hostInfo);
	if (ret != 0)
		return ret;
	ret = SceMtpClient_2580EB16(&s_mtpClient, hostInfo);
	if (ret != 0)
		return ret;
	ret = SceMtpClient_54FD4700(&s_mtpClient, 2);
	if (ret != 0)
		return ret;
	ret = SceMtpClient_B59EF409(&s_mtpClient, 5, 0, &handle);
	if (ret == 0)
		ret = SceMtpClient_91EE6358(&s_mtpClient, handle, &count);
	return ret;
}

int FpkgMtpBrowseTerm(void)
{
	return SceMtpClient_8313A28C(&s_mtpClient);
}

void FpkgMtpStartBrowse(uint32_t storageId, uint32_t unused, void *callback, void *userData)
{
	(void)unused;
	int handle = 0;
	int count = 0;
	int ret;

	ret = SceMtpClient_B59EF409(&s_mtpClient, static_cast<int>(storageId), 0, &handle);
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceMtpBeginGetNumOfObject failed: 0x%x\n",
			      "FPKG", "MTPBRW", "StartBrowse", 238, ret);
		return;
	}
	ret = SceMtpClient_91EE6358(&s_mtpClient, handle, &count);
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceMtpEndGetNumOfObject failed: 0x%x\n",
			      "FPKG", "MTPBRW", "StartBrowse", 247, ret);
		return;
	}
	ret = SceMtpClient_D560E789(&s_mtpClient, static_cast<int>(storageId),
				    0, count, 0, &handle);
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceMtpBeginGetObjectMetadata failed: 0x%x\n",
			      "FPKG", "MTPBRW", "StartBrowse", 259, ret);
		return;
	}

	int sessionHandle = handle;
	void *xmlCtx[2] = {NULL, NULL};
	if (FpkgMtpXmlInit(xmlCtx, reinterpret_cast<FpkgMtpObjectCallback>(callback),
			   userData) >= 0) {
		void *buf = sce_paf_malloc(FPKG_MTP_BUF_SIZE);
		if (buf != NULL) {
			int status = 0x2001;
			SceUInt64 remaining = 0;
			do {
				SceSize recvSize = 0;
				remaining = 0;
				if (SceMtpClient_C4CDB80A(&s_mtpClient, sessionHandle, buf,
							  FPKG_MTP_BUF_SIZE, &recvSize,
							  &remaining) < 0)
					break;
				if (FpkgMtpXmlParse(xmlCtx, buf, recvSize, remaining == 0) < 0) {
					status = 0xA004;
					break;
				}
			} while (remaining != 0);

			SceMtpClient_041DE727(&s_mtpClient, sessionHandle, status);
			sce_paf_free(buf);
			FpkgMtpXmlFlush(xmlCtx);
			FpkgMtpXmlTerm(xmlCtx);
		} else {
			SceMtpClient_041DE727(&s_mtpClient, sessionHandle, 0x2002);
			FpkgMtpXmlTerm(xmlCtx);
		}
	} else {
		SceMtpClient_041DE727(&s_mtpClient, sessionHandle, 0x2002);
		FpkgMtpXmlTerm(xmlCtx);
	}

	ret = SceMtpClient_76323C27(&s_mtpClient, handle);
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceMtpEndGetObjectMetadata failed: 0x%x\n",
			      "FPKG", "MTPBRW", "StartBrowse", 271, ret);
	}
}

int FpkgMtpReadObjectPart(uint32_t objectHandle, uint64_t offset, uint32_t size, void *buf)
{
	int sessionHandle = 0;
	int ret;

	ret = SceMtpClient_E59BD57C(&s_mtpClient, static_cast<int>(objectHandle),
				    offset, size, &sessionHandle);
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceMtpBeginReadObjectWithOffset failed: 0x%x\n",
			      "FPKG", "MTPBRW", "ReadObjectPart", 374, ret);
		return ret;
	}

	SceSize recvSize = 0;
	SceUInt64 remaining = 0;
	ret = SceMtpClient_C4CDB80A(&s_mtpClient, sessionHandle, buf, size,
				    &recvSize, &remaining);
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceMtpRecvData failed: 0x%x\n",
			      "FPKG", "MTPBRW", "ReadObjectPart", 388, ret);
	}

	ret = SceMtpClient_FD780F8B(&s_mtpClient, sessionHandle);
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceMtpEndReadObjectWithOffset failed: 0x%x\n",
			      "FPKG", "MTPBRW", "ReadObjectPart", 399, ret);
	}
	return ret;
}

int FpkgMtpGetConnectionState(bool *connected, int *status, int *deviceType, int *param)
{
	SceUInt32 statusBuf[26];

	sce_paf_memset(statusBuf, 0, sizeof(statusBuf));
	int ret = SceMtpClient_BF23FD43(&s_mtpClient, statusBuf);
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceMtpGetHostInfo %x\n",
			      "FPKG", "MTPBRW", "GetConnectionState", 464, ret);
		return ret;
	}
	int hostStatus = static_cast<int>(statusBuf[0]);
	int hostType = static_cast<int>(statusBuf[23]);
	if (connected != NULL)
		*connected = (hostStatus == 4 || hostStatus == 3);
	if (deviceType != NULL) {
		if (hostType == 1)
			*deviceType = 2;
		else if (hostType == 2)
			*deviceType = 1;
		else
			*deviceType = 0;
	}
	if (param != NULL)
		*param = static_cast<int>(statusBuf[2]);
	if (status != NULL)
		*status = hostStatus;
	return ret;
}
