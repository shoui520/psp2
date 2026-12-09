/*
 * NGP/kermit/sdk/2.00/lib/updater_core/sbl_us_wrapper.c
 *
 * Self-contained SceSblSsUpdateMgr and SceVshBridge C wrappers for SDK 2.00
 * (0x810192b4..0x810194a8 in manu_updater_peri1.elf).
 */

#include "kermit_types.h"
#include "sce_kernel.h"
#include "sce_updater_core.h"
#include "sce_zlib.h"

typedef struct SblUsSpkgParam {
	SceUInt32 size;
	int       target;
	void     *buf;
	SceSize   bufSize;
	int       flags;
	SceUInt32 reserved[6];
} SblUsSpkgParam;

typedef struct SblUsExtractOutParam {
	SceUInt32 size;
	int       target;
	SceUInt8 *payloadBase;
	SceUInt32 reserved0[2];
	int       subId;
	SceSize   outSize;
	SceUInt32 reserved1[4];
} SblUsExtractOutParam;

typedef struct SblUsStatusParam {
	SceUInt32 size;
	SceUInt32 reserved[6];
	int      *outStage;
	int      *outError;
	int      *outState;
	int      *outProgress;
} SblUsStatusParam;

typedef struct SblSpkgDecryptedPrefix {
	SceUInt64 field0;
	SceUInt64 field1;
	SceUInt64 spkgHeaderOffset;
} SblSpkgDecryptedPrefix;

typedef struct SblSpkgDecryptedHeader {
	SceUInt64 field0;
	SceUInt64 field1;
	SceUInt64 field2;
	SceUInt64 unpackedSize;  /* +0x18 */
	SceUInt64 packedSize;    /* +0x20 */
	SceUInt64 field5;
	SceUInt64 field6;
	SceUInt64 field7;
	SceUInt64 field8;
	SceUInt64 field9;
	SceUInt64 field10;
	SceUInt64 dataSize;      /* +0x58 */
} SblSpkgDecryptedHeader;

/* Direct 2.00 SceSblSsUpdateMgr & SceVshBridge syscall stubs */
extern int sceSblUsVerifyPup(const char *path);
extern int sceSblUsUpdateSpackage(int target, const SblUsSpkgParam *param, int *outId);
extern int sceSblUsInspectSpackage(int target, const SblUsSpkgParam *param, int *outId);
extern int sceSblUsExtractSpackage(int target, const SblUsSpkgParam *param, int *outId);
extern int sceSblUsGetExtractSpackage(int target, int id, SblUsExtractOutParam *param);
extern int sceSblUsAllocateBuffer(SceSize size, void **outBuf);
extern int sceSblUsReleaseBuffer(void *buf);
extern int sceSblUsGetStatus(int mode, int id, SblUsStatusParam *param);
extern int sceSblUsGetSpkgInfo(int id, void *outInfo);
extern int sceSblUsSetUpdateMode(SceUInt32 mode);
extern int sceSblUsPowerControl(int mode, int arg);
extern int _vshIoMount(int mountId, const char *path, int permission, int *opts);
extern int _vshSblAimgrGetPscode(void *outPscode);
extern int _vshSblSsSetNvsData(SceUInt32 offset, const void *buf, SceSize size, int *outLen);

/* 0x810192b4 */
int sblUsVerifyPup(const char *path)
{
	return sceSblUsVerifyPup(path);
}

/* 0x810192bc */
int sblUsUpdateSpackage(int target, void *buf, SceSize size, int flags, int *outId)
{
	SblUsSpkgParam param;

	sceClibMemset(&param, 0, sizeof(param));
	param.size = sizeof(param);
	param.target = target;
	param.buf = buf;
	param.bufSize = size;
	param.flags = flags;
	return sceSblUsUpdateSpackage(target, &param, outId);
}

/* 0x810192f0 */
int sblUsInspectSpackage(int target, void *buf, SceSize size, int flags, int *outId)
{
	SblUsSpkgParam param;

	sceClibMemset(&param, 0, sizeof(param));
	param.size = sizeof(param);
	param.target = target;
	param.buf = buf;
	param.bufSize = size;
	param.flags = flags;
	return sceSblUsInspectSpackage(target, &param, outId);
}

/* 0x81019324 */
int sblUsExtractSpackage(int target, void *buf, SceSize size, int flags, int *outId)
{
	SblUsSpkgParam param;

	sceClibMemset(&param, 0, sizeof(param));
	param.size = sizeof(param);
	param.target = target;
	param.buf = buf;
	param.bufSize = size;
	param.flags = flags;
	return sceSblUsExtractSpackage(target, &param, outId);
}

/* 0x8101935c */
int sblUsGetExtractSpackage(int target, int id, int subId, SceSize size, void *outBuf)
{
	SblUsExtractOutParam param;
	SceUInt32 outWritten = 0;
	int ret;

	if (outBuf == SCE_NULL)
		return (int)0x800F0216u;

	sceClibMemset(&param, 0, sizeof(param));
	param.size = sizeof(param);
	param.target = target;
	param.subId = subId;
	param.outSize = size;

	ret = sceSblUsGetExtractSpackage(target, id, &param);
	if (ret != 0)
		return ret;

	{
		const SblSpkgDecryptedPrefix *prefix = (const SblSpkgDecryptedPrefix *)param.payloadBase;
		SceUInt64 hdrOff = prefix->spkgHeaderOffset;
		SceUInt64 dataOff = hdrOff + 128uLL;

		if ((SceUInt64)size < dataOff)
			return (int)0x800F0216u;

		{
			const SblSpkgDecryptedHeader *hdr =
			    (const SblSpkgDecryptedHeader *)(param.payloadBase + hdrOff);
			if ((SceUInt64)size < hdr->dataSize)
				return (int)0x800F0216u;

			if (hdr->unpackedSize != hdr->packedSize) {
				if (sceZlibDecompressToBuffer(outBuf, size,
				                              param.payloadBase + dataOff,
				                              &outWritten) < 0) {
					sceClibMemset(outBuf, 0, size);
					return (int)0x800F0216u;
				}
			} else {
				sceClibMemcpy(outBuf, param.payloadBase + dataOff, (SceSize)hdr->dataSize);
			}
		}
	}
	return 0;
}

/* 0x81019414 */
int sblUsAllocateBuffer(SceSize size, void **outBuf)
{
	return sceSblUsAllocateBuffer(size, outBuf);
}

/* 0x8101941c */
int sblUsReleaseBuffer(void *buf)
{
	return sceSblUsReleaseBuffer(buf);
}

/* 0x81019424 */
int sblUsGetStatus(int mode, int id, int *outStage, int *outError, int *outState, int *outProgress)
{
	SblUsStatusParam param;

	sceClibMemset(&param, 0, sizeof(param));
	param.size = sizeof(param);
	param.outStage = outStage;
	param.outError = outError;
	param.outState = outState;
	param.outProgress = outProgress;
	return sceSblUsGetStatus(mode, id, &param);
}

/* 0x8101945c */
int sblUsGetSpkgInfo(int id, void *outInfo)
{
	return sceSblUsGetSpkgInfo(id, outInfo);
}

/* 0x81019464 */
int sblUsSetUpdateMode(SceUInt32 mode)
{
	return sceSblUsSetUpdateMode(mode);
}

/* 0x8101946c */
int sblUsPowerControl(int mode, int arg)
{
	return sceSblUsPowerControl(mode, arg);
}

/* 0x81019474 */
int sblVshIoMount(int mountId, const char *path, int permission, int a4, int a5, int a6)
{
	int opts[3];

	opts[0] = a4;
	opts[1] = a5;
	opts[2] = a6;
	return _vshIoMount(mountId, path, permission, opts);
}

/* 0x8101948c */
int sblVshGetPscode(void *outPscode)
{
	return _vshSblAimgrGetPscode(outPscode);
}

/* 0x81019494 */
int sblVshSetNvsData(SceUInt32 offset, const void *buf, SceSize size)
{
	int tmpLen = (int)size;

	return _vshSblSsSetNvsData(offset, buf, size, &tmpLen);
}
