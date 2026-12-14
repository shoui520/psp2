/*
 * The module's file functions over paf's local files, and the hooks that may replace them.
 */
#include <std/string.h>
#include <allocator/heap_allocator.h>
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

int (*g_videoProfilerFileOpen)(const char *path, const char *mode, paf::File **file)
	= VideoProfilerFileOpen;
int (*g_videoProfilerFileOpenWithTruncate)(const char *path, const char *mode, bool truncate, paf::File **file)
	= VideoProfilerFileOpenWithTruncate;
int (*g_videoProfilerFileRead)(paf::File *file, void *buffer, SceSize size, int *readSize)
	= VideoProfilerFileRead;
int (*g_videoProfilerFileWrite)(paf::File *file, const void *buffer, SceSize size, int *writtenSize)
	= VideoProfilerFileWrite;
int (*g_videoProfilerFileFlush)(paf::File *file) = VideoProfilerFileFlush;
int (*g_videoProfilerFilePoll)(paf::File *file, VideoProfilerFileAsyncStatus *status)
	= VideoProfilerFilePoll;
int (*g_videoProfilerFileSeek)(paf::File *file, SceInt64 offset, int whence, SceInt64 *position)
	= VideoProfilerFileSeek;
int (*g_videoProfilerFileTell)(paf::File *file, SceInt64 *position) = VideoProfilerFileTell;
int (*g_videoProfilerFileClose)(paf::File *file) = VideoProfilerFileClose;
int (*g_videoProfilerFileGetstat)(const char *path, VideoProfilerFileStat *stat)
	= VideoProfilerFileGetstat;
int (*g_videoProfilerFileChstat)(const char *path, const VideoProfilerFileStat *stat, unsigned int bits)
	= VideoProfilerFileChstat;
int (*g_videoProfilerFileRemove)(const char *path) = VideoProfilerFileRemove;
int (*g_videoProfilerFileOpenAsync)(const char *path, const char *mode, int, int, paf::File **file)
	= VideoProfilerFileOpenAsync;
int (*g_videoProfilerFileReadAsync)(paf::File *file, void *buffer, SceSize size, int *readSize)
	= VideoProfilerFileReadAsync;
int (*g_videoProfilerFileCloseAsync)(paf::File *file) = VideoProfilerFileCloseAsync;
int (*g_videoProfilerFileWaitAsync)(paf::File *file) = VideoProfilerFileWaitAsync;
int (*g_videoProfilerFileOpenDir)(const char *path, paf::Dir **dir) = VideoProfilerFileOpenDir;
int (*g_videoProfilerFileReadDir)(paf::Dir *dir, paf::DirEnt *entry) = VideoProfilerFileReadDir;
int (*g_videoProfilerFileCloseDir)(paf::Dir *dir) = VideoProfilerFileCloseDir;
int (*g_videoProfilerFileRemoveDir)(const char *path) = VideoProfilerFileRemoveDir;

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
	g_videoProfilerFileOpen = VideoProfilerFileOpen;
	g_videoProfilerFileOpenWithTruncate = VideoProfilerFileOpenWithTruncate;
	g_videoProfilerFileRead = VideoProfilerFileRead;
	g_videoProfilerFileWrite = VideoProfilerFileWrite;
	g_videoProfilerFileFlush = VideoProfilerFileFlush;
	g_videoProfilerFilePoll = VideoProfilerFilePoll;
	g_videoProfilerFileSeek = VideoProfilerFileSeek;
	g_videoProfilerFileTell = VideoProfilerFileTell;
	g_videoProfilerFileClose = VideoProfilerFileClose;
	g_videoProfilerFileGetstat = VideoProfilerFileGetstat;
	g_videoProfilerFileChstat = VideoProfilerFileChstat;
	g_videoProfilerFileRemove = VideoProfilerFileRemove;
	g_videoProfilerFileOpenAsync = VideoProfilerFileOpenAsync;
	g_videoProfilerFileReadAsync = VideoProfilerFileReadAsync;
	g_videoProfilerFileCloseAsync = VideoProfilerFileCloseAsync;
	g_videoProfilerFileWaitAsync = VideoProfilerFileWaitAsync;
	g_videoProfilerFileOpenDir = VideoProfilerFileOpenDir;
	g_videoProfilerFileReadDir = VideoProfilerFileReadDir;
	g_videoProfilerFileCloseDir = VideoProfilerFileCloseDir;
	g_videoProfilerFileRemoveDir = VideoProfilerFileRemoveDir;
	return 0;
}

/* NULL: paf's local files */
int VideoProfilerSetFileHooks(const VideoProfilerFileHooks *hooks)
{
	VideoProfilerResetFileHooks();
	if (hooks == NULL)
		return 0;
	g_videoProfilerFileOpen = hooks->open;
	g_videoProfilerFileOpenWithTruncate = hooks->openWithTruncate;
	g_videoProfilerFileRead = hooks->read;
	g_videoProfilerFileWrite = hooks->write;
	g_videoProfilerFileFlush = hooks->flush;
	g_videoProfilerFilePoll = hooks->poll;
	g_videoProfilerFileSeek = hooks->seek;
	g_videoProfilerFileTell = hooks->tell;
	g_videoProfilerFileClose = hooks->close;
	g_videoProfilerFileGetstat = hooks->getstat;
	g_videoProfilerFileChstat = hooks->chstat;
	g_videoProfilerFileRemove = hooks->remove;
	g_videoProfilerFileOpenAsync = hooks->openAsync;
	g_videoProfilerFileReadAsync = hooks->readAsync;
	g_videoProfilerFileCloseAsync = hooks->closeAsync;
	g_videoProfilerFileWaitAsync = hooks->waitAsync;
	g_videoProfilerFileOpenDir = hooks->openDir;
	g_videoProfilerFileReadDir = hooks->readDir;
	g_videoProfilerFileCloseDir = hooks->closeDir;
	g_videoProfilerFileRemoveDir = hooks->removeDir;
	return 0;
}
