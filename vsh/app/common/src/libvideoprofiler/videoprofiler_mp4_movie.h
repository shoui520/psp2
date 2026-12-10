/*
 * SceVideoProfilerMp4Movie: an MP4 file's movie read through SceLibFflMp4. Its video, audio,
 * text and thumbnail tracks are read when the movie opens, each with its format details and
 * whether the player can play it.
 */
#ifndef LIBVIDEOPROFILER_VIDEOPROFILER_MP4_MOVIE_H
#define LIBVIDEOPROFILER_VIDEOPROFILER_MP4_MOVIE_H

#include <scetypes.h>

#include "videoprofiler.h"
#include "videoprofiler_mp4_ffl_hndl.h"
#include "videoprofiler_playback_checker.h"
#include "videoprofiler_track.h"

typedef VideoProfilerFflListCache<SceUInt32, VideoProfilerTrackFormat> VideoProfilerTrackList;

/* the tracks of one kind the player chooses between */
struct VideoProfilerTrackGroup {
	SceUInt16 alternateGroup;	/* the enabled (or first) track's */
	SceUInt32 selected;		/* the index of the track played */
	SceUInt32 count;
};

class VideoProfilerMp4Movie : public VideoProfilerMovie {
public:
	typedef int (VideoProfilerMp4Movie::*ParseFunction)(SceUInt32 trackNumber,
							     VideoProfilerTrackFormat *format);
	typedef int (VideoProfilerMp4Movie::*ReleaseFunction)(VideoProfilerTrackFormat *format);
	typedef int (VideoProfilerPlaybackChecker::*CheckFunction)(VideoProfilerTrackFormat *format);

	VideoProfilerMp4Movie(VideoProfilerMp4FflHndl *hndl);
	int ReleaseTrack(VideoProfilerTrackFormat *format);
	int ClearTrackList(VideoProfilerTrackList *list, ReleaseFunction release);
	virtual int Close();
	virtual ~VideoProfilerMp4Movie();
	virtual int GetInfo(VideoProfilerMovieInfo **info);
	virtual int GetTrack(SceUInt32 trackNumber, VideoProfilerTrackFormat **format);
	virtual int GetTrackCount(int kind, int *count);
	virtual int GetVideoTrack(int index, VideoProfilerTrackFormat **format);
	virtual int GetAudioTrack(int index, VideoProfilerTrackFormat **format);
	virtual int GetTextTrack(int index, VideoProfilerTrackFormat **format);
	virtual int GetThumbnailTrack(int index, VideoProfilerTrackFormat **format);
	bool IsBrandCompatible(SceUInt32 brand);
	int GetFileProfile(SceUInt32 *profile);
	virtual bool IsProtected();
	virtual int SelectLanguage(int kind, int language);
	virtual int GetPlayableTime(int reserved, SceUInt64 size, SceInt64 fileSize,
				    SceUInt32 timescale, SceInt64 *time);
	virtual int GetPlayableTimeOfFile(const char *path, SceUInt64 size, SceInt64 fileSize,
					  SceUInt32 timescale, SceInt64 *time);
	/* the time of the main track's sample at byte size of a file whose moov is headerSize */
	virtual int GetPlayableTimeAt(SceUInt32 headerSize, SceUInt64 size, SceInt64 fileSize,
				      SceUInt32 timescale, SceInt64 *time);
	int SetupGroup(VideoProfilerTrackList *list, VideoProfilerTrackGroup *group,
		       ReleaseFunction release);
	int MatchAudio(VideoProfilerTrackList *list, VideoProfilerTrackGroup *group);
	int CheckSidecar();
	virtual bool HasSidecar() { return m_hasSidecar; }
	int ReleaseText(VideoProfilerTrackFormat *format);
	int AppendTrack(VideoProfilerTrackList *list, VideoProfilerTrackFormat *format) __attribute__((noinline));
	bool IsSynced(SceUInt32 trackNumber, VideoProfilerTrackFormat *text,
		      VideoProfilerTrackFormat *video);
	int ParseText(SceUInt32 trackNumber, VideoProfilerTrackFormat *format);
	int CreateTrack(SceUInt32 trackNumber, VideoProfilerTrack **track);
	int AddTextTrack(SceUInt32 trackNumber);
	int AddTrack(SceUInt32 trackNumber, ParseFunction parse, CheckFunction check,
		     ReleaseFunction release, VideoProfilerTrackList *list);
	int LoadTracks();
	int LoadMovieHeader();
	virtual int Open();
	int LoadVideoProfile(VideoProfilerTrackFormat *format);
	int ParseAvc(const FflMp4VisualEntryInfo *entry, FflMp4SampleDescList *list,
		     VideoProfilerAvcInfo *info);
	int ParseMpeg4(const FflMp4VisualEntryInfo *entry, FflMp4SampleDescList *list,
		       VideoProfilerMpeg4Info *info);
	int ParseVideoFormat(SceUInt32 trackNumber, VideoProfilerTrackFormat *format);
	int LoadAudioProfile(VideoProfilerTrackFormat *format);
	int ParseAac(const FflMp4AudioEntryInfo *entry, FflMp4SampleDescList *list,
		     VideoProfilerAacInfo *info);
	int ParseAudioFormat(SceUInt32 trackNumber, VideoProfilerTrackFormat *format);
	int ParseThumbnail(SceUInt32 trackNumber, VideoProfilerTrackFormat *format);
	int ReleaseVideoFormat(VideoProfilerTrackFormat *format);
	int ReleaseAudioFormat(VideoProfilerTrackFormat *format);
	int ReleaseThumbnail(VideoProfilerTrackFormat *format);

private:
	VideoProfilerMp4FflHndl *m_hndl;
	VideoProfilerMp4FflHndl *m_ownedHndl;	/* closed and deleted with the movie */
	VideoProfilerMovieInfo m_info;
	SceUInt32 m_mainTrack;			/* the longest playable track, 0 for none */
	VideoProfilerTrackList m_videoTracks;
	VideoProfilerTrackList m_audioTracks;
	VideoProfilerTrackList m_textTracks;
	VideoProfilerTrackList m_thumbnailTracks;
	VideoProfilerTrackList m_otherTracks;	/* never filled */
	VideoProfilerFflListCache<SceUInt32, int> m_trackKinds;	/* VIDEO_PROFILER_TRACK_* */
	VideoProfilerPlaybackChecker m_checker;
	VideoProfilerTrackGroup m_videoGroup;
	VideoProfilerTrackGroup m_audioGroup;
	VideoProfilerTrackGroup m_textGroup;
	VideoProfilerTrackGroup m_thumbnailGroup;
	ParseFunction m_parse[3];		/* video, audio, thumbnail */
	ReleaseFunction m_release[4];		/* by VIDEO_PROFILER_TRACK_* */
	CheckFunction m_check[3];		/* video, audio, thumbnail */
	bool m_opened;
	bool m_fragmented;
	bool m_hasSidecar;			/* a .m4t file is kept beside the movie */
};

#endif /* LIBVIDEOPROFILER_VIDEOPROFILER_MP4_MOVIE_H */
