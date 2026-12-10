/*
 * SceVideoProfiler's calls other modules make (content_operation's deletion of a video): a
 * profile of a video file opened by path, with the files that belong to it. No SDK header and
 * no debug record names them; the names are ours, from what content_operation does with them.
 */
#ifndef LIBVIDEOPROFILER_VIDEOPROFILER_H
#define LIBVIDEOPROFILER_VIDEOPROFILER_H

#include <scetypes.h>

/*
 * the files a video's profile names: one per extension of the files kept beside the video
 * (each path is the caller's, freed with delete[])
 */
class VideoProfilerFileList {
public:
	virtual ~VideoProfilerFileList() {}
	virtual const char *const *GetExtensions() = 0;
	virtual int GetCount() = 0;
	virtual int MakePath(const char *extension, char **path) = 0;
	virtual int GetPath(int index, char **path) = 0;
	virtual int Open() = 0;
	virtual int Close() = 0;
};

struct VideoProfilerTrackFormat;

/* the kinds of track a movie keeps */
#define VIDEO_PROFILER_TRACK_VIDEO	0
#define VIDEO_PROFILER_TRACK_AUDIO	1
#define VIDEO_PROFILER_TRACK_TEXT	2
#define VIDEO_PROFILER_TRACK_THUMBNAIL	3

/* what a movie's headers say */
struct VideoProfilerMovieInfo {
	bool fragmented;
	bool playable;
	SceUInt64 duration;
	SceUInt32 timescale;
	SceUInt32 majorBrand;
	SceUInt32 trackCount;
};

/* a video file's movie: its tracks by kind */
class VideoProfilerMovie {
public:
	virtual ~VideoProfilerMovie() {}
	virtual int GetInfo(VideoProfilerMovieInfo **info) = 0;
	virtual int GetTrack(SceUInt32 trackNumber, VideoProfilerTrackFormat **format) = 0;
	virtual int GetTrackCount(int kind, int *count) = 0;
	virtual int GetVideoTrack(int index, VideoProfilerTrackFormat **format) = 0;
	virtual int GetAudioTrack(int index, VideoProfilerTrackFormat **format) = 0;
	virtual int GetTextTrack(int index, VideoProfilerTrackFormat **format) = 0;
	virtual int GetThumbnailTrack(int index, VideoProfilerTrackFormat **format) = 0;
	virtual bool IsProtected() = 0;
	/* the time playable from the first size bytes of the movie's file of fileSize bytes */
	virtual int GetPlayableTime(int reserved, SceUInt64 size, SceInt64 fileSize,
				    SceUInt32 timescale, SceInt64 *time) = 0;
	/* the same for the file at path */
	virtual int GetPlayableTimeOfFile(const char *path, SceUInt64 size, SceInt64 fileSize,
					  SceUInt32 timescale, SceInt64 *time) = 0;
	virtual bool HasSidecar() = 0;
	virtual int SelectLanguage(int kind, int language) = 0;
	virtual int Open() = 0;
	virtual int Close() = 0;
};

/* a video's profile: the movie read from the file, and the files kept beside it */
class VideoProfilerContent {
public:
	virtual ~VideoProfilerContent() {}
	virtual int GetMovie(VideoProfilerMovie **movie) = 0;
	virtual int ReleaseMovie(VideoProfilerMovie *movie) = 0;
	virtual int GetHandle(void **handle) = 0;
	virtual int GetType() = 0;
	virtual int GetFileList(VideoProfilerFileList **list) = 0;
	virtual int ReleaseFileList(VideoProfilerFileList *list) = 0;
};

/* the profiler, a stateless object of the caller's */
class VideoProfiler {
};

#ifdef __cplusplus
extern "C" {
#endif

/* the context the profiler works in (content_operation passes its caller's) */
int SceVideoProfiler_2DBE786B(void *context);
/* opens the profile of the video at path */
int SceVideoProfiler_4DBB7596(VideoProfiler *profiler, const char *path,
			      VideoProfilerContent **content, int flags);
/* the ID sceAppMgrLoopBackMount mounts empr0: under */
int SceVideoProfiler_B327FFA8(char *id);
/* closes a profile */
int SceVideoProfiler_E5B10A6B(VideoProfiler *profiler, VideoProfilerContent *content);

#ifdef __cplusplus
}
#endif

#endif /* LIBVIDEOPROFILER_VIDEOPROFILER_H */
