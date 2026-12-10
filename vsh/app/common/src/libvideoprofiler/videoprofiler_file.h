/*
 * The file functions SceVideoProfiler reads and writes through: paf's local files by default,
 * or the caller's (SceVideoProfiler_6B844F5C).
 */
#ifndef LIBVIDEOPROFILER_VIDEOPROFILER_FILE_H
#define LIBVIDEOPROFILER_VIDEOPROFILER_FILE_H

#include <scetypes.h>
#include <datetime/datetime.h>
#include <file/localfile.h>
#include <kernel/iofilemgr_stat.h>

namespace paf {
class Dir;
class DirEnt;
}

/* where a seek counts from */
enum VideoProfilerSeekWhence {
	VIDEO_PROFILER_SEEK_SET = 0,
	VIDEO_PROFILER_SEEK_CUR = 1,
	VIDEO_PROFILER_SEEK_END = 2
};

/* a symbolic link, beside SCE_STM_FREG and SCE_STM_FDIR */
#define VIDEO_PROFILER_STAT_LINK	(0x4 << 12)
#define VIDEO_PROFILER_STAT_TYPE	(SCE_STM_FDIR | SCE_STM_FREG | VIDEO_PROFILER_STAT_LINK)

/* a path's status */
struct VideoProfilerFileStat {
	VideoProfilerFileStat()
		: createTime(0, 0, 0, 0, 0, 0, 0), accessTime(0, 0, 0, 0, 0, 0, 0),
		  modifyTime(0, 0, 0, 0, 0, 0, 0)
	{
	}

	~VideoProfilerFileStat() {}

	int mode;			/* SCE_STM_FDIR, SCE_STM_FREG or VIDEO_PROFILER_STAT_LINK; 0xFFFF otherwise */
	int access;			/* 1: read only, 3: read and write */
	SceInt64 size;
	paf::datetime::DateTime createTime;
	paf::datetime::DateTime accessTime;
	paf::datetime::DateTime modifyTime;
};

/* where an asynchronous call is */
struct VideoProfilerFileAsyncStatus {
	int error;
	int busy;
	SceUInt64 result;
};

struct VideoProfilerFileHooks {
	int (*open)(const char *path, const char *mode, paf::File **file);
	int (*openWithTruncate)(const char *path, const char *mode, bool truncate, paf::File **file);
	int (*read)(paf::File *file, void *buffer, SceSize size, int *readSize);
	int (*write)(paf::File *file, const void *buffer, SceSize size, int *writtenSize);
	int (*flush)(paf::File *file);
	int (*poll)(paf::File *file, VideoProfilerFileAsyncStatus *status);
	int (*seek)(paf::File *file, SceInt64 offset, int whence, SceInt64 *position);
	int (*tell)(paf::File *file, SceInt64 *position);
	int (*close)(paf::File *file);
	int (*getstat)(const char *path, VideoProfilerFileStat *stat);
	int (*chstat)(const char *path, const VideoProfilerFileStat *stat, unsigned int bits);
	int (*remove)(const char *path);
	int (*openAsync)(const char *path, const char *mode, int, int, paf::File **file);
	int (*readAsync)(paf::File *file, void *buffer, SceSize size, int *readSize);
	int (*closeAsync)(paf::File *file);
	int (*waitAsync)(paf::File *file);
	int (*openDir)(const char *path, paf::Dir **dir);
	int (*readDir)(paf::Dir *dir, paf::DirEnt *entry);
	int (*closeDir)(paf::Dir *dir);
	int (*removeDir)(const char *path);
};

/* the functions in use, each exported */
extern int (*g_videoProfilerFileOpen)(const char *path, const char *mode, paf::File **file);
extern int (*g_videoProfilerFileOpenWithTruncate)(const char *path, const char *mode, bool truncate, paf::File **file);
extern int (*g_videoProfilerFileRead)(paf::File *file, void *buffer, SceSize size, int *readSize);
extern int (*g_videoProfilerFileWrite)(paf::File *file, const void *buffer, SceSize size, int *writtenSize);
extern int (*g_videoProfilerFileFlush)(paf::File *file);
extern int (*g_videoProfilerFilePoll)(paf::File *file, VideoProfilerFileAsyncStatus *status);
extern int (*g_videoProfilerFileSeek)(paf::File *file, SceInt64 offset, int whence, SceInt64 *position);
extern int (*g_videoProfilerFileTell)(paf::File *file, SceInt64 *position);
extern int (*g_videoProfilerFileClose)(paf::File *file);
extern int (*g_videoProfilerFileGetstat)(const char *path, VideoProfilerFileStat *stat);
extern int (*g_videoProfilerFileChstat)(const char *path, const VideoProfilerFileStat *stat, unsigned int bits);
extern int (*g_videoProfilerFileRemove)(const char *path);
extern int (*g_videoProfilerFileOpenAsync)(const char *path, const char *mode, int, int, paf::File **file);
extern int (*g_videoProfilerFileReadAsync)(paf::File *file, void *buffer, SceSize size, int *readSize);
extern int (*g_videoProfilerFileCloseAsync)(paf::File *file);
extern int (*g_videoProfilerFileWaitAsync)(paf::File *file);
extern int (*g_videoProfilerFileOpenDir)(const char *path, paf::Dir **dir);
extern int (*g_videoProfilerFileReadDir)(paf::Dir *dir, paf::DirEnt *entry);
extern int (*g_videoProfilerFileCloseDir)(paf::Dir *dir);
extern int (*g_videoProfilerFileRemoveDir)(const char *path);

int VideoProfilerFileGetFreeSpace(const char *path, SceUInt64 *size);
bool VideoProfilerFileIsMemoryCardPresent(void);
int VideoProfilerFileConvertError(int error);
int VideoProfilerFileSetOpenArg(const char *path, const char *mode,
				paf::LocalFile::OpenArg *arg, bool truncate);
int VideoProfilerFileOpenWithTruncate(const char *path, const char *mode, bool truncate,
				      paf::File **file);
int VideoProfilerFileOpen(const char *path, const char *mode, paf::File **file);
int VideoProfilerFileRead(paf::File *file, void *buffer, SceSize size, int *readSize);
int VideoProfilerFileWrite(paf::File *file, const void *buffer, SceSize size, int *writtenSize);
int VideoProfilerFileFlush(paf::File *file);
int VideoProfilerFilePoll(paf::File *file, VideoProfilerFileAsyncStatus *status);
int VideoProfilerFileSeek(paf::File *file, SceInt64 offset, int whence, SceInt64 *position);
int VideoProfilerFileTell(paf::File *file, SceInt64 *position);
int VideoProfilerFileClose(paf::File *file);
int VideoProfilerFileGetstat(const char *path, VideoProfilerFileStat *stat);
int VideoProfilerFileChstat(const char *path, const VideoProfilerFileStat *stat, unsigned int bits);
int VideoProfilerFileRemove(const char *path);
int VideoProfilerFileOpenAsync(const char *path, const char *mode, int, int, paf::File **file);
int VideoProfilerFileReadAsync(paf::File *file, void *buffer, SceSize size, int *readSize);
int VideoProfilerFileCloseAsync(paf::File *file);
int VideoProfilerFileWaitAsync(paf::File *file);
int VideoProfilerFileOpenDir(const char *path, paf::Dir **dir);
int VideoProfilerFileReadDir(paf::Dir *dir, paf::DirEnt *entry);
int VideoProfilerFileCloseDir(paf::Dir *dir);
int VideoProfilerFileRemoveDir(const char *path);
int VideoProfilerFileUnsupported(void);
int VideoProfilerResetFileHooks(void);
int VideoProfilerSetFileHooks(const VideoProfilerFileHooks *hooks);

#endif /* LIBVIDEOPROFILER_VIDEOPROFILER_FILE_H */
