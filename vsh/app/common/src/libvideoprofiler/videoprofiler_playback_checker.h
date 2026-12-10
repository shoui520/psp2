/*
 * Whether the system's player can play a movie's tracks: the codec limits for AVC, MPEG-4 and
 * AAC, the container's extension and drive, and the Marlin test switch on tool units.
 */
#ifndef LIBVIDEOPROFILER_VIDEOPROFILER_PLAYBACK_CHECKER_H
#define LIBVIDEOPROFILER_VIDEOPROFILER_PLAYBACK_CHECKER_H

#include <scetypes.h>
#include "videoprofiler_track.h"

class VideoProfilerMp4FflHndl;

class VideoProfilerPlaybackChecker {
public:
	VideoProfilerPlaybackChecker();
	~VideoProfilerPlaybackChecker();
	int Initialize(VideoProfilerMp4FflHndl *ffl);
	int Terminate();
	bool IsDurationSupported(SceUInt64 duration);
	int CheckContainer(VideoProfilerTrackFormat *format);
	bool CheckAvc(VideoProfilerTrackFormat *format);
	bool CheckMpeg4(VideoProfilerTrackFormat *format);
	int CheckVideo(VideoProfilerTrackFormat *format);
	bool CheckAac(VideoProfilerTrackFormat *format);
	int CheckAudio(VideoProfilerTrackFormat *format);
	bool CheckTrack(VideoProfilerTrackFormat *format);
	bool CheckText(VideoProfilerTrackFormat *format);
	bool CheckMovie();

private:
	VideoProfilerMp4FflHndl *m_ffl;
	bool m_checkEnabled;		/* off with bit 1 of /CONFIG/VIDEO/debug_videoplayer */
	int m_containerState;		/* -1 until checked, then 0 or 1 */
	bool m_marlinAllowed;
};

#endif /* LIBVIDEOPROFILER_VIDEOPROFILER_PLAYBACK_CHECKER_H */
