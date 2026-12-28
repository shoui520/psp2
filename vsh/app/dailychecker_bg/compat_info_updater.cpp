#include "dailychecker_bg.h"
#include "compat_info_updater.h"

#include <sceerror.h>
#include <std/string.h>
#include <kernel/certified_file.h>
#include <kernel/iofilemgr.h>
#include <kernel/iofilemgr_stat.h>
#include <kernel/threadmgr.h>
#include <kernel/update_mgr.h>

extern int Bgdl_8113CCF6(const char *url, const char *path, const SceUInt64 *maxSize);
extern int Bgdl_8113D6F8(const char *path, void *buf, SceSize size);


#define COMPAT_INFO_URL		"http://vitacl.ww.dl.playstation.net/vitacl/ww/j/compat_info.dat"
#define COMPAT_INFO_PATH	"ur0:emu_list/compat_info.dat"
#define COMPAT_BIN_PATH		"ur0:emu_list/title_specific.bin"

CompatInfoUpdater::CompatInfoUpdater()
{
}

CompatInfoUpdater::~CompatInfoUpdater()
{
}

void CompatInfoUpdater::Cancel(void)
{
}

static int compatExtractSpackage(const char *srcPath, const char *dstPath, void *outBuf)
{
	SceIoStat st;
	void *buf = NULL;
	SceUID srcFd = 0;
	SceUID dstFd = 0;
	uint32_t handle = 0;
	uint32_t seqNo = 0;
	uint32_t extractErr = 0;
	uint32_t state = 0;
	uint32_t writtenRates = 0;

	int ret = sceIoGetstat(srcPath, &st);
	if (ret < 0)
		return ret;

	if (st.st_size > (SceOff)COMPAT_BUF_SIZE) {
		ret = SCE_ERROR_ERRNO_EFBIG;
		goto cleanup;
	}

	ret = sceSblUsAllocateBuffer((SceSize)st.st_size, &buf);
	if (ret != 0)
		return ret;

	srcFd = sceIoOpen(srcPath, SCE_O_RDONLY, 0);
	if (srcFd < 0) {
		ret = srcFd;
		goto cleanup;
	}

	if (sceIoRead(srcFd, buf, (SceSize)st.st_size) == (SceSSize)st.st_size) {
		ret = sceSblUsExtractSpackage(0x1B, buf, (SceSize)st.st_size, 9, &handle);
		if (ret == 0) {
			for (;;) {
				ret = sceSblUsGetStatus(3, handle, &seqNo, &extractErr,
							&state, &writtenRates);
				if (ret != 0)
					break;
				if (state == 5) {
					ret = (int)extractErr;
					if (extractErr == 0) {
						const cf_header *hdr =
							static_cast<const cf_header *>(buf);
						const SpkgPackageInfo *info =
							reinterpret_cast<const SpkgPackageInfo *>(
								static_cast<const SceUInt8 *>(buf) +
								hdr->file_offset);
						const SpkgChunkInfo *chunk =
							reinterpret_cast<const SpkgChunkInfo *>(
								info + 1);
						ret = sceSblUsGetExtractSpackage(
							3, handle, (uint32_t)info->decryptedSize,
							COMPAT_BUF_SIZE, outBuf);
						if (ret == 0) {
							dstFd = sceIoOpen(dstPath,
									  SCE_O_RDWR | SCE_O_CREAT |
									  SCE_O_TRUNC, 6);
							if (dstFd < 0) {
								ret = dstFd;
							} else {
								ret = sceIoWrite(dstFd, outBuf,
										 (SceSize)chunk->size);
							}
						}
					}
					break;
				}
				sceKernelDelayThread(500000);
			}
		}
	}

cleanup:
	if (buf != NULL)
		sceSblUsReleaseBuffer(buf);
	if (srcFd > 0)
		sceIoClose(srcFd);
	if (dstFd > 0)
		sceIoClose(dstFd);
	sceIoRemove(srcPath);
	return ret;
}

int CompatInfoUpdater::DownloadAndExtract(void)
{
	SceUInt64 maxSize = COMPAT_BUF_SIZE;
	int ret = Bgdl_8113CCF6(COMPAT_INFO_URL, COMPAT_INFO_PATH, &maxSize);
	if (ret < 0)
		return ret;

	sce_paf_memset(buf, 0, sizeof(buf));
	ret = Bgdl_8113D6F8(COMPAT_INFO_PATH, buf, sizeof(buf));
	if (ret < 0)
		return ret;

	ret = compatExtractSpackage(COMPAT_INFO_PATH, COMPAT_BIN_PATH, buf);
	if (ret < 0)
		return ret;
	return 0;
}
