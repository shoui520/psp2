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

class VideoProfilerMediaInterface;
class VideoProfilerDrmInterface;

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
	virtual int GetMedia(VideoProfilerMediaInterface **media) = 0;
	virtual int ReleaseMedia(VideoProfilerMediaInterface *media) = 0;
	virtual int GetDrm(VideoProfilerDrmInterface **drm, int mode) = 0;
	virtual int ReleaseDrm(VideoProfilerDrmInterface *drm) = 0;
	virtual int Open() = 0;
	virtual int Close() = 0;
};

/* VideoProfilerContent::GetType(): the kind of file a profile reads */
#define VIDEO_PROFILER_CONTENT_MP4	0
#define VIDEO_PROFILER_CONTENT_ETS	1
#define VIDEO_PROFILER_CONTENT_UNKNOWN	2

/* how SceVideoProfiler_8F9AEFC6 opens a video */
struct VideoProfilerOpenParam {
	int mode;			/* VIDEO_PROFILER_MP4_FFL_* */
	int type;			/* VIDEO_PROFILER_CONTENT_*, for memory and streams */
	const char *path;
	SceUInt32 size;			/* for memory: the size of the file at path */
	bool smallCache;		/* read through a smaller cache */
};

/* the profiler, a stateless object of the caller's */
class VideoProfiler {
};

#ifdef __cplusplus
extern "C" {
#endif

/* the context the profiler works in (content_operation passes its caller's) */
int SceVideoProfiler_2DBE786B(void *context);
/* opens the profile of the video at path, through a smaller cache if smallCache */
int SceVideoProfiler_4DBB7596(VideoProfiler *profiler, const char *path,
			      VideoProfilerContent **content, bool smallCache);
/* the kind of file at path, VIDEO_PROFILER_CONTENT_*, from its extension */
int SceVideoProfiler_1980664C(VideoProfiler *profiler, const char *path, int *type);
/* opens the profile of a video as param says */
int SceVideoProfiler_8F9AEFC6(VideoProfiler *profiler, VideoProfilerOpenParam *param,
			      VideoProfilerContent **content);
/* the ID sceAppMgrLoopBackMount mounts empr0: under */
int SceVideoProfiler_B327FFA8(char *id);
/* closes a profile */
int SceVideoProfiler_E5B10A6B(VideoProfiler *profiler, VideoProfilerContent *content);

#ifdef __cplusplus
}
#endif

#endif /* LIBVIDEOPROFILER_VIDEOPROFILER_H */
