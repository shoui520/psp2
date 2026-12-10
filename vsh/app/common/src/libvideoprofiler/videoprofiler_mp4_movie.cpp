/*
 * SceVideoProfilerMp4Movie: an MP4 file's movie read through SceLibFflMp4.
 */

#include <scetypes.h>
#include <std/string.h>
#include <fflmp4.h>
#include <ff4_api.h>

#include "ffl_vu_mp4.h"
#include "videoprofiler_avc_parser.h"
#include "videoprofiler_byte_order.h"
#include "videoprofiler_error.h"
#include "videoprofiler_memory.h"
#include "videoprofiler_mp4_check.h"
#include "videoprofiler_mp4_movie.h"
#include "videoprofiler_mpeg4_parser.h"
#include "videoprofiler_path.h"

/* VideoProfilerMp4FflHndl::m_type values without a file of their own to look beside */
#define VIDEO_PROFILER_MP4_FFL_STREAM	3

/* the track reference a text track is synchronised to its video with */
#define TRACK_REFERENCE_SYNC		VIDEO_PROFILER_FOURCC('s', 'y', 'n', 'c')

#define HANDLER_VIDEO			VIDEO_PROFILER_FOURCC('v', 'i', 'd', 'e')
#define HANDLER_SOUND			VIDEO_PROFILER_FOURCC('s', 'o', 'u', 'n')
#define HANDLER_GRAPHICS		VIDEO_PROFILER_FOURCC('G', 'R', 'A', 'P')
#define HANDLER_OBJECT_DESCRIPTOR	VIDEO_PROFILER_FOURCC('o', 'd', 's', 'm')

/* the zpck of a video track's metadata: the movie's video, or its thumbnail */
#define ZPCK_TYPE_VIDEO			1
#define ZPCK_TYPE_THUMBNAIL		2

/* the AVC profile_idc values the profiler names */
#define AVC_PROFILE_IDC_BASELINE	66
#define AVC_PROFILE_IDC_MAIN		77
#define AVC_PROFILE_IDC_HIGH		100

/* MPEG-4 Part 2 profiles */
#define MPEG4_PROFILE_SIMPLE				0
#define MPEG4_PROFILE_ADVANCED_SIMPLE			1
#define MPEG4_PROFILE_ADVANCED_CODING_EFFICIENCY	2
#define MPEG4_PROFILE_OTHER				6

/* the AAC audio object type the sampling details are read for: AAC LC */
#define AAC_OBJECT_TYPE_LC		2
#define AAC_SAMPLING_INDEX_EXPLICIT	15
#define AAC_CHANNEL_CONFIG_7_1		7

/* the frame packing arrangements the player shows in 3D (H.264 frame_packing_arrangement_type) */
#define FRAME_PACKING_SIDE_BY_SIDE	3
#define FRAME_PACKING_TOP_BOTTOM	4
#define FRAME_PACKING_TEMPORAL		5

/* bit 0 of the file profile: protected content */
#define FILE_PROFILE_PROTECTED		0x1
/* bit 2 of an audio profile's flags */
#define AUDIO_PROFILE_FLAG		0x4

VideoProfilerMp4Movie::VideoProfilerMp4Movie(VideoProfilerMp4FflHndl *hndl)
	: m_hndl(NULL), m_ownedHndl(NULL), m_opened(false), m_fragmented(false),
	  m_hasSidecar(false)
{
	m_hndl = hndl;
	m_videoGroup.alternateGroup = 0;
	m_videoGroup.selected = 0;
	m_videoGroup.count = 0;
	m_audioGroup.alternateGroup = 0;
	m_audioGroup.selected = 0;
	m_audioGroup.count = 0;
	m_textGroup.alternateGroup = 0;
	m_textGroup.selected = 0;
	m_textGroup.count = 0;
	m_thumbnailGroup.alternateGroup = 0;
	m_thumbnailGroup.selected = 0;
	m_thumbnailGroup.count = 0;
	m_mainTrack = 0;
	sce_paf_memset(&m_info, 0, sizeof(m_info));
}

int VideoProfilerMp4Movie::ReleaseTrack(VideoProfilerTrackFormat *format)
{
	if (format == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	if (m_hndl == NULL)
		return VIDEO_PROFILER_ERROR_NOT_READY;
	if (format->track != NULL) {
		delete format->track;
		format->track = NULL;
	}
	return 0;
}

int VideoProfilerMp4Movie::ClearTrackList(VideoProfilerTrackList *list, ReleaseFunction release)
{
	for (int i = 0; i < list->GetCount(); i++) {
		VideoProfilerTrackFormat *format = list->GetAt(i);

		if (format != NULL) {
			if (release != NULL)
				(this->*release)(format);
			if (m_hndl != NULL && format->track != NULL) {
				delete format->track;
				format->track = NULL;
			}
		}
	}
	list->Clear();
	return 0;
}

int VideoProfilerMp4Movie::Close()
{
	if (m_mainTrack != 0 && m_hndl != NULL)
		m_hndl->CloseTrack(m_mainTrack);
	m_checker.Terminate();
	ClearTrackList(&m_videoTracks, m_release[VIDEO_PROFILER_TRACK_VIDEO]);
	ClearTrackList(&m_audioTracks, m_release[VIDEO_PROFILER_TRACK_AUDIO]);
	ClearTrackList(&m_textTracks, m_release[VIDEO_PROFILER_TRACK_TEXT]);
	ClearTrackList(&m_thumbnailTracks, m_release[VIDEO_PROFILER_TRACK_THUMBNAIL]);
	if (m_ownedHndl != NULL) {
		m_ownedHndl->Close();
		delete m_ownedHndl;
		m_ownedHndl = NULL;
	}
	return 0;
}

VideoProfilerMp4Movie::~VideoProfilerMp4Movie()
{
	Close();
}

int VideoProfilerMp4Movie::GetInfo(VideoProfilerMovieInfo **info)
{
	if (info == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	*info = &m_info;
	return 0;
}

int VideoProfilerMp4Movie::GetTrack(SceUInt32 trackNumber, VideoProfilerTrackFormat **format)
{
	VideoProfilerTrackList *list;
	int ret = 0;
	int *kind = m_trackKinds.Find(trackNumber);

	if (kind == NULL)
		return VIDEO_PROFILER_ERROR_NOT_AVAILABLE;
	switch (*kind) {
	case VIDEO_PROFILER_TRACK_VIDEO:
		list = &m_videoTracks;
		break;
	case VIDEO_PROFILER_TRACK_AUDIO:
		list = &m_audioTracks;
		break;
	case VIDEO_PROFILER_TRACK_TEXT:
		list = &m_textTracks;
		break;
	case VIDEO_PROFILER_TRACK_THUMBNAIL:
		list = &m_thumbnailTracks;
		break;
	default:
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	}
	if (list != NULL) {
		VideoProfilerTrackFormat *found = list->Find(trackNumber);

		if (found != NULL) {
			*format = found;
			return ret;
		}
	}
	return VIDEO_PROFILER_ERROR_NOT_AVAILABLE;
}

int VideoProfilerMp4Movie::GetTrackCount(int kind, int *count)
{
	if (count == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	switch (kind) {
	case VIDEO_PROFILER_TRACK_VIDEO:
		*count = m_videoTracks.GetCount();
		break;
	case VIDEO_PROFILER_TRACK_AUDIO:
		*count = m_audioTracks.GetCount();
		break;
	case VIDEO_PROFILER_TRACK_TEXT:
		*count = m_textTracks.GetCount();
		break;
	}
	return 0;
}

int VideoProfilerMp4Movie::GetVideoTrack(int index, VideoProfilerTrackFormat **format)
{
	if (format == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;

	int position = 0;

	if (m_videoGroup.count != 0)
		position = (index + m_videoGroup.selected) % m_videoGroup.count;

	VideoProfilerTrackFormat *found = m_videoTracks.GetAt(position);

	if (found == NULL)
		return VIDEO_PROFILER_ERROR_NOT_AVAILABLE;
	*format = found;
	return 0;
}

int VideoProfilerMp4Movie::GetAudioTrack(int index, VideoProfilerTrackFormat **format)
{
	if (format == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;

	int position = 0;

	if (m_audioGroup.count != 0)
		position = (index + m_audioGroup.selected) % m_audioGroup.count;

	VideoProfilerTrackFormat *found = m_audioTracks.GetAt(position);

	if (found == NULL)
		return VIDEO_PROFILER_ERROR_NOT_AVAILABLE;
	*format = found;
	return 0;
}

int VideoProfilerMp4Movie::GetTextTrack(int index, VideoProfilerTrackFormat **format)
{
	if (format == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;

	int position = 0;

	if (m_textGroup.count != 0)
		position = (index + m_textGroup.selected) % m_textGroup.count;

	VideoProfilerTrackFormat *found = m_textTracks.GetAt(position);

	if (found == NULL)
		return VIDEO_PROFILER_ERROR_NOT_AVAILABLE;
	*format = found;
	return 0;
}

int VideoProfilerMp4Movie::GetThumbnailTrack(int index, VideoProfilerTrackFormat **format)
{
	if (format == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;

	int position = 0;

	if (m_thumbnailGroup.count != 0)
		position = (index + m_thumbnailGroup.selected) % m_thumbnailGroup.count;

	VideoProfilerTrackFormat *found = m_thumbnailTracks.GetAt(position);

	if (found == NULL)
		return VIDEO_PROFILER_ERROR_NOT_AVAILABLE;
	*format = found;
	return 0;
}

/* whether the file is one of Sony's: its major brand, or a compatible brand, is */
bool VideoProfilerMp4Movie::IsBrandCompatible(SceUInt32 brand)
{
	const SceUInt32 brands[] = {
		VIDEO_PROFILER_FOURCC('M', 'S', 'N', 'V'),
		VIDEO_PROFILER_FOURCC('M', 'G', 'S', 'V'),
		VIDEO_PROFILER_FOURCC('M', 'S', 'S', 'V')
	};
	int found;

	for (SceUInt32 i = 0; i < 3; i++) {
		if (brand == brands[i])
			return true;
		if (VideoProfilerConvertFflError(SceLibFflMp4_FF1253C6(m_hndl->GetFile(), brands[i],
								       &found)) == 0 &&
		    found != 0)
			return true;
	}
	return false;
}

int VideoProfilerMp4Movie::GetFileProfile(SceUInt32 *profile)
{
	if (!IsBrandCompatible(m_info.majorBrand))
		return VIDEO_PROFILER_ERROR_NOT_AVAILABLE;
	return VideoProfilerConvertFflError(SceLibFflMp4_E21A2982(m_hndl->GetFile(), 1, profile));
}

bool VideoProfilerMp4Movie::IsProtected()
{
	SceUInt32 profile;

	return GetFileProfile(&profile) == 0 && (profile & FILE_PROFILE_PROTECTED) != 0;
}

int VideoProfilerMp4Movie::SelectLanguage(int kind, int language)
{
	VideoProfilerTrackList *list;
	VideoProfilerTrackGroup *group;

	if (kind != VIDEO_PROFILER_TRACK_AUDIO && kind != VIDEO_PROFILER_TRACK_TEXT)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	if (kind == VIDEO_PROFILER_TRACK_AUDIO) {
		list = &m_audioTracks;
		group = &m_audioGroup;
	} else {
		list = &m_textTracks;
		group = &m_textGroup;
	}
	for (int i = 0; i < list->GetCount(); i++) {
		if (list->GetAt(i)->track->language == (SceUInt32)language) {
			group->selected = i;
			break;
		}
	}
	return 0;
}

int VideoProfilerMp4Movie::GetPlayableTime(int reserved, SceUInt64 size, SceInt64 fileSize,
					   SceUInt32 timescale, SceInt64 *time)
{
	VideoProfilerMp4Scan scan;

	if (m_hndl->m_type == VIDEO_PROFILER_MP4_FFL_MEMORY ||
	    m_hndl->m_type == VIDEO_PROFILER_MP4_FFL_STREAM)
		return VIDEO_PROFILER_ERROR_NOT_SUPPORTED;
	if (VideoProfilerScanMp4(m_hndl->m_path, size + 1, fileSize, &scan) != 0 ||
	    scan.layout != VIDEO_PROFILER_MP4_LAYOUT_MOOV_FIRST)
		return VIDEO_PROFILER_ERROR_NOT_READY;
	return GetPlayableTimeAt(scan.moovSize, size, fileSize, timescale, time);
}

int VideoProfilerMp4Movie::GetPlayableTimeOfFile(const char *path, SceUInt64 size,
						 SceInt64 fileSize, SceUInt32 timescale,
						 SceInt64 *time)
{
	VideoProfilerMp4Scan scan;

	if (VideoProfilerScanMp4(path, size + 1, fileSize, &scan) != 0 ||
	    (scan.layout != VIDEO_PROFILER_MP4_LAYOUT_MOOV_FIRST &&
	     scan.layout != VIDEO_PROFILER_MP4_LAYOUT_MDAT_FIRST))
		return VIDEO_PROFILER_ERROR_NOT_READY;

	SceUInt32 headerSize = 0;

	if (scan.layout == VIDEO_PROFILER_MP4_LAYOUT_MOOV_FIRST)
		headerSize = scan.moovSize;
	return GetPlayableTimeAt(headerSize, size, fileSize, timescale, time);
}

int VideoProfilerMp4Movie::GetPlayableTimeAt(SceUInt32 headerSize, SceUInt64 size,
					     SceInt64 fileSize, SceUInt32 timescale,
					     SceInt64 *time)
{
	VideoProfilerTrackFormat *format = NULL;
	SceUInt64 syncTime;
	FflMp4SampleInfo sample;
	int ret;

	ret = GetTrack(m_mainTrack, &format);
	if (ret == 0) {
		if (format == NULL || format->track == NULL)
			return VIDEO_PROFILER_ERROR_NOT_READY;

		SceUInt64 duration = format->track->duration;
		SceUInt64 sampleTime = duration * (size - headerSize) / (fileSize - headerSize);

		if (fileSize < (SceInt64)size)
			sampleTime = duration;
		syncTime = 0;
		ret = VideoProfilerConvertFflError(SceLibFflMp4_81059EC0(m_hndl->GetFile(),
									 m_mainTrack, sampleTime,
									 sampleTime == 0, 0,
									 &syncTime, &sample));
		if (ret == 0) {
			bool forward = size > sample.offset;

			syncTime += sample.duration;
			if (fileSize > (SceInt64)size) {
				while (size < sample.offset || size >= sample.offset + sample.size) {
					if (forward == true &&
					    sampleTime + sample.duration > format->track->duration)
						break;
					if (forward == false && sampleTime < sample.duration)
						break;
					if (forward == true) {
						if (size < sample.offset)
							break;
						sampleTime += sample.duration;
					} else {
						if (size > sample.offset)
							break;
						sampleTime -= sample.duration;
					}
					if (VideoProfilerConvertFflError(
						    SceLibFflMp4_81059EC0(m_hndl->GetFile(), m_mainTrack,
									  sampleTime, forward, 0,
									  &syncTime, &sample)) != 0)
						break;
					syncTime += sample.duration;
				}
			}
			VideoProfilerConvertTimeScale(syncTime, format->track->timescale, timescale,
						      time);
			ret = 0;
		}
	}
	return ret;
}

int VideoProfilerMp4Movie::SetupGroup(VideoProfilerTrackList *list, VideoProfilerTrackGroup *group,
				      ReleaseFunction release)
{
	SceUInt16 alternateGroup = 0;
	SceUInt32 first = 0;
	int count = list->GetCount();

	for (int i = 0; i < count; i++) {
		VideoProfilerTrack *track = list->GetAt(i)->track;

		if (i == 0) {
			alternateGroup = track->alternateGroup;
			first = track->index;
		}
		if (track->flags & 1) {
			alternateGroup = track->alternateGroup;
			first = track->index;
			break;
		}
	}
	for (int i = 0; i < count; i++) {
		VideoProfilerTrack *track = list->GetAt(i)->track;

		if (track->alternateGroup != alternateGroup)
			track->playable = false;
		if (track->index == first)
			group->selected = i;
	}
	group->alternateGroup = alternateGroup;
	group->count = count;
	return 0;
}

/* only the audio tracks that sound like the one played stay playable */
int VideoProfilerMp4Movie::MatchAudio(VideoProfilerTrackList *list, VideoProfilerTrackGroup *group)
{
	VideoProfilerTrackFormat *audio = NULL;
	int ret = 0;

	GetAudioTrack(0, &audio);
	if (audio == NULL)
		return 0;

	VideoProfilerAacInfo *selected = audio->aac;
	int count = list->GetCount();

	if (!audio->track->playable) {
		bool found = false;

		for (int i = 0; i < count; i++) {
			VideoProfilerTrackFormat *format = list->GetAt(i);

			if (group->alternateGroup == format->track->alternateGroup &&
			    format->track->playable) {
				selected = format->aac;
				group->selected = i;
				found = true;
			}
		}
		if (!found)
			return ret;
	}
	for (int i = 0; i < count; i++) {
		VideoProfilerTrackFormat *format = list->GetAt(i);

		if (format->track->playable &&
		    (format->aac->channelCount != selected->channelCount ||
		     format->aac->sampleRate != selected->sampleRate))
			format->track->playable = false;
	}
	return ret;
}

int VideoProfilerMp4Movie::CheckSidecar()
{
	int ret = 0;
	char *sidecarPath;

	if (m_hndl->m_type == VIDEO_PROFILER_MP4_FFL_MEMORY ||
	    m_hndl->m_type == VIDEO_PROFILER_MP4_FFL_STREAM)
		return VIDEO_PROFILER_ERROR_NOT_SUPPORTED;

	sidecarPath = NULL;

	VideoProfilerPath *path = new (VideoProfilerGetHeap()) VideoProfilerPath(m_hndl->m_path);

	if (path != NULL) {
		ret = path->MakePath(NULL, "m4t", &sidecarPath);
		if (ret == 0) {
			VideoProfilerPath *sidecar =
				new (VideoProfilerGetHeap()) VideoProfilerPath(sidecarPath);

			if (sidecar != NULL && sidecar->Exists())
				m_hasSidecar = true;
		}
		delete path;
	}
	if (sidecarPath != NULL)
		delete[] sidecarPath;
	return ret;
}

int VideoProfilerMp4Movie::ReleaseText(VideoProfilerTrackFormat *format)
{
	return 0;
}

int VideoProfilerMp4Movie::AppendTrack(VideoProfilerTrackList *list,
				       VideoProfilerTrackFormat *format)
{
	list->Add(format->track->index, *format);
	return 0;
}

/* whether the text track is synchronised to the video track and drawn above it */
bool VideoProfilerMp4Movie::IsSynced(SceUInt32 trackNumber, VideoProfilerTrackFormat *text,
				     VideoProfilerTrackFormat *video)
{
	SceUInt32 count = 0;
	VideoProfilerTrack *videoTrack = video->track;
	VideoProfilerTrack *textTrack = text->track;

	if (VideoProfilerConvertFflError(SceLibFflMp4_EB3B02C1(
		    m_hndl->GetFile(), m_hndl->GetTrefList(trackNumber, TRACK_REFERENCE_SYNC),
		    &count)) != 0)
		return false;

	bool synced = false;

	for (SceUInt32 i = 0; i < count;) {
		SceUInt32 id;

		i++;
		if (VideoProfilerConvertFflError(SceLibFflMp4_22A7E98B(
			    m_hndl->GetFile(), m_hndl->GetTrefList(trackNumber, TRACK_REFERENCE_SYNC),
			    i, &id)) != 0)
			return false;
		if (id == videoTrack->index)
			synced = true;
	}
	if (synced && textTrack->layer >= videoTrack->layer)
		synced = false;
	return synced;
}

int VideoProfilerMp4Movie::ParseText(SceUInt32 trackNumber, VideoProfilerTrackFormat *format)
{
	if (format == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;

	VideoProfilerTrack *track = format->track;

	if (track == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	if (m_hndl == NULL)
		return VIDEO_PROFILER_ERROR_NOT_READY;
	track->codecType = VIDEO_PROFILER_CODEC_TEXT;
	return 0;
}

int VideoProfilerMp4Movie::CreateTrack(SceUInt32 trackNumber, VideoProfilerTrack **track)
{
	int language;
	SceUInt64 duration;
	FflMp4MediaHeader mediaHeader;
	FflMp4TrackHeader trackHeader;
	int ret;

	if (track == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	if (m_hndl == NULL)
		return VIDEO_PROFILER_ERROR_NOT_READY;

	duration = 0;

	VideoProfilerTrack *created = new (VideoProfilerGetHeap()) VideoProfilerTrack;

	if (created == NULL) {
		ret = VIDEO_PROFILER_ERROR_NO_MEMORY;
	} else {
		ret = VideoProfilerConvertFflError(SceLibFflMp4_14900E0E(m_hndl->GetFile(), trackNumber,
									 &trackHeader));
		if (ret == 0) {
			ret = VideoProfilerConvertFflError(SceLibFflMp4_6DAD9DD1(m_hndl->GetFile(),
										 trackNumber,
										 &mediaHeader));
			if (ret == 0) {
				bool withFragments = ((m_hndl->m_boxes & FFLMP4_HAS_MOOF) == 0 ||
						      (m_hndl->m_boxes & FFLMP4_HAS_MFRA) != 0) &&
						     m_fragmented;

				ret = VideoProfilerConvertFflError(SceLibFflMp4_C3B2C306(
					m_hndl->GetFile(), trackNumber, withFragments, &duration));
				if (ret == 0) {
					VideoProfilerGetLanguageFromCode(mediaHeader.language, &language);
					created->index = trackNumber;
					created->language = language;
					created->duration = duration;
					created->timescale = mediaHeader.timescale;
					created->codecType = VIDEO_PROFILER_CODEC_UNKNOWN;
					created->alternateGroup = trackHeader.alternate_group;
					created->layer = trackHeader.layer;
					created->flags = trackHeader.flags;
					created->trackId = trackHeader.track_id;
					created->protection = m_hndl->m_type;
					for (int i = 0; i < 9; i++)
						created->matrix[i] = trackHeader.matrix[i];
					*track = created;
					return 0;
				}
			}
		}
	}
	if (created != NULL)
		delete created;
	return ret;
}

int VideoProfilerMp4Movie::AddTextTrack(SceUInt32 trackNumber)
{
	VideoProfilerTrackFormat *video;
	VideoProfilerTrackFormat format;
	int ret;

	format.track = NULL;
	format.avc = NULL;
	ret = CreateTrack(trackNumber, &format.track);
	if (ret == 0) {
		if (format.track != NULL && m_hndl != NULL) {
			format.track->codecType = VIDEO_PROFILER_CODEC_TEXT;
			ret = GetVideoTrack(0, &video);
			if (ret == 0) {
				if (!IsSynced(trackNumber, &format, video)) {
					if (m_hndl != NULL && format.track != NULL)
						delete format.track;
					return ret;
				}
				if (format.track != NULL) {
					format.track->playable = m_checker.CheckTrack(&format);
					AppendTrack(&m_textTracks, &format);
					return ret;
				}
			}
		} else {
			ret = VIDEO_PROFILER_ERROR_TOO_LARGE;
		}
	}
	if (m_hndl != NULL && format.track != NULL)
		delete format.track;
	return ret;
}

int VideoProfilerMp4Movie::AddTrack(SceUInt32 trackNumber, ParseFunction parse,
				    CheckFunction check, ReleaseFunction release,
				    VideoProfilerTrackList *list)
{
	VideoProfilerTrackFormat format;
	int ret;

	format.avc = NULL;
	format.track = NULL;
	ret = CreateTrack(trackNumber, &format.track);
	if (ret == 0) {
		if (parse != NULL)
			ret = (this->*parse)(trackNumber, &format);
		if (ret != 0) {
			ret = VIDEO_PROFILER_ERROR_TOO_LARGE;
		} else if (format.track != NULL) {
			format.track->playable = (m_checker.*check)(&format);
			AppendTrack(list, &format);
			return 0;
		}
	}
	(this->*release)(&format);
	if (m_hndl != NULL && format.track != NULL)
		delete format.track;
	return ret;
}

int VideoProfilerMp4Movie::LoadTracks()
{
	FflMp4Handler handler;
	int ret = 0;
	bool aborted = false;
	SceUInt32 i;

	if (m_hndl == NULL)
		return VIDEO_PROFILER_ERROR_NOT_READY;

	/* the movie's video first */
	for (i = 0; i < m_info.trackCount; i++) {
		SceUInt32 trackNumber = i + 1;

		ret = m_hndl->OpenTrack(trackNumber);
		if (ret == 0)
			ret = VideoProfilerConvertFflError(SceLibFflMp4_83560726(m_hndl->GetFile(),
										 trackNumber, &handler));
		if (ret != 0) {
			aborted = true;
			break;
		}
		if (handler.handler_type == HANDLER_VIDEO) {
			if (m_hndl->GetMtdtList(trackNumber) != NULL) {
				SceUInt32 index;
				FflMp4MetadataInfo info;
				FflMp4ZpckInfo zpck;

				ret = VideoProfilerConvertFflError(SceLibFflMp4_D3C6FF96(
					m_hndl->GetFile(), m_hndl->GetMtdtList(trackNumber), &index, &info,
					&zpck));
				if (ret == VIDEO_PROFILER_ERROR_NOT_AVAILABLE ||
				    (ret == 0 && zpck.fourcc == ZPCK_TYPE_VIDEO)) {
					ret = AddTrack(trackNumber, m_parse[VIDEO_PROFILER_TRACK_VIDEO],
						       m_check[VIDEO_PROFILER_TRACK_VIDEO],
						       m_release[VIDEO_PROFILER_TRACK_VIDEO], &m_videoTracks);
					if (ret == 0)
						m_trackKinds.Add(trackNumber, VIDEO_PROFILER_TRACK_VIDEO);
				}
			} else {
				ret = AddTrack(trackNumber, m_parse[VIDEO_PROFILER_TRACK_VIDEO],
					       m_check[VIDEO_PROFILER_TRACK_VIDEO],
					       m_release[VIDEO_PROFILER_TRACK_VIDEO], &m_videoTracks);
				if (ret == 0)
					m_trackKinds.Add(trackNumber, VIDEO_PROFILER_TRACK_VIDEO);
			}
		}
	}

	/* then the thumbnails, audio and text */
	for (i = 0; !aborted && i < m_info.trackCount; i++) {
		SceUInt32 trackNumber = i + 1;

		ret = VideoProfilerConvertFflError(SceLibFflMp4_83560726(m_hndl->GetFile(), trackNumber,
									 &handler));
		if (ret != 0) {
			aborted = true;
			break;
		}
		switch (handler.handler_type) {
		case HANDLER_VIDEO:
			if (m_hndl->GetMtdtList(trackNumber) != NULL) {
				SceUInt32 index;
				FflMp4MetadataInfo info;
				FflMp4ZpckInfo zpck;

				ret = VideoProfilerConvertFflError(SceLibFflMp4_D3C6FF96(
					m_hndl->GetFile(), m_hndl->GetMtdtList(trackNumber), &index, &info,
					&zpck));
				if (ret == 0 && zpck.fourcc == ZPCK_TYPE_THUMBNAIL &&
				    m_hndl->m_type != VIDEO_PROFILER_MP4_FFL_MEMORY &&
				    m_hndl->m_type != VIDEO_PROFILER_MP4_FFL_STREAM) {
					ret = AddTrack(trackNumber, m_parse[2],
						       m_check[2],
						       m_release[VIDEO_PROFILER_TRACK_THUMBNAIL],
						       &m_thumbnailTracks);
					if (ret == 0)
						m_trackKinds.Add(trackNumber,
								 VIDEO_PROFILER_TRACK_THUMBNAIL);
				}
				aborted = ret != 0;
			}
			break;
		case HANDLER_SOUND:
			ret = AddTrack(trackNumber, m_parse[VIDEO_PROFILER_TRACK_AUDIO],
				       m_check[VIDEO_PROFILER_TRACK_AUDIO],
				       m_release[VIDEO_PROFILER_TRACK_AUDIO], &m_audioTracks);
			if (ret == 0)
				m_trackKinds.Add(trackNumber, VIDEO_PROFILER_TRACK_AUDIO);
			break;
		case HANDLER_OBJECT_DESCRIPTOR:
			/* MPEG-4 systems streams carry nothing the profiler reports */
			break;
		case HANDLER_GRAPHICS:
			ret = AddTextTrack(trackNumber);
			if (ret == 0)
				m_trackKinds.Add(trackNumber, VIDEO_PROFILER_TRACK_TEXT);
			break;
		}
	}
	if (ret == 0) {
		if (m_hndl->m_type != VIDEO_PROFILER_MP4_FFL_MEMORY &&
		    m_hndl->m_type != VIDEO_PROFILER_MP4_FFL_STREAM)
			CheckSidecar();
		SetupGroup(&m_videoTracks, &m_videoGroup, m_release[VIDEO_PROFILER_TRACK_VIDEO]);
		SetupGroup(&m_audioTracks, &m_audioGroup, m_release[VIDEO_PROFILER_TRACK_AUDIO]);
		MatchAudio(&m_audioTracks, &m_audioGroup);
		ret = SetupGroup(&m_textTracks, &m_textGroup, m_release[VIDEO_PROFILER_TRACK_TEXT]);
	}

	for (i = 0; i < m_info.trackCount;)
		ret = m_hndl->CloseTrack(++i);
	return ret;
}

int VideoProfilerMp4Movie::LoadMovieHeader()
{
	SceUInt32 trackCount;
	Ff4FtypParam ftyp;
	SceUInt64 duration;
	FflMp4MovieHeader header;
	int ret;

	if (m_hndl == NULL)
		return VIDEO_PROFILER_ERROR_NOT_READY;

	trackCount = 0;

	/* without ftyp only a movie in memory plays */
	bool playable = true;

	ret = VideoProfilerConvertFflError(SceLibFflMp4_6E3172D8(m_hndl->GetFile(), &header));
	if (ret == 0) {
		if (SceLibFflMp4_374CFD09(m_hndl->GetFile(), &ftyp) != 0 &&
		    m_hndl->m_type != VIDEO_PROFILER_MP4_FFL_MEMORY &&
		    m_hndl->m_type != VIDEO_PROFILER_MP4_FFL_STREAM)
			playable = false;
		ret = VideoProfilerConvertFflError(SceLibFflMp4_884A6E85(m_hndl->GetFile(),
									 &trackCount));
		if (ret == 0) {
			bool fragmented = (m_hndl->m_boxes & FFLMP4_HAS_MOOF) != 0;

			m_info.timescale = header.timescale;
			m_info.fragmented = fragmented;
			m_fragmented = fragmented;
			m_info.duration = header.duration;
			if (m_info.fragmented &&
			    SceLibFflMp4_98512D91(m_hndl->GetFile(), &duration) == 0)
				m_info.duration = duration;
			m_info.playable = playable;
			m_info.majorBrand = ftyp.majorBrand;
			m_info.trackCount = trackCount;
		}
	}
	return ret;
}

int VideoProfilerMp4Movie::Open()
{
	if (m_opened)
		return 0;

	m_parse[VIDEO_PROFILER_TRACK_VIDEO] = &VideoProfilerMp4Movie::ParseVideoFormat;
	m_parse[VIDEO_PROFILER_TRACK_AUDIO] = &VideoProfilerMp4Movie::ParseAudioFormat;
	m_parse[2] = &VideoProfilerMp4Movie::ParseThumbnail;
	m_release[VIDEO_PROFILER_TRACK_VIDEO] = &VideoProfilerMp4Movie::ReleaseVideoFormat;
	m_release[VIDEO_PROFILER_TRACK_AUDIO] = &VideoProfilerMp4Movie::ReleaseAudioFormat;
	m_release[VIDEO_PROFILER_TRACK_TEXT] = &VideoProfilerMp4Movie::ReleaseText;
	m_release[VIDEO_PROFILER_TRACK_THUMBNAIL] = &VideoProfilerMp4Movie::ReleaseThumbnail;
	m_check[VIDEO_PROFILER_TRACK_VIDEO] = &VideoProfilerPlaybackChecker::CheckVideo;
	m_check[VIDEO_PROFILER_TRACK_AUDIO] = &VideoProfilerPlaybackChecker::CheckAudio;
	m_check[2] = &VideoProfilerPlaybackChecker::CheckText;
	m_checker.Initialize(m_hndl);

	SceInt64 time = 0;
	bool hasVideo = false;
	bool hasAudio = false;
	SceUInt64 longest = 0;
	int ret = LoadMovieHeader();

	if (ret == 0) {
		ret = LoadTracks();
		if (ret == 0) {
			int videoCount = m_videoTracks.GetCount();
			int audioCount = m_audioTracks.GetCount();
			int i;

			for (i = 0; i < videoCount; i++) {
				if (m_videoTracks.GetAt(i)->track->playable) {
					hasVideo = true;
					break;
				}
			}
			for (i = 0; i < audioCount; i++) {
				if (m_audioTracks.GetAt(i)->track->playable) {
					hasAudio = true;
					break;
				}
			}
			if (m_info.playable) {
				if (!hasVideo || !hasAudio)
					m_info.playable = false;
				if ((m_hndl->m_boxes & FFLMP4_HAS_MOOF) == 0 ||
				    (m_hndl->m_boxes & FFLMP4_HAS_MFRA) != 0) {
					/* the main track is the longest playable one */
					for (i = 0; i < videoCount; i++) {
						if (m_videoTracks.GetAt(i)->track->playable) {
							VideoProfilerConvertTimeScale(
								m_videoTracks.GetAt(i)->track->duration,
								m_videoTracks.GetAt(i)->track->timescale,
								m_info.timescale, &time);
							videoCount = m_videoTracks.GetCount();
							if ((SceUInt64)time > longest) {
								longest = time;
								m_mainTrack =
									m_videoTracks.GetAt(i)->track->index;
							}
						}
					}
					audioCount = m_audioTracks.GetCount();
					for (i = 0; i < audioCount; i++) {
						if (m_audioTracks.GetAt(i)->track->playable) {
							VideoProfilerConvertTimeScale(
								m_audioTracks.GetAt(i)->track->duration,
								m_audioTracks.GetAt(i)->track->timescale,
								m_info.timescale, &time);
							audioCount = m_audioTracks.GetCount();
							if ((SceUInt64)time > longest) {
								longest = time;
								m_mainTrack =
									m_audioTracks.GetAt(i)->track->index;
							}
						}
					}
					if (longest != 0)
						m_info.duration = longest;
				} else {
					m_info.playable = false;
				}
			}
			if (m_mainTrack == 0 || (ret = m_hndl->OpenTrack(m_mainTrack)) == 0)
				m_opened = true;
		}
	}
	return ret;
}

int VideoProfilerMp4Movie::LoadVideoProfile(VideoProfilerTrackFormat *format)
{
	VideoProfilerTrack *track = format->track;
	Ff4ProfVideoParam param;
	bool found = false;
	bool done = false;
	SceUInt32 i = 1;
	int ret;

	do {
		ret = VideoProfilerConvertFflError(SceLibFflMp4_07401E96(m_hndl->GetFile(), i, &param));
		if (ret != 0)
			done = true;
		if (param.trackIndex == track->index) {
			found = true;
			done = true;
		}
		i++;
	} while (!done);
	if (found) {
		if (track->codecType == VIDEO_PROFILER_CODEC_MPEG4) {
			VideoProfilerMpeg4Info *mpeg4 = format->mpeg4;

			mpeg4->profileValues[0] = param.fpsInt;
			mpeg4->profileValues[1] = param.fpsFrac;
			mpeg4->profileValues[2] = param.fpsInt2;
			mpeg4->profileValues[3] = param.fpsFrac2;
			mpeg4->profileValues[4] = param.aspectWidth;
			mpeg4->profileValues[5] = param.aspectHeight;
		} else if (track->codecType == VIDEO_PROFILER_CODEC_AVC) {
			VideoProfilerAvcInfo *avc = format->avc;

			avc->averageBitrate = param.avgBitrateKbps * 1000;
			avc->maxBitrate = param.maxBitrateKbps * 1000;
			avc->profileValues[0] = param.fpsInt;
			avc->profileValues[1] = param.fpsFrac;
			avc->profileValues[2] = param.fpsInt2;
			avc->profileValues[3] = param.fpsFrac2;
			avc->profileValues[4] = param.aspectWidth;
			avc->profileValues[5] = param.aspectHeight;
		}
	}
	return ret;
}

int VideoProfilerMp4Movie::ParseAvc(const FflMp4VisualEntryInfo *entry, FflMp4SampleDescList *list,
				    VideoProfilerAvcInfo *info)
{
	SceUInt32 spsSize;
	SceUInt32 ppsSize;
	SceUInt32 seiSize;
	FflMp4AvcConfigInfo config;
	VideoProfilerAvcFramePacking framePacking;
	VideoProfilerAvcSps sps;
	VideoProfilerAvcPps pps;
	SceUInt8 *ppsData = NULL;
	SceUInt8 *seiData = NULL;
	int ret;

	ret = VideoProfilerConvertFflError(SceLibFflMp4_E555CACB(m_hndl->GetFile(), list, 1, 1,
								 &spsSize));
	if (ret != 0)
		return ret;

	SceUInt8 *spsData = (SceUInt8 *)ScePafStdc_3CF19248(spsSize, VideoProfilerGetHeap());

	ret = VideoProfilerConvertFflError(SceLibFflMp4_098F049C(m_hndl->GetFile(), list, 1, 1,
								 spsSize, spsData));
	if (ret == 0) {
		ret = VideoProfilerConvertFflError(SceLibFflMp4_2DB26DE3(m_hndl->GetFile(), list, 1, 1,
									 &ppsSize));
		if (ret == 0) {
			ppsData = (SceUInt8 *)ScePafStdc_3CF19248(ppsSize, VideoProfilerGetHeap());
			ret = VideoProfilerConvertFflError(SceLibFflMp4_46FBC6C6(m_hndl->GetFile(),
										 list, 1, 1, ppsSize,
										 ppsData));
			if (ret == 0) {
				if (VideoProfilerAvcParsePps(ppsData, ppsSize, &pps) < 0) {
					ret = VIDEO_PROFILER_ERROR_TOO_LARGE;
				} else if (VideoProfilerAvcParseSps(spsData, spsSize, &sps) < 0) {
					ret = VIDEO_PROFILER_ERROR_TOO_LARGE;
				} else {
					ret = VideoProfilerConvertFflError(SceLibFflMp4_1981C193(
						m_hndl->GetFile(), list, 1, &config));
					if (ret == 0) {
						info->width = entry->width;
						info->height = entry->height;
						switch (config.profile_indication) {
						case AVC_PROFILE_IDC_BASELINE:
							info->profile = VIDEO_PROFILER_AVC_PROFILE_BASELINE;
							break;
						case AVC_PROFILE_IDC_MAIN:
							info->profile = VIDEO_PROFILER_AVC_PROFILE_MAIN;
							break;
						case AVC_PROFILE_IDC_HIGH:
							info->profile = VIDEO_PROFILER_AVC_PROFILE_HIGH;
							break;
						default:
							info->profile = VIDEO_PROFILER_AVC_PROFILE_OTHER;
							break;
						}
						info->constraintSet2 = sps.constraintSet2;
						info->entropyCodingMode = pps.entropyCodingMode;
						info->levelMajor = config.level_indication / 10;
						info->levelMinor = config.level_indication % 10;
						info->profileIdc = sps.profileIdc;
						info->levelIdc = sps.levelIdc;
						info->profileCompatibility = config.profile_compatibility;
						info->constraintSet0 = sps.constraintSet0;
						info->constraintSet1 = sps.constraintSet1;
						info->widthInMbs = sps.picWidthInMbsMinus1 + 1;
						info->heightInMapUnits = sps.picHeightInMapUnitsMinus1 + 1;
						info->protectedContent = IsProtected();
						info->hasFramePacking = false;
						info->framePackingType = -1;
						ret = VideoProfilerConvertFflError(SceLibFflMp4_775F315D(
							m_hndl->GetFile(), list, 1, &seiSize));
						if (ret != 0) {
							if (ret == VIDEO_PROFILER_ERROR_NOT_AVAILABLE)
								ret = 0;
						} else {
							info->hasFramePacking = true;
							seiData = (SceUInt8 *)ScePafStdc_3CF19248(seiSize, VideoProfilerGetHeap());
							ret = VideoProfilerConvertFflError(SceLibFflMp4_871C4DC4(
								m_hndl->GetFile(), list, 1, seiSize, seiData));
							if (ret != 0) {
								ret = VIDEO_PROFILER_ERROR_TOO_LARGE;
							} else if (VideoProfilerAvcParseFramePacking(
									   seiData, seiSize,
									   &framePacking) < 0) {
								ret = VIDEO_PROFILER_ERROR_TOO_LARGE;
							} else if (framePacking.type >= FRAME_PACKING_SIDE_BY_SIDE &&
								   framePacking.type <= FRAME_PACKING_TEMPORAL) {
								info->framePackingType = framePacking.type;
							}
						}
					}
				}
			}
		}
	}
	if (spsData != NULL)
		delete[] spsData;
	if (ppsData != NULL)
		delete[] ppsData;
	if (seiData != NULL)
		delete[] seiData;
	return ret;
}

int VideoProfilerMp4Movie::ParseMpeg4(const FflMp4VisualEntryInfo *entry,
				      FflMp4SampleDescList *list, VideoProfilerMpeg4Info *info)
{
	VideoProfilerMpeg4Vol vol;
	FflMp4DecoderConfigInfo config;
	int ret;

	if (info == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	if (m_hndl == NULL)
		return VIDEO_PROFILER_ERROR_NOT_READY;

	ret = VideoProfilerConvertFflError(SceLibFflMp4_0881EF5C(m_hndl->GetFile(), list, 1,
								 &config));
	if (ret == 0) {
		info->width = entry->width;
		info->height = entry->height;
		info->averageBitrate = config.avg_bitrate;
		info->maxBitrate = config.max_bitrate;
		info->configSize = config.dsi_size;
		info->config = (SceUInt8 *)ScePafStdc_3CF19248(config.dsi_size, VideoProfilerGetHeap());
		if (info->config == NULL) {
			ret = VIDEO_PROFILER_ERROR_NO_MEMORY;
		} else {
			ret = VideoProfilerConvertFflError(SceLibFflMp4_B7C8338D(
				m_hndl->GetFile(), list, 1, config.dsi_size, info->config));
			if (ret == 0) {
				VideoProfilerMpeg4ParseVol(info->config, config.dsi_size, &vol);

				SceUInt8 indication = vol.profileAndLevelIndication;

				if (indication != 0 && indication <= 6) {
					info->levelMinor = 0;
					info->profile = MPEG4_PROFILE_SIMPLE;
					info->level = indication & 0xF;
				} else if (indication == 8) {
					info->levelMinor = 0;
					info->level = 0;
					info->profile = MPEG4_PROFILE_SIMPLE;
				} else if (indication >= 0xF0 && indication <= 0xF5) {
					info->profile = MPEG4_PROFILE_ADVANCED_SIMPLE;
					info->level = indication & 0xF;
					info->levelMinor = 0;
				} else if (indication == 0xF7) {
					/* level 3b */
					info->profile = MPEG4_PROFILE_ADVANCED_SIMPLE;
					info->level = 3;
					info->levelMinor = 11;
				} else if (indication >= 0xB1 && indication <= 0xB4) {
					info->profile = MPEG4_PROFILE_ADVANCED_CODING_EFFICIENCY;
					info->level = indication & 0xF;
				} else {
					info->profile = MPEG4_PROFILE_OTHER;
					info->levelMinor = 0;
					info->level = 0;
				}
				return ret;
			}
		}
	}
	if (info->config != NULL) {
		delete[] info->config;
		info->config = NULL;
	}
	return ret;
}

int VideoProfilerMp4Movie::ParseVideoFormat(SceUInt32 trackNumber, VideoProfilerTrackFormat *format)
{
	FflMp4VisualEntryInfo entry;
	int ret;

	if (format == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;

	VideoProfilerTrack *track = format->track;

	if (track == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	if (m_hndl == NULL)
		return VIDEO_PROFILER_ERROR_NOT_READY;

	ret = VideoProfilerConvertFflError(SceLibFflMp4_C511A702(
		m_hndl->GetFile(), m_hndl->GetSampleDescList(trackNumber), 1, &entry));
	if (ret == 0) {
		VideoProfilerMpeg4Info *mpeg4;
		VideoProfilerAvcInfo *avc;

		format->avc = NULL;
		switch (entry.kind) {
		case FFLMP4_ENTRY_VISUAL:
			track->codecType = VIDEO_PROFILER_CODEC_MPEG4;
			mpeg4 = new (VideoProfilerGetHeap()) VideoProfilerMpeg4Info;
			if (mpeg4 == NULL) {
				ret = VIDEO_PROFILER_ERROR_NO_MEMORY;
			} else {
				sce_paf_memset(mpeg4, 0, sizeof(*mpeg4));
				ret = ParseMpeg4(&entry, m_hndl->GetSampleDescList(trackNumber), mpeg4);
				if (ret == 0) {
					format->mpeg4 = mpeg4;
					break;
				}
			}
			if (mpeg4 != NULL) {
				if (mpeg4->config != NULL) {
					delete[] mpeg4->config;
					mpeg4->config = NULL;
				}
				delete mpeg4;
			}
			return ret;
		case FFLMP4_ENTRY_AVC:
			track->codecType = VIDEO_PROFILER_CODEC_AVC;
			avc = new (VideoProfilerGetHeap()) VideoProfilerAvcInfo;
			if (avc == NULL) {
				ret = VIDEO_PROFILER_ERROR_NO_MEMORY;
			} else {
				sce_paf_memset(avc, 0, sizeof(*avc));
				ret = ParseAvc(&entry, m_hndl->GetSampleDescList(trackNumber), avc);
				if (ret == 0) {
					format->avc = avc;
					break;
				}
			}
			if (avc != NULL)
				delete avc;
			return ret;
		default:
			track->codecType = VIDEO_PROFILER_CODEC_UNKNOWN;
			break;
		}
		if (IsBrandCompatible(m_info.majorBrand))
			LoadVideoProfile(format);
	}
	return ret;
}

int VideoProfilerMp4Movie::LoadAudioProfile(VideoProfilerTrackFormat *format)
{
	VideoProfilerTrack *track = format->track;
	VideoProfilerAacInfo *aac = format->aac;
	Ff4ProfAudioParam param;

	if (track->codecType != VIDEO_PROFILER_CODEC_AAC)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;

	bool done = false;
	SceUInt32 i = 1;
	bool found = false;

	do {
		if (VideoProfilerConvertFflError(SceLibFflMp4_945C6E81(m_hndl->GetFile(), i, &param)) != 0)
			done = true;
		if (param.trackIndex == track->index) {
			found = true;
			done = true;
		}
		i++;
	} while (!done);
	if (found)
		aac->profileFlag = (param.reserved & AUDIO_PROFILE_FLAG) != 0;
	return 0;
}

int VideoProfilerMp4Movie::ParseAac(const FflMp4AudioEntryInfo *entry, FflMp4SampleDescList *list,
				    VideoProfilerAacInfo *info)
{
	const SceUInt32 sampleRates[] = {
		96000, 88200, 64000, 48000, 44100, 32000, 24000,
		22050, 16000, 12000, 11025, 8000, 7350
	};
	FflMp4DecoderConfigInfo config;
	VideoProfilerAacConfig aac;
	int ret;

	ret = VideoProfilerConvertFflError(SceLibFflMp4_0881EF5C(m_hndl->GetFile(), list, 1,
								 &config));
	if (ret == 0) {
		info->maxBitrate = config.max_bitrate;
		info->averageBitrate = config.avg_bitrate;
		info->sampleRate = entry->sample_rate_int;
		info->channelCount = entry->channel_count;
		info->configSize = config.dsi_size;
		info->config = (SceUInt8 *)ScePafStdc_3CF19248(config.dsi_size, VideoProfilerGetHeap());
		if (info->config == NULL) {
			ret = VIDEO_PROFILER_ERROR_NO_MEMORY;
		} else {
			ret = VideoProfilerConvertFflError(SceLibFflMp4_B7C8338D(
				m_hndl->GetFile(), list, 1, config.dsi_size, info->config));
			if (ret == 0) {
				sce_paf_memset(&aac, 0, sizeof(aac));
				if (VideoProfilerAacParseConfig(info->config, config.dsi_size, &aac) == 0) {
					info->audioObjectType = aac.audioObjectType;
					if (aac.audioObjectType == AAC_OBJECT_TYPE_LC) {
						if (aac.samplingFrequencyIndex == AAC_SAMPLING_INDEX_EXPLICIT)
							info->sampleRate = aac.samplingFrequency;
						else if (aac.samplingFrequencyIndex <
							 sizeof(sampleRates) / sizeof(sampleRates[0]))
							info->sampleRate =
								sampleRates[aac.samplingFrequencyIndex];
						if (aac.sbrPresent) {
							info->extensionSamplingFrequencyIndex =
								aac.extensionSamplingFrequencyIndex;
							info->sbrPresent = true;
							if (aac.extensionSamplingFrequencyIndex ==
							    AAC_SAMPLING_INDEX_EXPLICIT)
								info->extensionSamplingFrequency =
									aac.extensionSamplingFrequency;
						}
						if (aac.channelConfiguration != 0) {
							if (aac.channelConfiguration == AAC_CHANNEL_CONFIG_7_1)
								info->channelCount = 8;
							else
								info->channelCount = aac.channelConfiguration;
						} else {
							info->channelCount = aac.channelCount;
						}
					}
				}
			}
		}
	}
	if (info->config != NULL) {
		delete[] info->config;
		info->config = NULL;
	}
	return ret;
}

int VideoProfilerMp4Movie::ParseAudioFormat(SceUInt32 trackNumber, VideoProfilerTrackFormat *format)
{
	FflMp4AudioEntryInfo entry;
	int ret;

	if (format == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;

	VideoProfilerTrack *track = format->track;

	if (track == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	if (m_hndl == NULL)
		return VIDEO_PROFILER_ERROR_NOT_READY;

	ret = VideoProfilerConvertFflError(SceLibFflMp4_B5D78F05(
		m_hndl->GetFile(), m_hndl->GetSampleDescList(trackNumber), 1, &entry));
	if (ret == 0) {
		VideoProfilerAacInfo *aac;

		format->aac = NULL;
		if (entry.kind == FFLMP4_ENTRY_AUDIO) {
			track->codecType = VIDEO_PROFILER_CODEC_AAC;
			aac = new (VideoProfilerGetHeap()) VideoProfilerAacInfo;
			if (aac == NULL) {
				ret = VIDEO_PROFILER_ERROR_NO_MEMORY;
			} else {
				sce_paf_memset(aac, 0, sizeof(*aac));
				ret = ParseAac(&entry, m_hndl->GetSampleDescList(trackNumber), aac);
				if (ret == 0)
					format->aac = aac;
			}
		} else {
			track->codecType = VIDEO_PROFILER_CODEC_UNKNOWN;
		}
		if (ret == 0) {
			if (IsBrandCompatible(m_info.majorBrand))
				LoadAudioProfile(format);
		} else if (aac != NULL) {
			if (aac->config != NULL) {
				delete[] aac->config;
				aac->config = NULL;
			}
			delete aac;
		}
	}
	return ret;
}

int VideoProfilerMp4Movie::ParseThumbnail(SceUInt32 trackNumber, VideoProfilerTrackFormat *format)
{
	FflMp4SampleInfo sample;
	FflMp4VisualEntryInfo entry;
	int ret;

	if (format == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;

	VideoProfilerTrack *track = format->track;

	if (track == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	if (m_hndl == NULL)
		return VIDEO_PROFILER_ERROR_NOT_READY;

	ret = VideoProfilerConvertFflError(SceLibFflMp4_C511A702(
		m_hndl->GetFile(), m_hndl->GetSampleDescList(trackNumber), 1, &entry));
	if (ret != 0)
		return ret;
	ret = VideoProfilerConvertFflError(SceLibFflMp4_3D8699A0(m_hndl->GetFile(), trackNumber, 1,
								 0, &sample));
	if (ret != 0)
		return ret;
	track->codecType = VIDEO_PROFILER_CODEC_JPEG;

	VideoProfilerThumbnailInfo *thumbnail =
		new (VideoProfilerGetHeap()) VideoProfilerThumbnailInfo;

	thumbnail->size = sample.size;
	thumbnail->width = entry.width;
	thumbnail->height = entry.height;
	if (m_hndl != NULL)
		sce_paf_strncpy(thumbnail->path, m_hndl->m_path, sce_paf_strlen(m_hndl->m_path));
	thumbnail->offset = sample.offset;
	format->thumbnail = thumbnail;
	return 0;
}

int VideoProfilerMp4Movie::ReleaseVideoFormat(VideoProfilerTrackFormat *format)
{
	if (format == NULL || format->track == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	if (m_hndl == NULL)
		return VIDEO_PROFILER_ERROR_NOT_READY;

	int codecType = format->track->codecType;

	if (codecType == VIDEO_PROFILER_CODEC_MPEG4) {
		VideoProfilerMpeg4Info *mpeg4 = format->mpeg4;

		if (mpeg4 != NULL) {
			if (mpeg4->config != NULL) {
				delete[] mpeg4->config;
				mpeg4->config = NULL;
			}
			delete mpeg4;
		}
	}
	if (codecType == VIDEO_PROFILER_CODEC_AVC) {
		VideoProfilerAvcInfo *avc = format->avc;

		if (avc != NULL)
			delete avc;
	}
	return 0;
}

int VideoProfilerMp4Movie::ReleaseAudioFormat(VideoProfilerTrackFormat *format)
{
	if (format == NULL || format->track == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	if (m_hndl == NULL)
		return VIDEO_PROFILER_ERROR_NOT_READY;
	if (format->track->codecType == VIDEO_PROFILER_CODEC_AAC) {
		VideoProfilerAacInfo *aac = format->aac;

		if (aac != NULL) {
			if (aac->config != NULL) {
				delete[] aac->config;
				aac->config = NULL;
			}
			delete aac;
		}
	}
	return 0;
}

int VideoProfilerMp4Movie::ReleaseThumbnail(VideoProfilerTrackFormat *format)
{
	if (format == NULL || format->track == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	if (m_hndl == NULL)
		return VIDEO_PROFILER_ERROR_NOT_READY;
	if (format->thumbnail != NULL) {
		delete format->thumbnail;
		format->thumbnail = NULL;
	}
	return 0;
}
