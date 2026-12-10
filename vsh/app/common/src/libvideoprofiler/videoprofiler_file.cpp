/*
 * The module's file functions over paf's local files, and the hooks that may replace them.
 */
#include <std/string.h>
#include <memory/heap_allocator.h>
#include <file/localfile.h>
#include <dir/dir.h>
#include <kernel/iofilemgr.h>

#include "videoprofiler_error.h"
#include "videoprofiler_file.h"
#include "videoprofiler_memory.h"

/* paf's file errors the module tells apart */
#define PAF_ERROR_FILE_NO_DEVICE	(-2135994332)	/* 0x80AF5024 */
#define PAF_ERROR_FILE_ASYNC_BUSY	(-2135994303)	/* 0x80AF5041 */
#define PAF_ERROR_FILE_ASYNC_IDLE	(-2135994302)	/* 0x80AF5042 */

/* set in every open's flags besides the SCE_O_* ones */
#define VIDEO_PROFILER_OPEN_FLAG	0x00010000

VideoProfilerFileHooks g_videoProfilerFileHooks = {
	VideoProfilerFileOpen,
	VideoProfilerFileOpenWithTruncate,
	VideoProfilerFileRead,
	VideoProfilerFileWrite,
	VideoProfilerFileFlush,
	VideoProfilerFilePoll,
	VideoProfilerFileSeek,
	VideoProfilerFileTell,
	VideoProfilerFileClose,
	VideoProfilerFileGetstat,
	VideoProfilerFileChstat,
	VideoProfilerFileRemove,
	VideoProfilerFileOpenAsync,
	VideoProfilerFileReadAsync,
	VideoProfilerFileCloseAsync,
	VideoProfilerFileWaitAsync,
	VideoProfilerFileOpenDir,
	VideoProfilerFileReadDir,
	VideoProfilerFileCloseDir,
	VideoProfilerFileRemoveDir
};

/* no medium reports its free space */
int VideoProfilerFileGetFreeSpace(const char *path, SceUInt64 *size)
{
	if (path == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	*size = 0;
	return VIDEO_PROFILER_ERROR_FAILED;
}

bool VideoProfilerFileIsMemoryCardPresent(void)
{
	return paf::LocalFile::Exists("ux0:") != false;
}

int VideoProfilerFileConvertError(int error)
{
	int ret = VIDEO_PROFILER_ERROR_INTERNAL;

	switch (error) {
	case 0:
		return 0;
	case PAF_ERROR_FILE_NO_DEVICE:
		return VIDEO_PROFILER_ERROR_NO_DEVICE;
	case SCE_PAF_ERROR_DIR_NO_MORE_ENTRY:
		return VIDEO_PROFILER_ERROR_NOT_AVAILABLE;
	default:
		return ret;
	}
}

/* mode as fopen() takes it: "w", "r" or "a" */
int VideoProfilerFileSetOpenArg(const char *path, const char *mode, paf::LocalFile::OpenArg *arg,
				bool truncate)
{
	int ret = 0;

	if (sce_paf_strchr(mode, 'w') != NULL) {
		SceUInt32 flag = SCE_O_WRONLY | SCE_O_CREAT | VIDEO_PROFILER_OPEN_FLAG;
		if (truncate)
			flag = SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC | VIDEO_PROFILER_OPEN_FLAG;
		arg->flag = flag;
		arg->mode = 0606;
	} else if (sce_paf_strchr(mode, 'r') != NULL) {
		arg->mode = 0;
		arg->flag = SCE_O_RDONLY | VIDEO_PROFILER_OPEN_FLAG;
	} else if (sce_paf_strchr(mode, 'a') != NULL) {
		arg->flag = SCE_O_RDWR | SCE_O_CREAT | SCE_O_APPEND | VIDEO_PROFILER_OPEN_FLAG;
		arg->mode = 0606;
	} else {
		ret = VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	}
	arg->filename = path;
	return ret;
}

int VideoProfilerFileOpenWithTruncate(const char *path, const char *mode, bool truncate,
				      paf::File **file)
{
	paf::File *opened = NULL;
	int ret = VIDEO_PROFILER_ERROR_FAILED;
	paf::LocalFile::OpenArg *arg = NULL;

	arg = new (VideoProfilerGetHeap()) paf::LocalFile::OpenArg;
	if (arg != NULL) {
		arg->file_type = paf::File::Type_Local;
		VideoProfilerFileSetOpenArg(path, mode, arg, truncate);
		opened = new (VideoProfilerGetHeap()) paf::LocalFile;
		if (opened != NULL) {
			int error = opened->Open(arg);
			if (error >= 0)
				ret = 0;
			else
				ret = VideoProfilerFileConvertError(error);
		}
	}
	if (arg != NULL)
		delete arg;
	if (ret != 0 && opened != NULL) {
		delete opened;
		opened = NULL;
	}
	*file = opened;
	return ret;
}

int VideoProfilerFileOpen(const char *path, const char *mode, paf::File **file)
{
	return VideoProfilerFileOpenWithTruncate(path, mode, true, file);
}

int VideoProfilerFileRead(paf::File *file, void *buffer, SceSize size, int *readSize)
{
	if (buffer == NULL || readSize == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	if (file == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;

	int ret = file->Read(buffer, size);
	*readSize = ret;
	if (ret >= 0)
		return 0;
	return VideoProfilerFileConvertError(ret);
}

int VideoProfilerFileWrite(paf::File *file, const void *buffer, SceSize size, int *writtenSize)
{
	if (buffer == NULL || writtenSize == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	if (file == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;

	int ret = file->Write(buffer, size);
	*writtenSize = ret;
	if (ret >= 0)
		return 0;
	return VideoProfilerFileConvertError(ret);
}

int VideoProfilerFileFlush(paf::File *file)
{
	if (file == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	if (file->Flush() >= 0)
		return 0;
	return VIDEO_PROFILER_ERROR_FAILED;
}

int VideoProfilerFilePoll(paf::File *file, VideoProfilerFileAsyncStatus *status)
{
	if (status == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	if (file == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;

	SceInt64 result = 0;
	switch (file->PollAsync(&result)) {
	case 0:
	case PAF_ERROR_FILE_ASYNC_IDLE:
		status->busy = 0;
		break;
	case PAF_ERROR_FILE_ASYNC_BUSY:
		status->busy = 1;
		break;
	default:
		break;
	}
	status->result = (SceUInt32)result;
	status->error = 0;
	return 0;
}

int VideoProfilerFileSeek(paf::File *file, SceInt64 offset, int whence, SceInt64 *position)
{
	int origin;

	if (position == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	if (file == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;

	switch (whence) {
	case VIDEO_PROFILER_SEEK_SET:
		origin = SCE_SEEK_SET;
		break;
	case VIDEO_PROFILER_SEEK_CUR:
		origin = SCE_SEEK_CUR;
		break;
	case VIDEO_PROFILER_SEEK_END:
		origin = SCE_SEEK_END;
		break;
	default:
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	}
	*position = file->Seek(offset, origin);
	return 0;
}

int VideoProfilerFileTell(paf::File *file, SceInt64 *position)
{
	if (position == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	if (file == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;

	*position = file->Seek(0, SCE_SEEK_CUR);
	return 0;
}

int VideoProfilerFileClose(paf::File *file)
{
	if (file == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;

	int error = 0;
	if (file->IsOpened())
		error = file->Close();
	delete file;
	if (error < 0)
		return VideoProfilerFileConvertError(error);
	return 0;
}

int VideoProfilerFileGetstat(const char *path, VideoProfilerFileStat *stat)
{
	if (path == NULL || stat == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;

	paf::LocalFileStat localStat;
	int error = paf::LocalFile::Getstat(path, &localStat);
	if (error != 0)
		return VideoProfilerFileConvertError(error);

	int mode = 0xFFFF;
	switch (localStat.st_mode & VIDEO_PROFILER_STAT_TYPE) {
	case VIDEO_PROFILER_STAT_LINK:
		mode = VIDEO_PROFILER_STAT_LINK;
		break;
	case SCE_STM_FREG:
		mode = SCE_STM_FREG;
		break;
	case SCE_STM_FDIR:
		mode = SCE_STM_FDIR;
		break;
	default:
		break;
	}
	stat->mode = mode;
	stat->access = (localStat.st_mode & ~VIDEO_PROFILER_STAT_TYPE) == 1 ? 1 : 3;
	stat->size = localStat.st_size;
	stat->createTime = localStat.st_ctime;
	stat->accessTime = localStat.st_atime;
	stat->modifyTime = localStat.st_mtime;
	return 0;
}

int VideoProfilerFileChstat(const char *path, const VideoProfilerFileStat *stat, unsigned int bits)
{
	return VIDEO_PROFILER_ERROR_FAILED;
}

int VideoProfilerFileRemove(const char *path)
{
	return VideoProfilerFileConvertError(paf::LocalFile::RemoveFile(path));
}

int VideoProfilerFileOpenAsync(const char *path, const char *mode, int, int, paf::File **file)
{
	paf::File *opened = NULL;
	int ret = 0;
	paf::LocalFile::OpenArg *arg = NULL;

	arg = new (VideoProfilerGetHeap()) paf::LocalFile::OpenArg;
	if (arg != NULL) {
		arg->file_type = paf::File::Type_Local;
		VideoProfilerFileSetOpenArg(path, mode, arg, true);
		opened = new paf::LocalFile;
		if (opened != NULL) {
			int error = opened->OpenAsync(arg);
			if (error >= 0)
				*file = opened;
			else
				ret = VideoProfilerFileConvertError(error);
		} else {
			ret = VIDEO_PROFILER_ERROR_FAILED;
		}
	} else {
		ret = VIDEO_PROFILER_ERROR_FAILED;
	}
	if (arg != NULL)
		delete arg;
	if (ret != 0 && opened != NULL)
		delete opened;
	return ret;
}

int VideoProfilerFileReadAsync(paf::File *file, void *buffer, SceSize size, int *readSize)
{
	if (buffer == NULL || readSize == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	if (file == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;

	int ret = file->ReadAsync(buffer, size);
	*readSize = ret;
	if (ret >= 0)
		return 0;
	return VideoProfilerFileConvertError(ret);
}

int VideoProfilerFileCloseAsync(paf::File *file)
{
	if (file == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;

	int error = file->CloseAsync();
	delete file;
	if (error >= 0)
		return 0;
	return VideoProfilerFileConvertError(error);
}

int VideoProfilerFileWaitAsync(paf::File *file)
{
	if (file == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;

	SceInt64 result;
	int error = file->WaitAsync(&result);
	if (error >= 0 && result >= 0)
		return 0;
	return VideoProfilerFileConvertError(error);
}

int VideoProfilerFileOpenDir(const char *path, paf::Dir **dir)
{
	paf::Dir *opened = new paf::Dir;
	if (opened != NULL && opened->Open(path) == 0)
		*dir = opened;
	return 0;
}

int VideoProfilerFileReadDir(paf::Dir *dir, paf::DirEnt *entry)
{
	if (entry == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	if (dir == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	return VideoProfilerFileConvertError(dir->Read(entry));
}

int VideoProfilerFileCloseDir(paf::Dir *dir)
{
	if (dir == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	dir->Close();
	delete dir;
	return 0;
}

int VideoProfilerFileRemoveDir(const char *path)
{
	int error = paf::Dir::RemoveRecursive(path);
	if (error >= 0)
		return 0;
	return VideoProfilerFileConvertError(error);
}

int VideoProfilerFileUnsupported(void)
{
	return VIDEO_PROFILER_ERROR_FAILED;
}

int VideoProfilerResetFileHooks(void)
{
	g_videoProfilerFileHooks.open = VideoProfilerFileOpen;
	g_videoProfilerFileHooks.openWithTruncate = VideoProfilerFileOpenWithTruncate;
	g_videoProfilerFileHooks.read = VideoProfilerFileRead;
	g_videoProfilerFileHooks.write = VideoProfilerFileWrite;
	g_videoProfilerFileHooks.flush = VideoProfilerFileFlush;
	g_videoProfilerFileHooks.poll = VideoProfilerFilePoll;
	g_videoProfilerFileHooks.seek = VideoProfilerFileSeek;
	g_videoProfilerFileHooks.tell = VideoProfilerFileTell;
	g_videoProfilerFileHooks.close = VideoProfilerFileClose;
	g_videoProfilerFileHooks.getstat = VideoProfilerFileGetstat;
	g_videoProfilerFileHooks.chstat = VideoProfilerFileChstat;
	g_videoProfilerFileHooks.remove = VideoProfilerFileRemove;
	g_videoProfilerFileHooks.openAsync = VideoProfilerFileOpenAsync;
	g_videoProfilerFileHooks.readAsync = VideoProfilerFileReadAsync;
	g_videoProfilerFileHooks.closeAsync = VideoProfilerFileCloseAsync;
	g_videoProfilerFileHooks.waitAsync = VideoProfilerFileWaitAsync;
	g_videoProfilerFileHooks.openDir = VideoProfilerFileOpenDir;
	g_videoProfilerFileHooks.readDir = VideoProfilerFileReadDir;
	g_videoProfilerFileHooks.closeDir = VideoProfilerFileCloseDir;
	g_videoProfilerFileHooks.removeDir = VideoProfilerFileRemoveDir;
	return 0;
}

/* NULL: paf's local files */
int VideoProfilerSetFileHooks(const VideoProfilerFileHooks *hooks)
{
	VideoProfilerResetFileHooks();
	if (hooks == NULL)
		return 0;
	g_videoProfilerFileHooks.open = hooks->open;
	g_videoProfilerFileHooks.openWithTruncate = hooks->openWithTruncate;
	g_videoProfilerFileHooks.read = hooks->read;
	g_videoProfilerFileHooks.write = hooks->write;
	g_videoProfilerFileHooks.flush = hooks->flush;
	g_videoProfilerFileHooks.poll = hooks->poll;
	g_videoProfilerFileHooks.seek = hooks->seek;
	g_videoProfilerFileHooks.tell = hooks->tell;
	g_videoProfilerFileHooks.close = hooks->close;
	g_videoProfilerFileHooks.getstat = hooks->getstat;
	g_videoProfilerFileHooks.chstat = hooks->chstat;
	g_videoProfilerFileHooks.remove = hooks->remove;
	g_videoProfilerFileHooks.openAsync = hooks->openAsync;
	g_videoProfilerFileHooks.readAsync = hooks->readAsync;
	g_videoProfilerFileHooks.closeAsync = hooks->closeAsync;
	g_videoProfilerFileHooks.waitAsync = hooks->waitAsync;
	g_videoProfilerFileHooks.openDir = hooks->openDir;
	g_videoProfilerFileHooks.readDir = hooks->readDir;
	g_videoProfilerFileHooks.closeDir = hooks->closeDir;
	g_videoProfilerFileHooks.removeDir = hooks->removeDir;
	return 0;
}
