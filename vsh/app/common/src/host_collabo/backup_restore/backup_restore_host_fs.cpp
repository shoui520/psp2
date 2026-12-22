/*
 * backup_restore_host_fs.cpp: the devkit's restore from a host file system path (3.650.011-TOOL
 * only): the receive stage reads the file root+path into the pipe.
 */
#include <stddef.h>
#include <scetypes.h>
#include <kernel/iofilemgr.h>
#include <kernel/threadmgr.h>
#include <std/stdio.h>
#include <std/string.h>

#include "backup_restore_internal.h"

#if FW_TYPE_TOOL

#define HOST_FS_READ_SIZE	0x10000

static unsigned char s_hostFsBuffer[HOST_FS_READ_SIZE];

/* the receive stage of a restore from the host's file system */
int ReceiveHostFs(SceSize argSize, void *argp)
{
	ReceiveHostFsArg *arg = *(ReceiveHostFsArg **)argp;
	Pipe *out = arg->out;
	const char *path = arg->path;
	const char *root = arg->root;
	char *fullPath;
	SceUID fd;
	SceOff off;
	SceOff remaining;
	SceSize chunk;
	SceSize writtenSize;
	int status;
	int ret = 0;

	if (root == NULL || path == NULL) {
		BACKUP_RESTORE_PRINT_ERROR();
		ret = -1;
	} else {
		fullPath = new char[HOST_FS_PATH_SIZE];
		if (fullPath == NULL)
			BACKUP_RESTORE_PRINT_ERROR();
		sce_paf_snprintf(fullPath, HOST_FS_PATH_SIZE, "%s%s", root, path);
		fd = sceIoOpen(fullPath, SCE_O_RDONLY, 0);
		if (fd < 0) {
			ret = fd;
			BACKUP_RESTORE_PRINT_ERROR();
		} else if ((remaining = sceIoLseek(fd, 0, SCE_SEEK_END)) < 0) {
			ret = (int)remaining;
			BACKUP_RESTORE_PRINT_ERROR();
		} else if ((off = sceIoLseek(fd, 0, SCE_SEEK_SET)) < 0) {
			ret = (int)off;
			BACKUP_RESTORE_PRINT_ERROR();
		} else {
			g_totalSize = remaining;
			g_receivedSize = 0;
			sce_paf_printf_dummy();
			for (;;) {
				if (g_cancelFlags & BACKUP_RESTORE_CANCEL_MTP) {
					BACKUP_RESTORE_PRINT_ERROR();
					g_cancelFlags &= ~BACKUP_RESTORE_CANCEL_MTP;
					ret = SCE_BACKUP_RESTORE_ERROR_CANCELED;
					break;
				}
				chunk = HOST_FS_READ_SIZE;
				if (remaining <= HOST_FS_READ_SIZE)
					chunk = (SceSize)remaining;
				sce_paf_memset(s_hostFsBuffer, 0, sizeof(s_hostFsBuffer));
				ret = sceIoRead(fd, s_hostFsBuffer, chunk);
				if (ret < 0) {
					BACKUP_RESTORE_PRINT_ERROR();
					break;
				}
				if ((SceSize)ret != chunk) {
					BACKUP_RESTORE_PRINT_ERROR();
					ret = -1;
					break;
				}
				writtenSize = 0;
				ret = out->write2(s_hostFsBuffer, chunk, &writtenSize);
				if (ret < 0) {
					BACKUP_RESTORE_PRINT_ERROR();
					break;
				}
				if (chunk != writtenSize) {
					BACKUP_RESTORE_PRINT_ERROR();
					ret = -1;
					break;
				}
				remaining -= chunk;
				g_receivedSize += chunk;
				sce_paf_printf_dummy();
				if (remaining <= 0)
					break;
			}
		}
		if (fullPath != NULL)
			delete[] fullPath;
		if (fd >= 0)
			sceIoClose(fd);
	}
	if (ret < 0) {
		status = 0;
		out->getStatus(&status, NULL);
		if (status == PIPE_STATUS_OPEN)
			out->setStatus(PIPE_STATUS_CLOSED, ret);
	} else {
		ret = 0;
		out->setStatus(PIPE_STATUS_EOF, 0);
	}
	SceThreadmgrCoredumpTime_sceKernelExitThread(ret);
	return 0;
}

#endif /* FW_TYPE_TOOL */
