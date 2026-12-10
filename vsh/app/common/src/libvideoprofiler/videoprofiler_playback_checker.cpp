/*
 * The player's limits for each codec, and the container test every codec check ends in.
 */
#include <scetypes.h>
#include <std/string.h>
#include <regmgr/regmgr.h>
#include <vshbridge/vshbridge.h>
#include "videoprofiler_byte_order.h"
#include "videoprofiler_drm.h"
#include "videoprofiler_mp4_ffl_hndl.h"
#include "videoprofiler_path.h"
#include "videoprofiler_playback_checker.h"

#define DEBUG_VIDEOPLAYER_NO_PLAYBACK_CHECK	0x2

#define PLAYBACK_TIMESCALE			90000
#define PLAYBACK_DURATION_MAX			0x7FFFFFFF

/* protection the container test does not look at the extension for */
#define TRACK_PROTECTION_UNCHECKED		3

struct AvcLimit {
	SceUInt32 minWidth;
	SceUInt32 minHeight;
	SceUInt32 maxWidth;
	SceUInt32 maxHeight;
	SceUInt32 minWidthInMbs;
	SceUInt32 maxWidthInMbs;
	SceUInt32 minHeightInMapUnits;
	SceUInt32 maxHeightInMapUnits;
	SceUInt8 maxLevelIdc;
	SceUInt8 profileIdc;
};

struct Mpeg4Limit {
	SceUInt32 minWidth;
	SceUInt32 minHeight;
	SceUInt32 maxWidth;
	SceUInt32 maxHeight;
	SceUInt32 alignment;
	SceUInt32 maxPixels;
	int profile;
	SceUInt8 maxLevel;
};

struct AacLimit {
	SceUInt32 maxChannels;
	SceUInt32 sampleRate;
	SceUInt32 minBitrate;
	SceUInt32 maxBitrate;
	SceUInt8 audioObjectType;
};

VideoProfilerPlaybackChecker::VideoProfilerPlaybackChecker()
	: m_ffl(NULL), m_checkEnabled(true), m_containerState(-1), m_marlinAllowed(true)
{
}

VideoProfilerPlaybackChecker::~VideoProfilerPlaybackChecker()
{
}

int VideoProfilerPlaybackChecker::Initialize(VideoProfilerMp4FflHndl *ffl)
{
	int debug;

	if (sceRegMgrGetKeyInt("/CONFIG/VIDEO/", "debug_videoplayer", &debug) == 0 &&
	    (debug & DEBUG_VIDEOPLAYER_NO_PLAYBACK_CHECK) != 0)
		m_checkEnabled = false;
	m_ffl = ffl;
	return 0;
}

int VideoProfilerPlaybackChecker::Terminate()
{
	return 0;
}

bool VideoProfilerPlaybackChecker::IsDurationSupported(SceUInt64 duration)
{
	return duration <= PLAYBACK_DURATION_MAX;
}

int VideoProfilerPlaybackChecker::CheckContainer(VideoProfilerTrackFormat *format)
{
	if (m_containerState < 0) {
		m_containerState = 1;
		if (m_ffl == NULL)
			return 0;

		VideoProfilerPath path(m_ffl->m_path);
		const char *extension = path.GetExtension();
		const char *drive = path.GetDrive();
		const char *extensions[4] = { "MP4", "M4V", "MNV", "MGV" };
		VideoProfilerTrack *track = format->track;

		if (track != NULL && track->protection != VIDEO_PROFILER_DRM_TYPE_MGV &&
		    track->protection != TRACK_PROTECTION_UNCHECKED) {
			int i;

			for (i = 0; i < 4; i++) {
				size_t length = sce_paf_strlen(extensions[i]);

				if (extension != NULL &&
				    sce_paf_strncasecmp(extension, extensions[i], length) == 0 &&
				    extension[length] == '\0')
					break;
			}
			if (i >= 4)
				m_containerState = 0;

			/* on the lm drive only MGV files */
			char lmDrive[] = "lm";
			char mgvExtension[] = "MGV";

			if (m_containerState != 0 && drive != NULL &&
			    sce_paf_strncmp(drive, lmDrive, sce_paf_strlen(lmDrive)) == 0 &&
			    sce_paf_strncmp(extension, mgvExtension, sce_paf_strlen(mgvExtension)) != 0)
				m_containerState = 0;
		}
		if (vshSblAimgrIsTool() != 0 && vshSblQafMgrIsAllowMarlinTest() == 0)
			m_marlinAllowed = false;
	}
	return m_containerState;
}

bool VideoProfilerPlaybackChecker::CheckAvc(VideoProfilerTrackFormat *format)
{
	const AvcLimit limits[3] = {
		{ 64, 64, 1920, 1080, 4, 120, 4, 68, 255, 66 },
		{ 64, 64, 1920, 1080, 4, 120, 4, 68, 255, 77 },
		{ 64, 64, 1920, 1080, 4, 120, 4, 68, 255, 100 },
	};
	bool supported = false;
	VideoProfilerAvcInfo *avc = format->avc;

	for (int i = 0; i < 3; i++) {
		const AvcLimit *limit = &limits[i];

		if (avc->width >= limit->minWidth && avc->width <= limit->maxWidth &&
		    avc->height >= limit->minHeight && avc->height <= limit->maxHeight &&
		    avc->widthInMbs >= limit->minWidthInMbs &&
		    avc->widthInMbs <= limit->maxWidthInMbs &&
		    avc->heightInMapUnits >= limit->minHeightInMapUnits &&
		    avc->heightInMapUnits <= limit->maxHeightInMapUnits &&
		    avc->levelIdc <= limit->maxLevelIdc &&
		    (avc->profileIdc == limit->profileIdc ||
		     (avc->constraintSet0 | avc->constraintSet1) != 0)) {
			if (CheckContainer(format) != 0)
				supported = true;
			break;
		}
	}
	if (supported) {
		if (avc->widthInMbs * avc->heightInMapUnits <= 1620 && avc->width >= 1200)
			supported = false;
		if (avc->levelIdc <= 30 && avc->width >= 1200)
			supported = false;
		if (avc->hasFramePacking)
			supported = false;
		else if (supported && avc->protectedContent && (avc->width > 720 || avc->height > 576))
			supported = false;
	}
	if (avc->protectedContent && !m_marlinAllowed)
		supported = false;
	return supported;
}

bool VideoProfilerPlaybackChecker::CheckMpeg4(VideoProfilerTrackFormat *format)
{
	const Mpeg4Limit limits[3] = {
		{ 64, 64, 1280, 720, 8, 921600, 0, 6 },
		{ 64, 64, 320, 240, 8, 76800, 1, 3 },
		{ 64, 64, 1280, 720, 8, 921600, 2, 4 },
	};
	bool supported = false;
	VideoProfilerTrackFormat *checked = format;
	VideoProfilerMpeg4Info *mpeg4 = format->mpeg4;

	for (int i = 0; i < 3; i++) {
		const Mpeg4Limit *limit = &limits[i];

		if (mpeg4->width >= limit->minWidth && mpeg4->height >= limit->minHeight &&
		    mpeg4->width % limit->alignment == 0 && mpeg4->height % limit->alignment == 0 &&
		    mpeg4->width * mpeg4->height <= limit->maxPixels &&
		    mpeg4->level <= limit->maxLevel && mpeg4->profile == limit->profile)
			supported = CheckContainer(checked) != 0;
	}
	return supported;
}

int VideoProfilerPlaybackChecker::CheckVideo(VideoProfilerTrackFormat *format)
{
	SceInt64 duration = 0;
	int supported = 0;
	int durationSupported = 0;

	VideoProfilerConvertTimeScale(format->track->duration, format->track->timescale,
				      PLAYBACK_TIMESCALE, &duration);
	if (m_checkEnabled) {
		if (format->track->codecType == VIDEO_PROFILER_CODEC_MPEG4) {
			bool codecSupported = CheckMpeg4(format);

			supported = IsDurationSupported(duration) & codecSupported;
		}
		if (format->track->codecType == VIDEO_PROFILER_CODEC_AVC) {
			bool codecSupported = CheckAvc(format);

			if (IsDurationSupported(duration))
				durationSupported = 1;
			supported = codecSupported & durationSupported;
		}
	} else {
		supported = 1;
	}
	return supported;
}

bool VideoProfilerPlaybackChecker::CheckAac(VideoProfilerTrackFormat *format)
{
	const AacLimit limits[6] = {
		{ 2, 16000, 0, 262144, 2 },
		{ 2, 22050, 0, 262144, 2 },
		{ 2, 24000, 0, 262144, 2 },
		{ 2, 32000, 0, 262144, 2 },
		{ 2, 44100, 0, 262144, 2 },
		{ 2, 48000, 0, 262144, 2 },
	};
	bool supported = false;
	VideoProfilerAacInfo *aac = format->aac;

	for (int i = 0; i < 6; i++) {
		const AacLimit *limit = &limits[i];

		if (aac->audioObjectType == limit->audioObjectType &&
		    aac->channelCount <= limit->maxChannels &&
		    aac->sampleRate == limit->sampleRate &&
		    aac->averageBitrate >= limit->minBitrate &&
		    aac->averageBitrate <= limit->maxBitrate) {
			if (CheckContainer(format) != 0)
				supported = true;
			break;
		}
	}
	return supported;
}

int VideoProfilerPlaybackChecker::CheckAudio(VideoProfilerTrackFormat *format)
{
	SceInt64 duration = 0;
	int supported = 0;

	VideoProfilerConvertTimeScale(format->track->duration, format->track->timescale,
				      PLAYBACK_TIMESCALE, &duration);
	if (m_checkEnabled) {
		if (format->track->codecType == VIDEO_PROFILER_CODEC_AAC)
			supported = CheckAac(format) & IsDurationSupported(duration);
	} else {
		supported = 1;
	}
	return supported;
}

bool VideoProfilerPlaybackChecker::CheckTrack(VideoProfilerTrackFormat *format)
{
	return true;
}

bool VideoProfilerPlaybackChecker::CheckText(VideoProfilerTrackFormat *format)
{
	return true;
}

bool VideoProfilerPlaybackChecker::CheckMovie()
{
	return true;
}
