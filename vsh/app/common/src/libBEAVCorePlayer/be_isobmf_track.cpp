/*
 * A track of an MP4 file: its boxes, its codec and its sample cursor.
 */
#include "be_isobmf_track.h"
#include "be_os.h"
#include "be_param.h"

BeIsobmfTrack::BeIsobmfTrack()
{
	m_decoder = 0;
	m_index = -1;
	m_type = -1;
	m_cursor.sample = 0;
	m_cursor.timeEntry = 0;
	m_cursor.timeEntrySample = 0;
	m_cursor.offsetEntry = 0;
	m_cursor.offsetEntrySample = 0;
	m_cursor.chunkEntry = 0;
	m_cursor.syncEntry = 0;
	m_cursor.chunkSample = 0;
	m_cursor.chunk = 1;
	m_cursor.offset = 0;
	m_cursor.size = 0;
	m_cursor.decodeTime = 0;
	m_cursor.compositionTime = 0;
	m_cursor.sync = false;
	m_timescale = 0;
	m_duration = 0;
	m_maxSampleSize = 0;
	m_sampleEntryIndex = 0;
	m_trackHeader = 0;
	m_mediaHeader = 0;
	m_sampleDescription = 0;
	m_timeToSample = 0;
	m_compositionOffset = 0;
	m_syncSample = 0;
	m_sampleSize = 0;
	m_sampleToChunk = 0;
	m_chunkOffset = 0;
	m_sampleEntry = 0;
	m_decoderConfig = 0;
}

void BeIsobmfTrack::Reset()
{
	m_decoder = 0;
	m_index = -1;
	m_type = -1;
	m_cursor.sample = 0;
	m_cursor.timeEntry = 0;
	m_cursor.timeEntrySample = 0;
	m_cursor.offsetEntry = 0;
	m_cursor.offsetEntrySample = 0;
	m_cursor.chunkEntry = 0;
	m_cursor.syncEntry = 0;
	m_cursor.chunkSample = 0;
	m_cursor.chunk = 1;
	m_cursor.offset = 0;
	m_cursor.size = 0;
	m_cursor.decodeTime = 0;
	m_cursor.compositionTime = 0;
	m_cursor.sync = false;
	m_timescale = 0;
	m_duration = 0;
	m_maxSampleSize = 0;
	m_sampleEntryIndex = 0;
	m_sampleEntry = 0;
	m_decoderConfig = 0;
	m_sampleToChunk = 0;
	m_chunkOffset = 0;
	m_syncSample = 0;
	m_sampleSize = 0;
	m_timeToSample = 0;
	m_compositionOffset = 0;
	m_mediaHeader = 0;
	m_sampleDescription = 0;
	m_trackHeader = 0;
}

BeIsobmfTrack::~BeIsobmfTrack()
{
	Reset();
}

/* The objectTypeIndication of the decoder configuration in an esds box's ES descriptor. */
static __attribute__((noinline)) int getObjectTypeIndication(IsoBox *esds)
{
	const uint8_t *descriptor;
	uint32_t length;
	uint32_t count;
	uint32_t offset;
	uint8_t flags;

	if (esds == 0 || SceBeisobmf_18B99048(esds) != BE_ISOBMF_BOX_ESDS)
		return 0;
	if (SceBeisobmf_B0208E0C(esds, "ES_Descriptor") == 0)
		return 0;
	length = SceBeisobmf_1047C50A(esds, "ES_Descriptor");
	descriptor = (const uint8_t *)SceBeisobmf_B0208E0C(esds, "ES_Descriptor");
	if (descriptor[0] != BE_ISOBMF_ES_DESCRIPTOR_TAG)
		return 0;
	if (beIsobmfReadDescriptorSize(descriptor + 1, length - 1, &count) == 0)
		return 0;
	flags = descriptor[count + 3];
	offset = count + 4;
	if (flags & BE_ISOBMF_ES_STREAM_DEPENDENCE)
		offset = count + 6;
	if (flags & BE_ISOBMF_ES_URL)
		offset += descriptor[offset] + 1;
	if (flags & BE_ISOBMF_ES_OCR_STREAM)
		offset += 2;
	if (descriptor[offset] != BE_ISOBMF_DECODER_CONFIG_TAG)
		return 0;
	offset++;
	if (beIsobmfReadDescriptorSize(descriptor + offset, length - offset, &count) == 0)
		return 0;
	return descriptor[offset + count];
}

/* Whether a handler type is the four characters a, b, c, d. */
static inline bool isHandlerType(const char *type, char a, char b, char c, char d)
{
	return type[0] == a && type[1] == b && type[2] == c && type[3] == d;
}

bool BeIsobmfTrack::Init(BeIsobmfDecoder *decoder, int index)
{
	char command[BE_ISOBMF_COMMAND_SIZE];
	IsoBox *box;
	IsoBox *entry;
	const char *handlerType;
	BeIsobmfSampleSizes sizes;
	SceUInt32 maxSize;
	SceUInt32 size;
	SceUInt32 sample;

	if (decoder == 0 || index < 0)
		return false;
	Reset();
	m_index = index;
	m_decoder = decoder;

	g_beClibSnprintf(command, sizeof(command), "GetBox path /moov/trak:%d/tkhd", index);
	if (m_decoder->Query(command) != 1) {
		Reset();
		return false;
	}
	m_trackHeader = m_decoder->GetQueryResult();

	g_beClibSnprintf(command, sizeof(command), "GetBox path /moov/trak:%d/mdia/mdhd", m_index);
	if (m_decoder->Query(command) != 1) {
		Reset();
		return false;
	}
	m_mediaHeader = m_decoder->GetQueryResult();
	m_timescale = *(SceUInt32 *)SceBeisobmf_B0208E0C(m_mediaHeader, "timescale");
	if (SceBeisobmf_9722FE78(m_mediaHeader, "duration") == BE_ISOBMF_FIELD_UINT32)
		m_duration = *(SceUInt32 *)SceBeisobmf_B0208E0C(m_mediaHeader, "duration");
	else
		m_duration = *(SceUInt64 *)SceBeisobmf_B0208E0C(m_mediaHeader, "duration");

	g_beClibSnprintf(command, sizeof(command), "GetBox path /moov/trak:%d/mdia/hdlr", m_index);
	if (m_decoder->Query(command) != 1) {
		Reset();
		return false;
	}
	box = m_decoder->GetQueryResult();
	if (SceBeisobmf_B0208E0C(box, "handler_type") == 0) {
		Reset();
		return false;
	}
	handlerType = (const char *)SceBeisobmf_B0208E0C(box, "handler_type");
	if (isHandlerType(handlerType, 'v', 'i', 'd', 'e'))
		m_type = BE_ISOBMF_TRACK_VIDEO;
	else if (isHandlerType(handlerType, 's', 'o', 'u', 'n'))
		m_type = BE_ISOBMF_TRACK_AUDIO;
	else if (isHandlerType(handlerType, 's', 'b', 't', 'l') || isHandlerType(handlerType, 't', 'e', 'x', 't'))
		m_type = BE_ISOBMF_TRACK_TEXT;

	g_beClibSnprintf(command, sizeof(command), "GetBox path /moov/trak:%d/mdia/minf/stbl/stsd", m_index);
	if (m_decoder->Query(command) != 1) {
		Reset();
		return false;
	}
	m_sampleDescription = m_decoder->GetQueryResult();
	if (m_type == BE_ISOBMF_TRACK_VIDEO || m_type == BE_ISOBMF_TRACK_AUDIO || m_type == BE_ISOBMF_TRACK_TEXT) {
		if (SceBeisobmf_B0208E0C(m_sampleDescription, "entry_count") == 0) {
			Reset();
			return false;
		}
		/* the media must be in this file */
		g_beClibSnprintf(command, sizeof(command), "GetBox path /moov/trak:%d/mdia/minf/dinf/dref", m_index);
		if (m_decoder->Query(command) == 0) {
			Reset();
			return false;
		}
		box = m_decoder->GetQueryResult();
		if (SceBeisobmf_B0208E0C(box, "entry_count") == 0) {
			Reset();
			return false;
		}
		if (*(SceUInt32 *)SceBeisobmf_B0208E0C(box, "entry_count") != 1) {
			Reset();
			return false;
		}
		entry = SceBeisobmf_35EFA733(box);
		if (entry == 0 || (SceBeisobmf_18B99048(entry) != BE_ISOBMF_BOX_URL
		    && SceBeisobmf_18B99048(entry) != BE_ISOBMF_BOX_URN)) {
			Reset();
			return false;
		}
		if (SceBeisobmf_F9EA95DA(entry) != BE_ISOBMF_DATA_SELF_CONTAINED) {
			Reset();
			return false;
		}

		g_beClibSnprintf(command, sizeof(command), "GetBox path /moov/trak:%d/mdia/minf/stbl/stsd/avc1",
			m_index);
		if (m_decoder->Query(command) == 1) {
			m_sampleEntry = m_decoder->GetQueryResult();
			g_beClibSnprintf(command, sizeof(command),
				"GetBox path /moov/trak:%d/mdia/minf/stbl/stsd/avc1/avcC", m_index);
			if (m_decoder->Query(command) != 1) {
				Reset();
				return false;
			}
			m_type = BE_ISOBMF_TRACK_AVC;
			m_decoderConfig = m_decoder->GetQueryResult();
			m_sampleEntryIndex = 0;
		}
		g_beClibSnprintf(command, sizeof(command), "GetBox path /moov/trak:%d/mdia/minf/stbl/stsd/mp4a",
			m_index);
		if (m_decoder->Query(command) == 1) {
			m_sampleEntry = m_decoder->GetQueryResult();
			g_beClibSnprintf(command, sizeof(command),
				"GetBox path /moov/trak:%d/mdia/minf/stbl/stsd/mp4a/esds", m_index);
			if (m_decoder->Query(command) != 1) {
				Reset();
				return false;
			}
			m_decoderConfig = m_decoder->GetQueryResult();
			switch (getObjectTypeIndication(m_decoderConfig)) {
			case BE_ISOBMF_OTI_MPEG4_AUDIO:
				m_type = BE_ISOBMF_TRACK_AAC;
				break;
			case BE_ISOBMF_OTI_MPEG2_AAC_MAIN:
			case BE_ISOBMF_OTI_MPEG2_AAC_LC:
			case BE_ISOBMF_OTI_MPEG2_AAC_SSR:
				m_type = BE_ISOBMF_TRACK_AAC;
				break;
			case BE_ISOBMF_OTI_MPEG2_AUDIO:
				m_type = BE_ISOBMF_TRACK_MPEG2_AUDIO;
				break;
			case BE_ISOBMF_OTI_MPEG1_AUDIO:
				m_type = BE_ISOBMF_TRACK_MPEG1_AUDIO;
				break;
			}
		}
		g_beClibSnprintf(command, sizeof(command), "GetBox path /moov/trak:%d/mdia/minf/stbl/stsd/ac-3",
			m_index);
		if (m_decoder->Query(command) == 1) {
			m_sampleEntry = m_decoder->GetQueryResult();
			m_decoderConfig = 0;
			m_type = BE_ISOBMF_TRACK_AC3;
		}
		g_beClibSnprintf(command, sizeof(command), "GetBox path /moov/trak:%d/mdia/minf/stbl/stsd/ec-3",
			m_index);
		if (m_decoder->Query(command) == 1) {
			m_sampleEntry = m_decoder->GetQueryResult();
			m_decoderConfig = 0;
			m_type = BE_ISOBMF_TRACK_EAC3;
		}
	}

	g_beClibSnprintf(command, sizeof(command), "GetBox path /moov/trak:%d/mdia/minf/stbl/stts", m_index);
	if (m_decoder->Query(command) != 1) {
		Reset();
		return false;
	}
	m_timeToSample = m_decoder->GetQueryResult();
	g_beClibSnprintf(command, sizeof(command), "GetBox path /moov/trak:%d/mdia/minf/stbl/ctts", m_index);
	if (m_decoder->Query(command) == 1)
		m_compositionOffset = m_decoder->GetQueryResult();
	g_beClibSnprintf(command, sizeof(command), "GetBox path /moov/trak:%d/mdia/minf/stbl/stsc", m_index);
	if (m_decoder->Query(command) != 1) {
		Reset();
		return false;
	}
	m_sampleToChunk = m_decoder->GetQueryResult();
	g_beClibSnprintf(command, sizeof(command), "GetBox path /moov/trak:%d/mdia/minf/stbl/stsz", m_index);
	if (m_decoder->Query(command) == 1) {
		m_sampleSize = m_decoder->GetQueryResult();
	} else {
		g_beClibSnprintf(command, sizeof(command), "GetBox path /moov/trak:%d/mdia/minf/stbl/stz2",
			m_index);
		if (m_decoder->Query(command) != 1) {
			Reset();
			return false;
		}
		m_sampleSize = m_decoder->GetQueryResult();
	}

	beIsobmfGetSampleSizes(m_sampleSize, &sizes);
	m_maxSampleSize = sizes.constantSize;
	maxSize = sizes.constantSize;
	if (sizes.constantSize == 0) {
		for (sample = 0; sample < sizes.count; sample++) {
			size = beIsobmfGetSampleSize(&sizes, sample);
			if (maxSize < size) {
				m_maxSampleSize = beIsobmfGetSampleSize(&sizes, sample);
				maxSize = m_maxSampleSize;
			}
		}
	}

	g_beClibSnprintf(command, sizeof(command), "GetBox path /moov/trak:%d/mdia/minf/stbl/stco", m_index);
	if (m_decoder->Query(command) == 1) {
		m_chunkOffset = m_decoder->GetQueryResult();
	} else {
		g_beClibSnprintf(command, sizeof(command), "GetBox path /moov/trak:%d/mdia/minf/stbl/co64",
			m_index);
		if (m_decoder->Query(command) != 1) {
			Reset();
			return false;
		}
		m_chunkOffset = m_decoder->GetQueryResult();
	}
	g_beClibSnprintf(command, sizeof(command), "GetBox path /moov/trak:%d/mdia/minf/stbl/stss", m_index);
	if (m_decoder->Query(command) == 1)
		m_syncSample = m_decoder->GetQueryResult();
	return true;
}

int BeIsobmfTrack::GetTrackId()
{
	if (m_trackHeader != 0 && SceBeisobmf_B0208E0C(m_trackHeader, "track_ID") != 0)
		return *(SceUInt32 *)SceBeisobmf_B0208E0C(m_trackHeader, "track_ID");
	return 0;
}

bool BeIsobmfTrack::GetTrackSize(float *width, float *height)
{
	SceUInt32 fixedWidth;
	SceUInt32 fixedHeight;

	if (m_trackHeader == 0 || SceBeisobmf_B0208E0C(m_trackHeader, "width") == 0
	    || SceBeisobmf_B0208E0C(m_trackHeader, "height") == 0)
		return false;
	/* 16.16 fixed point */
	fixedWidth = *(SceUInt32 *)SceBeisobmf_B0208E0C(m_trackHeader, "width");
	fixedHeight = *(SceUInt32 *)SceBeisobmf_B0208E0C(m_trackHeader, "height");
	*width = (float)fixedWidth * (1.0f / 65536.0f);
	*height = (float)fixedHeight * (1.0f / 65536.0f);
	return true;
}

float BeIsobmfTrack::GetVolume()
{
	/* 8.8 fixed point */
	if (m_trackHeader != 0 && SceBeisobmf_B0208E0C(m_trackHeader, "volume") != 0)
		return (float)*(uint16_t *)SceBeisobmf_B0208E0C(m_trackHeader, "volume") * (1.0f / 256.0f);
	return 0.0f;
}

bool BeIsobmfTrack::GetLanguage(char *language)
{
	uint16_t code;

	g_beClibMemset(language, 0, BE_ISOBMF_LANGUAGE_SIZE);
	if (m_mediaHeader == 0 || SceBeisobmf_B0208E0C(m_mediaHeader, "pad_language") == 0)
		return false;
	/* ISO 639-2/T: three letters of five bits each, less 0x60 */
	code = *(uint16_t *)SceBeisobmf_B0208E0C(m_mediaHeader, "pad_language");
	language[2] = (code & 0x1f) + 0x60;
	language[1] = ((code >> 5) & 0x1f) + 0x60;
	language[0] = ((code >> 10) & 0x1f) + 0x60;
	return true;
}

bool BeIsobmfTrack::GetCleanAperture(BeIsobmfCleanAperture *aperture)
{
	IsoBox *box;

	if (m_sampleEntry == 0 || !beIsobmfIsVideoTrack(m_type))
		return false;
	box = beIsobmfFindChild(m_sampleEntry, BE_ISOBMF_BOX_CLAP);
	if (box == 0 || SceBeisobmf_18B99048(box) != BE_ISOBMF_BOX_CLAP
	    || SceBeisobmf_B0208E0C(box, "cleanApertureWidthN") == 0
	    || SceBeisobmf_B0208E0C(box, "cleanApertureWidthD") == 0
	    || SceBeisobmf_B0208E0C(box, "cleanApertureHeightN") == 0
	    || SceBeisobmf_B0208E0C(box, "cleanApertureHeightD") == 0
	    || SceBeisobmf_B0208E0C(box, "horizOffN") == 0
	    || SceBeisobmf_B0208E0C(box, "horizOffD") == 0
	    || SceBeisobmf_B0208E0C(box, "vertOffN") == 0
	    || SceBeisobmf_B0208E0C(box, "vertOffD") == 0)
		return false;
	aperture->widthN = *(SceUInt32 *)SceBeisobmf_B0208E0C(box, "cleanApertureWidthN");
	aperture->widthD = *(SceUInt32 *)SceBeisobmf_B0208E0C(box, "cleanApertureWidthD");
	aperture->heightN = *(SceUInt32 *)SceBeisobmf_B0208E0C(box, "cleanApertureHeightN");
	aperture->heightD = *(SceUInt32 *)SceBeisobmf_B0208E0C(box, "cleanApertureHeightD");
	aperture->horizOffN = *(SceUInt32 *)SceBeisobmf_B0208E0C(box, "horizOffN");
	aperture->horizOffD = *(SceUInt32 *)SceBeisobmf_B0208E0C(box, "horizOffD");
	aperture->vertOffN = *(SceUInt32 *)SceBeisobmf_B0208E0C(box, "vertOffN");
	aperture->vertOffD = *(SceUInt32 *)SceBeisobmf_B0208E0C(box, "vertOffD");
	return true;
}

bool BeIsobmfTrack::GetPixelAspect(BeIsobmfPixelAspect *aspect)
{
	IsoBox *box;

	if (m_sampleEntry == 0 || !beIsobmfIsVideoTrack(m_type))
		return false;
	box = beIsobmfFindChild(m_sampleEntry, BE_ISOBMF_BOX_PASP);
	if (box == 0 || SceBeisobmf_18B99048(box) != BE_ISOBMF_BOX_PASP
	    || SceBeisobmf_B0208E0C(box, "hSpacing") == 0
	    || SceBeisobmf_B0208E0C(box, "vSpacing") == 0)
		return false;
	aspect->hSpacing = *(SceUInt32 *)SceBeisobmf_B0208E0C(box, "hSpacing");
	aspect->vSpacing = *(SceUInt32 *)SceBeisobmf_B0208E0C(box, "vSpacing");
	return true;
}

bool BeIsobmfTrack::GetVideoSize(uint16_t *width, uint16_t *height)
{
	if (m_sampleEntry == 0 || !beIsobmfIsVideoTrack(m_type))
		return false;
	if (SceBeisobmf_B0208E0C(m_sampleEntry, "width") == 0
	    || SceBeisobmf_B0208E0C(m_sampleEntry, "height") == 0)
		return false;
	*width = *(uint16_t *)SceBeisobmf_B0208E0C(m_sampleEntry, "width");
	*height = *(uint16_t *)SceBeisobmf_B0208E0C(m_sampleEntry, "height");
	return true;
}

bool BeIsobmfTrack::UpdateSampleEntry()
{
	char command[BE_ISOBMF_COMMAND_SIZE];
	BeParam *param;
	const BeIsobmfSampleToChunkEntry *entry;
	SceUInt32 index;

	if (m_decoder != 0 && beIsobmfIsVideoTrack(m_type)) {
		param = beParamGet(BE_ISOBMF_TRACK_SAMPLE_ENTRY_PARAM);
		if (param != 0 && param->value == 1) {
			entry = beIsobmfGetSampleToChunkEntry(m_sampleToChunk, &m_cursor);
			if (entry != 0) {
				index = entry->sampleDescriptionIndex;
				if (index > 0 && (SceUInt32)m_sampleEntryIndex + 1 != index) {
					m_sampleEntryIndex = index - 1;
					g_beClibSnprintf(command, sizeof(command),
						"GetBox path /moov/trak:%d/mdia/minf/stbl/stsd/avc1:%d", m_index, index - 1);
					if (m_decoder->Query(command) == 1) {
						m_sampleEntry = m_decoder->GetQueryResult();
						g_beClibSnprintf(command, sizeof(command),
							"GetBox path /moov/trak:%d/mdia/minf/stbl/stsd/avc1:%d/avcC", m_index,
							m_sampleEntryIndex);
						if (m_decoder->Query(command) == 1) {
							m_decoderConfig = m_decoder->GetQueryResult();
							return true;
						}
					}
				}
			}
		}
	}
	return false;
}

int BeIsobmfTrack::GetSampleCount()
{
	if (m_sampleSize != 0 && SceBeisobmf_B0208E0C(m_sampleSize, "sample_count") != 0)
		return *(SceUInt32 *)SceBeisobmf_B0208E0C(m_sampleSize, "sample_count");
	return 0;
}

/* A cursor at the first sample before its times, location and sync flag are read. */
static inline void initCursor(BeIsobmfSampleCursor *cursor)
{
	cursor->sample = 0;
	cursor->timeEntry = 0;
	cursor->timeEntrySample = 0;
	cursor->offsetEntry = 0;
	cursor->offsetEntrySample = 0;
	cursor->syncEntry = 0;
	cursor->chunkEntry = 0;
	cursor->chunkSample = 0;
	cursor->chunk = 1;
	cursor->offset = 0;
	cursor->size = 0;
	cursor->decodeTime = 0;
	cursor->compositionTime = 0;
	cursor->sync = false;
}

/* A decoding time plus a composition offset. */
static inline SceUInt64 addCompositionOffset(SceUInt64 time, SceInt32 offset)
{
	if (offset >= 0)
		return time + (SceUInt32)offset;
	return time - (SceUInt32)g_beClibAbs(offset);
}

/* Moves a cursor's decoding time entry from sample from to sample to, adding the durations. */
static inline void walkTimeToSample(BeIsobmfSampleCursor *cursor, const BeIsobmfTimeToSample *table, int from,
	int to)
{
	int sample;
	int remaining;
	int left;
	SceUInt32 delta;

	for (sample = from; sample < to; ) {
		remaining = to - sample;
		delta = table->Get(cursor->timeEntry)->sampleDelta;
		left = table->Get(cursor->timeEntry)->sampleCount - cursor->timeEntrySample;
		if (left <= remaining) {
			cursor->decodeTime += (SceUInt64)delta * (SceUInt32)left;
			if (cursor->timeEntry + 1 >= table->count)
				break;
			cursor->timeEntry++;
			sample += left;
			cursor->timeEntrySample = 0;
		} else {
			cursor->timeEntrySample += remaining;
			sample = to;
			cursor->decodeTime += (SceInt64)remaining * delta;
		}
	}
}

/* Moves a cursor's decoding time entry back from sample from to sample to. */
static inline void walkTimeToSampleBack(BeIsobmfSampleCursor *cursor, const BeIsobmfTimeToSample *table,
	int from, int to)
{
	int sample;
	int remaining;
	SceUInt32 delta;

	for (sample = from; sample > to; ) {
		remaining = sample - to;
		delta = table->Get(cursor->timeEntry)->sampleDelta;
		if (cursor->timeEntrySample + 1 <= remaining) {
			cursor->decodeTime -= (SceUInt64)delta * (SceUInt32)(cursor->timeEntrySample + 1);
			if (cursor->timeEntry <= 0)
				break;
			cursor->timeEntry--;
			sample -= cursor->timeEntrySample + 1;
			cursor->timeEntrySample = table->Get(cursor->timeEntry)->sampleCount - 1;
		} else {
			sample = to;
			cursor->timeEntrySample -= remaining;
			cursor->decodeTime -= (SceInt64)remaining * delta;
		}
	}
}

/* Moves a cursor's composition offset entry from sample from to sample to. */
static inline void walkCompositionOffset(BeIsobmfSampleCursor *cursor, const BeIsobmfCompositionOffsets *table,
	int from, int to)
{
	int sample;
	int left;

	for (sample = from; sample < to; ) {
		left = table->Get(cursor->offsetEntry)->sampleCount - cursor->offsetEntrySample;
		if (left <= to - sample) {
			if (cursor->offsetEntry + 1 >= table->count)
				break;
			cursor->offsetEntry++;
			sample += left;
			cursor->offsetEntrySample = 0;
		} else {
			cursor->offsetEntrySample += to - sample;
			sample = to;
		}
	}
}

/* Moves a cursor's composition offset entry back from sample from to sample to. */
static inline void walkCompositionOffsetBack(BeIsobmfSampleCursor *cursor,
	const BeIsobmfCompositionOffsets *table, int from, int to)
{
	int sample;

	for (sample = from; sample > to; ) {
		if (cursor->offsetEntrySample + 1 <= sample - to) {
			if (cursor->offsetEntry <= 0)
				break;
			cursor->offsetEntry--;
			sample -= cursor->offsetEntrySample + 1;
			cursor->offsetEntrySample = table->Get(cursor->offsetEntry)->sampleCount - 1;
		} else {
			cursor->offsetEntrySample -= sample - to;
			sample = to;
		}
	}
}

/* The chunk after the run of chunks a sample-to-chunk entry starts, and that run's last entry. */
static inline SceUInt32 getNextFirstChunk(const BeIsobmfSampleToChunk *table, SceUInt32 chunk, int chunkCount,
	int *entry)
{
	SceUInt32 next;
	int index;

	index = *entry;
	if (index + 1 >= table->count)
		return chunkCount + 1;
	do {
		index++;
		next = table->Get(index)->firstChunk;
		if (next > chunk)
			break;
	} while (index + 1 < table->count);
	*entry = index;
	if (next == 0)
		next = chunkCount + 1;
	return next;
}

/* Moves a cursor's chunk from sample from to sample to. */
static inline void walkSampleToChunk(BeIsobmfSampleCursor *cursor, const BeIsobmfSampleToChunk *table,
	int chunkCount, int from, int to)
{
	int sample;
	int left;
	SceUInt32 first;
	SceUInt32 next;
	int entry;

	for (sample = from; sample < to; ) {
		entry = cursor->chunkEntry;
		left = table->Get(entry)->samplesPerChunk - cursor->chunkSample;
		first = table->Get(entry)->firstChunk;
		next = getNextFirstChunk(table, cursor->chunk, chunkCount, &entry);
		if ((SceUInt32)cursor->chunk >= first && (SceUInt32)cursor->chunk < next) {
			if (left > to - sample) {
				cursor->chunkSample += to - sample;
				sample = to;
			} else {
				cursor->chunkSample = 0;
				cursor->chunk++;
				if ((SceUInt32)cursor->chunk >= next)
					cursor->chunkEntry = entry;
				sample += left;
			}
		}
	}
}

/* The file offset of a sample: its chunk's, past the samples before it in the chunk. */
static inline SceUInt64 getSampleOffset(const BeIsobmfChunkOffsets *offsets, const BeIsobmfSampleSizes *sizes,
	int chunk, int sample, int chunkSample)
{
	SceUInt64 offset;
	int index;

	offset = beIsobmfGetChunkOffset(offsets, chunk - 1);
	for (index = 0; index < chunkSample; index++)
		offset += beIsobmfGetSampleSize(sizes, sample - chunkSample + index);
	return offset;
}

/* Moves a cursor's sync sample entry forward to its sample, setting its sync flag. */
static inline void findSyncForward(BeIsobmfSampleCursor *cursor, const BeIsobmfSyncSamples *table)
{
	SceUInt32 number;
	int entry;

	if (table->entries == 0 || table->count == 0) {
		cursor->sync = true;
		return;
	}
	entry = cursor->syncEntry;
	cursor->sync = false;
	if (entry < table->count) {
		number = cursor->sample + 1;
		for (;;) {
			if (*table->Get(entry) == number) {
				cursor->sync = true;
				break;
			}
			if (*table->Get(entry) > number) {
				cursor->syncEntry = --entry;
				if (entry < 0) {
					cursor->syncEntry = 0;
					entry = 0;
				}
				break;
			}
			cursor->syncEntry = ++entry;
			if (entry >= table->count)
				break;
		}
	}
	if (table->count == entry)
		cursor->syncEntry = entry - 1;
}

bool BeIsobmfTrack::SetSample(int sample)
{
	BeIsobmfTimeToSample timeToSample;
	BeIsobmfCompositionOffsets compositionOffsets;
	BeIsobmfSyncSamples syncSamples;
	BeIsobmfSampleSizes sizes;
	BeIsobmfSampleToChunk sampleToChunk;
	BeIsobmfChunkOffsets chunkOffsets;
	BeIsobmfSampleCursor cursor;
	SceUInt32 number;
	int entry;

	if (sample < 0 || sample >= GetSampleCount())
		return false;
	beIsobmfGetTimeToSample(m_timeToSample, &timeToSample);
	beIsobmfGetCompositionOffsets(m_compositionOffset, &compositionOffsets);
	beIsobmfGetSyncSamples(m_syncSample, &syncSamples);
	beIsobmfGetSampleSizes(m_sampleSize, &sizes);
	beIsobmfGetSampleToChunk(m_sampleToChunk, &sampleToChunk);
	beIsobmfGetChunkOffsets(m_chunkOffset, &chunkOffsets);
	if (timeToSample.entries == 0 || sizes.entries == 0 || sampleToChunk.entries == 0
	    || chunkOffsets.entries == 0)
		return false;
	initCursor(&cursor);

	if (sample == m_cursor.sample) {
		/* the first sample of a track the cursor has not read yet */
		if (sample == 0 && m_cursor.size == 0) {
			initCursor(&m_cursor);
			m_cursor.offset = beIsobmfGetChunkOffset(&chunkOffsets, 0);
			m_cursor.size = beIsobmfGetSampleSize(&sizes, 0);
			if (syncSamples.entries == 0 || syncSamples.count == 0)
				m_cursor.sync = true;
			else
				m_cursor.sync = *syncSamples.Get(0) == 1;
		}
	} else if (sample >= m_cursor.sample) {
		beIsobmfCopySampleCursor(&cursor, &m_cursor);
		walkTimeToSample(&cursor, &timeToSample, m_cursor.sample, sample);
		if (compositionOffsets.entries != 0) {
			walkCompositionOffset(&cursor, &compositionOffsets, m_cursor.sample, sample);
			cursor.compositionTime = addCompositionOffset(cursor.decodeTime,
				compositionOffsets.Get(cursor.offsetEntry)->sampleOffset);
		} else {
			cursor.compositionTime = cursor.decodeTime;
		}
		walkSampleToChunk(&cursor, &sampleToChunk, chunkOffsets.count, m_cursor.sample, sample);
		cursor.offset = getSampleOffset(&chunkOffsets, &sizes, cursor.chunk, sample, cursor.chunkSample);
		cursor.size = beIsobmfGetSampleSize(&sizes, sample);
		cursor.sample = sample;
		findSyncForward(&cursor, &syncSamples);
		beIsobmfCopySampleCursor(&m_cursor, &cursor);
	} else {
		/* back from the first sample */
		walkTimeToSample(&cursor, &timeToSample, 0, sample);
		if (compositionOffsets.entries != 0) {
			walkCompositionOffset(&cursor, &compositionOffsets, 0, sample);
			cursor.compositionTime = addCompositionOffset(cursor.decodeTime,
				compositionOffsets.Get(cursor.offsetEntry)->sampleOffset);
		} else {
			cursor.compositionTime = cursor.decodeTime;
		}
		walkSampleToChunk(&cursor, &sampleToChunk, chunkOffsets.count, 0, sample);
		cursor.offset = getSampleOffset(&chunkOffsets, &sizes, cursor.chunk, sample, cursor.chunkSample);
		cursor.size = beIsobmfGetSampleSize(&sizes, sample);
		if (syncSamples.entries != 0 && syncSamples.count != 0) {
			/* no further than the sync sample the cursor was at */
			entry = 0;
			cursor.syncEntry = 0;
			cursor.sync = false;
			if (m_cursor.syncEntry >= 0) {
				number = sample + 1;
				for (;;) {
					if (*syncSamples.Get(entry) == number) {
						cursor.sync = true;
						break;
					}
					if (*syncSamples.Get(entry) > number) {
						cursor.syncEntry = entry - 1;
						if (entry - 1 < 0)
							cursor.syncEntry = 0;
						break;
					}
					cursor.syncEntry = ++entry;
					if (entry > m_cursor.syncEntry)
						break;
				}
			}
		} else {
			cursor.sync = true;
		}
		beIsobmfCopySampleCursor(&m_cursor, &cursor);
	}
	m_cursor.sample = sample;
	return true;
}

int BeIsobmfTrack::FindSample(SceUInt64 timeUs, SceUInt64 *foundUs, bool sync)
{
	BeIsobmfTimeToSample timeToSample;
	BeIsobmfCompositionOffsets compositionOffsets;
	BeIsobmfSyncSamples syncSamples;
	BeIsobmfSampleCursor cursor;
	BeIsobmfSampleCursor best;
	SceUInt64 target;
	SceUInt64 limit;
	SceUInt64 time;
	SceUInt32 maxOffset;
	SceUInt32 delta;
	SceUInt32 count;
	SceUInt32 number;
	int sampleCount;
	int found;
	int step;
	int timeEntrySample;
	int offsetEntrySample;
	int index;
	int low;
	int high;
	int span;
	bool inEntry;

	target = timeUs * m_timescale / 1000000;
	if (target > m_duration)
		return -1;
	beIsobmfGetTimeToSample(m_timeToSample, &timeToSample);
	beIsobmfGetCompositionOffsets(m_compositionOffset, &compositionOffsets);
	beIsobmfGetSyncSamples(m_syncSample, &syncSamples);
	if (timeToSample.entries == 0)
		return -1;
	sampleCount = GetSampleCount();
	initCursor(&cursor);

	/* the composition times run up to the largest offset past the decoding times */
	maxOffset = 0;
	if (compositionOffsets.entries != 0) {
		for (index = 0; index < compositionOffsets.count; index++) {
			if ((SceUInt32)compositionOffsets.entries[index].sampleOffset > maxOffset)
				maxOffset = compositionOffsets.entries[index].sampleOffset;
		}
	}
	limit = target > maxOffset ? target - maxOffset : target;

	/* the last sample whose decoding time can be at or before the target */
	time = 0;
	while (cursor.sample < sampleCount && time <= limit) {
		delta = timeToSample.Get(cursor.timeEntry)->sampleDelta;
		count = timeToSample.Get(cursor.timeEntry)->sampleCount;
		if (limit - time <= (SceUInt64)count * delta) {
			if (count == 1)
				break;
			inEntry = false;
			for (step = 0; step < (int)(count - 1); step++) {
				if (time + delta > limit) {
					inEntry = true;
					break;
				}
				cursor.timeEntrySample++;
				cursor.decodeTime = time + delta;
				cursor.sample++;
				time += delta;
			}
			if (inEntry)
				break;
		} else {
			cursor.decodeTime = (SceUInt64)count * delta + time;
			time = cursor.decodeTime;
			if (cursor.timeEntry + 1 >= timeToSample.count)
				break;
			cursor.sample += count;
			cursor.timeEntry++;
			cursor.timeEntrySample = 0;
		}
	}

	/* then the sample with the last composition time at or before it */
	if (compositionOffsets.entries != 0) {
		walkCompositionOffset(&cursor, &compositionOffsets, 0, cursor.sample);
		cursor.decodeTime = time;
		cursor.compositionTime = addCompositionOffset(time,
			compositionOffsets.Get(cursor.offsetEntry)->sampleOffset);
		best = cursor;
		while (cursor.sample < sampleCount && cursor.decodeTime <= target) {
			timeEntrySample = cursor.timeEntrySample;
			offsetEntrySample = cursor.offsetEntrySample;
			delta = timeToSample.Get(cursor.timeEntry)->sampleDelta;
			count = timeToSample.Get(cursor.timeEntry)->sampleCount;
			cursor.decodeTime += delta;
			cursor.timeEntrySample++;
			if (timeEntrySample + 1 >= (int)count) {
				if (cursor.timeEntry + 1 >= timeToSample.count) {
					cursor.timeEntrySample = timeEntrySample;
				} else {
					cursor.timeEntry++;
					cursor.timeEntrySample = 0;
				}
			}
			count = compositionOffsets.Get(cursor.offsetEntry)->sampleCount;
			cursor.offsetEntrySample++;
			if (offsetEntrySample + 1 >= (int)count) {
				if (cursor.offsetEntry + 1 >= compositionOffsets.count) {
					cursor.offsetEntrySample = offsetEntrySample;
				} else {
					cursor.offsetEntry++;
					cursor.offsetEntrySample = 0;
				}
			}
			cursor.compositionTime = addCompositionOffset(cursor.decodeTime,
				compositionOffsets.Get(cursor.offsetEntry)->sampleOffset);
			if (cursor.compositionTime > best.compositionTime && cursor.compositionTime <= target) {
				beIsobmfCopySampleCursor(&best, &cursor);
				best.sample++;
			}
			cursor.sample++;
		}
		beIsobmfCopySampleCursor(&cursor, &best);
	} else {
		cursor.compositionTime = time;
	}

	/* or the sync sample at or before it */
	found = cursor.sample;
	if (sync && syncSamples.entries != 0 && syncSamples.count != 0) {
		number = found + 1;
		high = syncSamples.count - 1;
		if (*syncSamples.Get(0) >= number) {
			cursor.sample = *syncSamples.Get(0) - 1;
		} else if (*syncSamples.Get(high) <= number) {
			cursor.sample = *syncSamples.Get(high) - 1;
		} else {
			low = 0;
			span = high;
			if ((SceUInt32)high > 1) {
				for (;;) {
					index = low + (span >> 1);
					if (*syncSamples.Get(index) == number) {
						low = index;
						break;
					}
					if (*syncSamples.Get(index) <= number) {
						low = index;
						span = high - index;
					} else {
						high = index;
						span >>= 1;
					}
					if (span <= 1)
						break;
				}
			}
			cursor.sample = *syncSamples.Get(low) - 1;
		}
	}
	if (found > cursor.sample) {
		walkTimeToSampleBack(&cursor, &timeToSample, found, cursor.sample);
		if (compositionOffsets.entries == 0) {
			cursor.compositionTime = cursor.decodeTime;
		} else {
			walkCompositionOffsetBack(&cursor, &compositionOffsets, found, cursor.sample);
			cursor.compositionTime = addCompositionOffset(cursor.decodeTime,
				compositionOffsets.Get(cursor.offsetEntry)->sampleOffset);
		}
	} else if (found < cursor.sample) {
		for (index = found; index < cursor.sample; ) {
			delta = timeToSample.Get(cursor.timeEntry)->sampleDelta;
			count = timeToSample.Get(cursor.timeEntry)->sampleCount;
			timeEntrySample = cursor.sample - index + cursor.timeEntrySample;
			if (timeEntrySample <= (int)count) {
				cursor.decodeTime += (SceUInt64)delta * count;
				index = cursor.sample;
			} else {
				cursor.decodeTime += (SceUInt64)delta * (count - cursor.timeEntrySample);
				if (cursor.timeEntry + 1 >= timeToSample.count)
					break;
				cursor.timeEntry++;
				index += count - cursor.timeEntrySample;
				timeEntrySample = 0;
			}
			cursor.timeEntrySample = timeEntrySample;
		}
		if (compositionOffsets.entries == 0) {
			cursor.compositionTime = cursor.decodeTime;
		} else {
			walkCompositionOffset(&cursor, &compositionOffsets, found, cursor.sample);
			cursor.compositionTime = addCompositionOffset(cursor.decodeTime,
				compositionOffsets.Get(cursor.offsetEntry)->sampleOffset);
		}
	}
	*foundUs = cursor.compositionTime * 1000000 / m_timescale;
	return cursor.sample;
}

bool BeIsobmfTrack::GetSampleLocation(int sample, SceUInt64 *offset, SceUInt32 *size)
{
	BeIsobmfSampleSizes sizes;
	BeIsobmfSampleToChunk sampleToChunk;
	BeIsobmfChunkOffsets chunkOffsets;
	BeIsobmfSampleCursor cursor;

	if (sample < 0 || sample >= GetSampleCount())
		return false;
	beIsobmfGetSampleSizes(m_sampleSize, &sizes);
	beIsobmfGetSampleToChunk(m_sampleToChunk, &sampleToChunk);
	beIsobmfGetChunkOffsets(m_chunkOffset, &chunkOffsets);
	if (sizes.entries == 0 || sampleToChunk.entries == 0 || chunkOffsets.entries == 0)
		return false;
	cursor.chunkEntry = 0;
	cursor.chunkSample = 0;
	cursor.chunk = 1;
	walkSampleToChunk(&cursor, &sampleToChunk, chunkOffsets.count, 0, sample);
	*offset = getSampleOffset(&chunkOffsets, &sizes, cursor.chunk, sample, cursor.chunkSample);
	*size = beIsobmfGetSampleSize(&sizes, sample);
	return true;
}

bool BeIsobmfTrack::GetSampleInfo(BeIsobmfSampleInfo *info, bool sync)
{
	BeIsobmfSyncSamples syncSamples;
	int sample;

	sample = m_cursor.sample;
	if (sample < 0 || m_cursor.size == 0) {
		info->valid = false;
		return false;
	}
	info->offset = m_cursor.offset;
	info->sample = sample;
	info->size = m_cursor.size;
	/* 90 kHz, the presentation times a tenth of a second on */
	info->dts = (m_cursor.decodeTime * 90000 / m_timescale) & 0x1ffffffffULL;
	info->pts = (m_cursor.compositionTime * 90000 / m_timescale + 9000) & 0x1ffffffffULL;
	info->sync = m_cursor.sync;
	if (sync && m_syncSample != 0) {
		beIsobmfGetSyncSamples(m_syncSample, &syncSamples);
		info->first = info->sample + 1 == *syncSamples.Get(0);
		info->last = info->sample + 1 == *syncSamples.Get(syncSamples.count - 1);
	} else {
		info->first = sample == 0;
		info->last = sample + 1 == GetSampleCount() && m_sampleSize != 0;
	}
	info->valid = true;
	info->reserved = 0;
	return true;
}

bool BeIsobmfTrack::NextSample(bool sync)
{
	BeIsobmfTimeToSample timeToSample;
	BeIsobmfCompositionOffsets compositionOffsets;
	BeIsobmfSyncSamples syncSamples;
	BeIsobmfSampleSizes sizes;
	BeIsobmfSampleToChunk sampleToChunk;
	BeIsobmfChunkOffsets chunkOffsets;
	BeIsobmfSampleCursor cursor;
	SceUInt32 count;
	int entrySample;
	int samplesPerChunk;
	SceUInt32 first;
	SceUInt32 next;
	int entry;

	if (m_cursor.sample < 0 || m_cursor.size == 0)
		return false;
	if (m_cursor.sample + 1 > GetSampleCount())
		return false;
	beIsobmfGetSyncSamples(m_syncSample, &syncSamples);
	if (sync && syncSamples.entries != 0 && syncSamples.count != 0) {
		if (!m_cursor.sync)
			return SetSample(*syncSamples.Get(m_cursor.syncEntry) - 1);
		if (m_cursor.syncEntry + 1 == syncSamples.count)
			return false;
		return SetSample(*syncSamples.Get(m_cursor.syncEntry + 1) - 1);
	}
	beIsobmfGetTimeToSample(m_timeToSample, &timeToSample);
	beIsobmfGetCompositionOffsets(m_compositionOffset, &compositionOffsets);
	beIsobmfGetSampleSizes(m_sampleSize, &sizes);
	beIsobmfGetSampleToChunk(m_sampleToChunk, &sampleToChunk);
	beIsobmfGetChunkOffsets(m_chunkOffset, &chunkOffsets);
	if (timeToSample.entries == 0 || sizes.entries == 0 || sampleToChunk.entries == 0
	    || chunkOffsets.entries == 0)
		return false;

	cursor = m_cursor;
	cursor.sample++;
	entrySample = cursor.timeEntrySample;
	count = timeToSample.Get(cursor.timeEntry)->sampleCount;
	cursor.decodeTime += timeToSample.Get(cursor.timeEntry)->sampleDelta;
	cursor.timeEntrySample++;
	if (entrySample + 1 == (int)count) {
		if (cursor.timeEntry + 1 >= timeToSample.count) {
			cursor.timeEntrySample = entrySample;
		} else {
			cursor.timeEntry++;
			cursor.timeEntrySample = 0;
		}
	}
	if (compositionOffsets.entries != 0) {
		entrySample = cursor.offsetEntrySample;
		count = compositionOffsets.Get(cursor.offsetEntry)->sampleCount;
		cursor.offsetEntrySample++;
		if (entrySample + 1 == (int)count) {
			if (cursor.offsetEntry + 1 >= compositionOffsets.count) {
				cursor.offsetEntrySample = entrySample;
			} else {
				cursor.offsetEntry++;
				cursor.offsetEntrySample = 0;
			}
		}
		cursor.compositionTime = addCompositionOffset(cursor.decodeTime,
			compositionOffsets.Get(cursor.offsetEntry)->sampleOffset);
	} else {
		cursor.compositionTime = cursor.decodeTime;
	}

	entry = cursor.chunkEntry;
	samplesPerChunk = sampleToChunk.Get(entry)->samplesPerChunk;
	first = sampleToChunk.Get(entry)->firstChunk;
	next = getNextFirstChunk(&sampleToChunk, cursor.chunk, chunkOffsets.count, &entry);
	if ((SceUInt32)cursor.chunk >= first && (SceUInt32)cursor.chunk < next) {
		if (++cursor.chunkSample == samplesPerChunk) {
			cursor.chunk++;
			cursor.chunkSample = 0;
			if ((SceUInt32)cursor.chunk >= next)
				cursor.chunkEntry = entry;
		}
	}
	cursor.offset = getSampleOffset(&chunkOffsets, &sizes, cursor.chunk, cursor.sample, cursor.chunkSample);
	cursor.size = beIsobmfGetSampleSize(&sizes, cursor.sample);
	findSyncForward(&cursor, &syncSamples);
	beIsobmfCopySampleCursor(&m_cursor, &cursor);
	return true;
}

bool BeIsobmfTrack::PrevSample(bool sync)
{
	BeIsobmfTimeToSample timeToSample;
	BeIsobmfCompositionOffsets compositionOffsets;
	BeIsobmfSyncSamples syncSamples;
	BeIsobmfSampleSizes sizes;
	BeIsobmfSampleToChunk sampleToChunk;
	BeIsobmfChunkOffsets chunkOffsets;
	BeIsobmfSampleCursor cursor;
	SceUInt32 number;
	SceUInt32 first;
	int chunkSample;
	int entry;

	if (m_cursor.sample <= 0 || m_cursor.size == 0)
		return false;
	beIsobmfGetSyncSamples(m_syncSample, &syncSamples);
	if (sync && syncSamples.entries != 0 && syncSamples.count != 0) {
		if (!m_cursor.sync)
			return SetSample(*syncSamples.Get(m_cursor.syncEntry) - 1);
		if (m_cursor.syncEntry == 0)
			return false;
		return SetSample(*syncSamples.Get(m_cursor.syncEntry - 1) - 1);
	}
	beIsobmfGetTimeToSample(m_timeToSample, &timeToSample);
	beIsobmfGetCompositionOffsets(m_compositionOffset, &compositionOffsets);
	beIsobmfGetSampleSizes(m_sampleSize, &sizes);
	beIsobmfGetSampleToChunk(m_sampleToChunk, &sampleToChunk);
	beIsobmfGetChunkOffsets(m_chunkOffset, &chunkOffsets);
	if (timeToSample.entries == 0 || sizes.entries == 0 || sampleToChunk.entries == 0
	    || chunkOffsets.entries == 0)
		return false;

	cursor = m_cursor;
	cursor.sample--;
	if (cursor.timeEntrySample != 0) {
		cursor.timeEntrySample--;
	} else if (cursor.timeEntry > 0) {
		cursor.timeEntry--;
		cursor.timeEntrySample = timeToSample.Get(cursor.timeEntry)->sampleCount - 1;
	}
	cursor.decodeTime -= timeToSample.Get(cursor.timeEntry)->sampleDelta;
	if (compositionOffsets.entries != 0) {
		if (cursor.offsetEntrySample != 0) {
			cursor.offsetEntrySample--;
		} else if (cursor.offsetEntry > 0) {
			cursor.offsetEntry--;
			cursor.offsetEntrySample = compositionOffsets.Get(cursor.offsetEntry)->sampleCount - 1;
		}
		cursor.compositionTime = addCompositionOffset(cursor.decodeTime,
			compositionOffsets.Get(cursor.offsetEntry)->sampleOffset);
	} else {
		cursor.compositionTime = cursor.decodeTime;
	}

	chunkSample = cursor.chunkSample;
	entry = cursor.chunkEntry;
	first = sampleToChunk.Get(entry)->firstChunk;
	if ((SceUInt32)cursor.chunk >= first) {
		if (chunkSample == 0) {
			/* the last sample of the chunk before */
			if (cursor.chunk != 0)
				cursor.chunk--;
			if ((SceUInt32)cursor.chunk < first && entry > 0) {
				/* past the entries that start at the same chunk */
				first = sampleToChunk.Get(entry)->firstChunk;
				while (sampleToChunk.Get(entry)->firstChunk >= first && entry > 0)
					cursor.chunkEntry = --entry;
			}
			chunkSample = sampleToChunk.Get(entry)->samplesPerChunk;
		}
		cursor.chunkSample = --chunkSample;
	}
	cursor.offset = getSampleOffset(&chunkOffsets, &sizes, cursor.chunk, cursor.sample, cursor.chunkSample);
	cursor.size = beIsobmfGetSampleSize(&sizes, cursor.sample);

	if (syncSamples.entries != 0 && syncSamples.count != 0) {
		entry = cursor.syncEntry;
		cursor.sync = false;
		if (entry >= 0) {
			number = cursor.sample + 1;
			for (;;) {
				if (*syncSamples.Get(entry) == number) {
					cursor.sync = true;
					break;
				}
				if (*syncSamples.Get(entry) < number)
					break;
				cursor.syncEntry = --entry;
				if (entry < 0)
					break;
			}
		}
		if (entry < 0)
			cursor.syncEntry = 0;
	} else {
		cursor.sync = true;
	}
	beIsobmfCopySampleCursor(&m_cursor, &cursor);
	return true;
}

SceInt64 BeIsobmfTrack::GetDataSizeForTime(SceUInt64 timeUs, SceInt64 size)
{
	BeIsobmfTimeToSample timeToSample;
	BeIsobmfCompositionOffsets compositionOffsets;
	BeIsobmfSyncSamples syncSamples;
	BeIsobmfSampleSizes sizes;
	BeIsobmfSampleToChunk sampleToChunk;
	BeIsobmfChunkOffsets chunkOffsets;
	BeIsobmfSampleCursor cursor;
	BeIsobmfSampleCursor best;
	SceUInt64 target;
	SceUInt64 limit;
	SceUInt64 time;
	SceUInt32 maxOffset;
	SceUInt32 delta;
	SceUInt32 count;
	SceInt32 offset;
	int sampleCount;
	int previous;
	int entry;
	int step;
	int timeEntrySample;
	int offsetEntrySample;
	int index;
	bool inEntry;

	target = timeUs * m_timescale / 1000000;
	beIsobmfGetTimeToSample(m_timeToSample, &timeToSample);
	beIsobmfGetCompositionOffsets(m_compositionOffset, &compositionOffsets);
	beIsobmfGetSyncSamples(m_syncSample, &syncSamples);
	beIsobmfGetSampleSizes(m_sampleSize, &sizes);
	beIsobmfGetSampleToChunk(m_sampleToChunk, &sampleToChunk);
	beIsobmfGetChunkOffsets(m_chunkOffset, &chunkOffsets);
	if (timeToSample.entries == 0 || sizes.entries == 0 || sampleToChunk.entries == 0
	    || chunkOffsets.entries == 0)
		return -1;
	if (target > m_duration)
		return size;
	initCursor(&cursor);
	cursor.offset = beIsobmfGetChunkOffset(&chunkOffsets, 0);
	cursor.size = beIsobmfGetSampleSize(&sizes, 0);

	if (syncSamples.entries != 0 && syncSamples.count != 0) {
		/* through the sync samples to the first one presented at or after the time */
		time = 0;
		previous = 0;
		for (entry = 0; time < target && entry < syncSamples.count; entry++) {
			cursor.sample = *syncSamples.Get(entry) - 1;
			walkTimeToSample(&cursor, &timeToSample, previous, cursor.sample);
			if (compositionOffsets.entries != 0) {
				walkCompositionOffset(&cursor, &compositionOffsets, previous, cursor.sample);
				cursor.compositionTime = addCompositionOffset(cursor.decodeTime,
					compositionOffsets.Get(cursor.offsetEntry)->sampleOffset);
			} else {
				cursor.compositionTime = cursor.decodeTime;
			}
			time = cursor.compositionTime;
			walkSampleToChunk(&cursor, &sampleToChunk, chunkOffsets.count, previous, cursor.sample);
			cursor.offset = getSampleOffset(&chunkOffsets, &sizes, cursor.chunk, cursor.sample,
				cursor.chunkSample);
			previous = cursor.sample;
			cursor.syncEntry = entry + 1;
			cursor.size = beIsobmfGetSampleSize(&sizes, cursor.sample);
		}
		if (time >= target)
			size = cursor.offset + cursor.size;
		return size;
	}

	/* the last sample whose decoding time can be before the time */
	sampleCount = GetSampleCount();
	maxOffset = 0;
	if (compositionOffsets.entries != 0) {
		for (index = 0; index < compositionOffsets.count; index++) {
			if ((SceUInt32)compositionOffsets.entries[index].sampleOffset > maxOffset)
				maxOffset = compositionOffsets.entries[index].sampleOffset;
		}
	}
	limit = target > maxOffset ? target - maxOffset : target;
	time = cursor.decodeTime;
	while (cursor.sample < sampleCount && time <= limit) {
		delta = timeToSample.Get(cursor.timeEntry)->sampleDelta;
		count = timeToSample.Get(cursor.timeEntry)->sampleCount;
		if (limit - time <= (SceUInt64)count * delta) {
			if (count == 1)
				break;
			inEntry = false;
			for (step = 0; step < (int)(count - 1); step++) {
				if (time >= limit) {
					inEntry = true;
					break;
				}
				cursor.sample++;
				cursor.decodeTime = time + delta;
				cursor.timeEntrySample++;
				time += delta;
			}
			if (inEntry)
				break;
		} else {
			cursor.decodeTime = (SceUInt64)count * delta + time;
			time = cursor.decodeTime;
			if (cursor.timeEntry + 1 >= timeToSample.count)
				break;
			cursor.timeEntry++;
			cursor.timeEntrySample = 0;
			cursor.sample += count;
		}
	}

	/* then the first sample presented at or after it */
	if (compositionOffsets.entries != 0) {
		walkCompositionOffset(&cursor, &compositionOffsets, 0, cursor.sample);
		cursor.compositionTime = addCompositionOffset(time,
			compositionOffsets.Get(cursor.offsetEntry)->sampleOffset);
		best = cursor;
		while (cursor.sample < sampleCount && cursor.decodeTime <= target) {
			timeEntrySample = cursor.timeEntrySample;
			offsetEntrySample = cursor.offsetEntrySample;
			delta = timeToSample.Get(cursor.timeEntry)->sampleDelta;
			count = timeToSample.Get(cursor.timeEntry)->sampleCount;
			offset = compositionOffsets.Get(cursor.offsetEntry)->sampleOffset;
			cursor.decodeTime += delta;
			cursor.timeEntrySample++;
			if (timeEntrySample + 1 >= (int)count) {
				if (cursor.timeEntry + 1 >= timeToSample.count) {
					cursor.timeEntrySample = timeEntrySample;
				} else {
					cursor.timeEntry++;
					cursor.timeEntrySample = 0;
				}
			}
			cursor.compositionTime = addCompositionOffset(cursor.decodeTime, offset);
			count = compositionOffsets.Get(cursor.offsetEntry)->sampleCount;
			cursor.offsetEntrySample++;
			if (offsetEntrySample + 1 >= (int)count) {
				if (cursor.offsetEntry + 1 >= compositionOffsets.count) {
					cursor.offsetEntrySample = offsetEntrySample;
				} else {
					cursor.offsetEntry++;
					cursor.offsetEntrySample = 0;
				}
			}
			if ((cursor.compositionTime < best.compositionTime || best.compositionTime < target)
			    && cursor.compositionTime >= target) {
				beIsobmfCopySampleCursor(&best, &cursor);
				best.sample++;
			}
			cursor.sample++;
		}
		beIsobmfCopySampleCursor(&cursor, &best);
	} else {
		cursor.compositionTime = time;
	}
	if (cursor.sample < sampleCount) {
		walkSampleToChunk(&cursor, &sampleToChunk, chunkOffsets.count, 0, cursor.sample);
		cursor.offset = getSampleOffset(&chunkOffsets, &sizes, cursor.chunk, cursor.sample,
			cursor.chunkSample);
		size = (SceInt32)(cursor.offset + beIsobmfGetSampleSize(&sizes, cursor.sample));
	}
	return size;
}

SceInt64 BeIsobmfTrack::GetTimeForDataSize(SceUInt64 size)
{
	BeIsobmfTimeToSample timeToSample;
	BeIsobmfCompositionOffsets compositionOffsets;
	BeIsobmfSyncSamples syncSamples;
	BeIsobmfSampleSizes sizes;
	BeIsobmfSampleToChunk sampleToChunk;
	BeIsobmfChunkOffsets chunkOffsets;
	BeIsobmfSampleCursor cursor;
	SceUInt64 end;
	int sampleCount;
	int sample;
	int chunk;
	int index;
	int firstChunk;
	int next;
	int entry;
	int chunkSample;

	beIsobmfGetTimeToSample(m_timeToSample, &timeToSample);
	beIsobmfGetCompositionOffsets(m_compositionOffset, &compositionOffsets);
	beIsobmfGetSyncSamples(m_syncSample, &syncSamples);
	beIsobmfGetSampleSizes(m_sampleSize, &sizes);
	beIsobmfGetSampleToChunk(m_sampleToChunk, &sampleToChunk);
	beIsobmfGetChunkOffsets(m_chunkOffset, &chunkOffsets);
	if (timeToSample.entries == 0 || sizes.entries == 0 || sampleToChunk.entries == 0
	    || chunkOffsets.entries == 0)
		return -1;
	/* not even the first sample */
	if (size < beIsobmfGetChunkOffset(&chunkOffsets, 0) + beIsobmfGetSampleSize(&sizes, 0))
		return 0;
	/* all of the last chunk */
	sampleCount = GetSampleCount();
	end = beIsobmfGetChunkOffset(&chunkOffsets, chunkOffsets.count - 1);
	chunkSample = sampleToChunk.Get(sampleToChunk.count - 1)->samplesPerChunk;
	sample = sampleCount - chunkSample;
	if (sampleCount >= chunkSample) {
		do
			end += beIsobmfGetSampleSize(&sizes, sample);
		while (++sample < sampleCount);
	}
	if (end <= size)
		return m_duration * 1000000 / m_timescale;

	/* the chunk the data ends in */
	chunk = 1;
	for (index = 0; ; index = chunk++) {
		if (beIsobmfGetChunkOffset(&chunkOffsets, index) >= size || chunk >= chunkOffsets.count)
			break;
	}
	if (beIsobmfGetChunkOffset(&chunkOffsets, index) >= size) {
		if (chunk == 1)
			return 0;
		chunk = index--;
	}
	/* its first sample */
	entry = 0;
	sample = 0;
	firstChunk = 1;
	while (chunk > firstChunk) {
		if (sampleToChunk.Get(entry)->firstChunk < (SceUInt32)chunk) {
			next = entry + 1;
			if (next >= sampleToChunk.count) {
				sample += (chunk - firstChunk) * sampleToChunk.Get(entry)->samplesPerChunk;
				firstChunk = chunk;
			} else {
				SceUInt32 entryFirst = sampleToChunk.Get(entry)->firstChunk;
				SceUInt32 nextFirst = sampleToChunk.Get(next)->firstChunk;

				while (nextFirst <= entryFirst && next + 1 < sampleToChunk.count)
					nextFirst = sampleToChunk.Get(++next)->firstChunk;
				if ((SceUInt32)chunk < nextFirst) {
					sample += (chunk - firstChunk) * sampleToChunk.Get(entry)->samplesPerChunk;
					firstChunk = chunk;
				} else {
					sample += (nextFirst - firstChunk) * sampleToChunk.Get(entry)->samplesPerChunk;
					firstChunk = nextFirst;
					entry = next;
				}
			}
		}
	}
	/* the last sample whole in the data */
	end = beIsobmfGetChunkOffset(&chunkOffsets, index) + beIsobmfGetSampleSize(&sizes, sample);
	for (chunkSample = 0; chunkSample < (int)sampleToChunk.Get(entry)->samplesPerChunk && end < size; ) {
		if (++chunkSample == (int)sampleToChunk.Get(entry)->samplesPerChunk)
			break;
		end += beIsobmfGetSampleSize(&sizes, ++sample);
	}
	if (end > size) {
		sample--;
		if (sampleToChunk.Get(entry)->firstChunk == (SceUInt32)chunk) {
			if (entry == 0)
				return 0;
			while (entry > 0 && sampleToChunk.Get(entry)->firstChunk >= (SceUInt32)chunk)
				entry--;
		}
	}
	/* the sync sample at or before it */
	if (syncSamples.entries != 0 && syncSamples.count != 0) {
		index = 0;
		do {
			if (*syncSamples.Get(index) - 1 >= (SceUInt32)sample)
				break;
		} while ((SceUInt32)++index < (SceUInt32)syncSamples.count);
		if (index == syncSamples.count)
			index--;
		if (*syncSamples.Get(index) - 1 != (SceUInt32)sample) {
			if (index == 0)
				return 0;
			sample = *syncSamples.Get(index - 1) - 1;
		}
	}
	/* and its presentation time */
	initCursor(&cursor);
	walkTimeToSample(&cursor, &timeToSample, 0, sample);
	if (compositionOffsets.entries != 0) {
		walkCompositionOffset(&cursor, &compositionOffsets, 0, sample);
		cursor.compositionTime = addCompositionOffset(cursor.decodeTime,
			compositionOffsets.Get(cursor.offsetEntry)->sampleOffset);
	} else {
		cursor.compositionTime = cursor.decodeTime;
	}
	return cursor.compositionTime * 1000000 / m_timescale;
}
