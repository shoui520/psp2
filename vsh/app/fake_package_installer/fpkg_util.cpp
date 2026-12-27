/*
 * fake_package_installer: shell button locking, title ID validation, and content move helpers
 * (0x81017BFC..0x81017F0E).
 */
#include <scetypes.h>
#include <dir/dir.h>
#include <file/localfile.h>
#include <libkernel/libkernel.h>
#include <kernel/threadmgr.h>
#include <kernel/syscall_copy.h>
#include <shell_svc/shell_util.h>
#if FW_TYPE_CEX
#include <livespace_db/appinfo_sclient_g.h>
#endif
#include "fpkg_common.h"

#define FPKG_SHELL_UTIL_LOCK_PS_BTN	1
#define FPKG_LOCK_POLL_USEC		100000

static int s_psBtnLocked;

static void CbShellUtil(int result, int evType, int evArg, void *userData)
{
	if (evType == 1) {
		int *state = static_cast<int *>(userData);
		*state = (result == 0) ? 1 : -1;
		sceShellUtilRegisterEventHandler(NULL, NULL);
	} else {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) ret:%d evType:%d evArg %d.\n",
			      "FPKG", "UIOPE ", "CbShellUtil", 32, result, evType, evArg);
	}
}

void FpkgLockPsButton(void)
{
	int state = 0;

	sceShellUtilRegisterEventHandler(CbShellUtil, &state);
	sceShellUtilLock(FPKG_SHELL_UTIL_LOCK_PS_BTN);
	while (state == 0)
		sceKernelDelayThread(FPKG_LOCK_POLL_USEC);
	s_psBtnLocked = state;
}

void FpkgUnlockPsButton(void)
{
	if (s_psBtnLocked != 0) {
		sceShellUtilUnlock(FPKG_SHELL_UTIL_LOCK_PS_BTN);
		s_psBtnLocked = 0;
	}
}

int FpkgValidateTitleId(const char *titleId)
{
	if (titleId == NULL)
		return FPKG_ERROR_INVALID_PARAM;
	if (sceClibStrnlen(titleId, 10) != 9)
		return FPKG_ERROR_INVALID_TITLE_ID;

	for (int i = 0; i < 4; i++) {
		signed char c = titleId[i];
		if ((c < 'A' || c > 'Z') && (c < 'a' || c > 'z'))
			return FPKG_ERROR_INVALID_TITLE_ID;
	}
	for (int i = 4; i < 9; i++) {
		signed char c = titleId[i];
		if (c < '0' || c > '9')
			return FPKG_ERROR_INVALID_TITLE_ID;
	}
	if (titleId[9] != '\0')
		return FPKG_ERROR_INVALID_TITLE_ID;
	return 0;
}

int FpkgMoveContent(const char *srcPath, const char *dstPath)
{
	paf::LocalFileStat st;
	int ret;

	ret = paf::LocalFile::Getstat(srcPath, &st);
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) GetStat = 0x%08x, path = %s\n",
			      "FPKG", "UTIL  ", "MoveContent", 215, ret, srcPath);
		return ret;
	}
	if (paf::LocalFile::Getstat(dstPath, &st) < 0) {
		ret = paf::Dir::CreateRecursive(dstPath, 6);
		if (ret < 0) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) MoveContent:: create error %x %s\n",
				      "FPKG", "UTIL  ", "MoveContent", 225, ret, dstPath);
			return ret;
		}
	}
	ret = FpkgDeleteDir(dstPath);
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) DeleteDir = 0x%08x, dst = %s\n",
			      "FPKG", "UTIL  ", "MoveContent", 233, ret, dstPath);
		return ret;
	}
	ret = paf::LocalFile::RenameFile(srcPath, dstPath);
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) RenameFile = 0x%08x, src = %s, dst = %s\n",
			      "FPKG", "UTIL  ", "MoveContent", 240, ret, srcPath, dstPath);
		return ret;
	}
	return 0;
}

extern "C" int vshSblAuthMgrVerifySpsfo(const char *path, const void *buf, uint32_t size)
{
	SyscallUnusedArgs unused;
	return _vshSblAuthMgrVerifySpsfo(path, buf, size, &unused);
}

extern "C" int vshAppMgrFakeSaveDataCreateMount(const char *dirPath, char *mountPoint)
{
	SyscallUnusedArgs unused;
	return _vshAppMgrFakeSaveDataCreateMount(dirPath, mountPoint, &unused);
}
