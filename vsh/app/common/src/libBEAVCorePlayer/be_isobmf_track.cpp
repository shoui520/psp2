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
	m_cursor.chunk = 0;
	m_cursor.chunkSample = 0;
	m_cursor.syncEntry = 1;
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
	m_cursor.chunk = 0;
	m_cursor.chunkSample = 0;
	m_cursor.syncEntry = 1;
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

	g_beOsClib.snprintf(command, sizeof(command), "GetBox path /moov/trak:%d/tkhd", index);
	if (m_decoder->Query(command) != 1) {
		Reset();
		return false;
	}
	m_trackHeader = m_decoder->GetQueryResult();

	g_beOsClib.snprintf(command, sizeof(command), "GetBox path /moov/trak:%d/mdia/mdhd", m_index);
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

	g_beOsClib.snprintf(command, sizeof(command), "GetBox path /moov/trak:%d/mdia/hdlr", m_index);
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

	g_beOsClib.snprintf(command, sizeof(command), "GetBox path /moov/trak:%d/mdia/minf/stbl/stsd", m_index);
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
		g_beOsClib.snprintf(command, sizeof(command), "GetBox path /moov/trak:%d/mdia/minf/dinf/dref", m_index);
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

		g_beOsClib.snprintf(command, sizeof(command), "GetBox path /moov/trak:%d/mdia/minf/stbl/stsd/avc1",
			m_index);
		if (m_decoder->Query(command) == 1) {
			m_sampleEntry = m_decoder->GetQueryResult();
			g_beOsClib.snprintf(command, sizeof(command),
				"GetBox path /moov/trak:%d/mdia/minf/stbl/stsd/avc1/avcC", m_index);
			if (m_decoder->Query(command) != 1) {
				Reset();
				return false;
			}
			m_type = BE_ISOBMF_TRACK_AVC;
			m_decoderConfig = m_decoder->GetQueryResult();
			m_sampleEntryIndex = 0;
		}
		g_beOsClib.snprintf(command, sizeof(command), "GetBox path /moov/trak:%d/mdia/minf/stbl/stsd/mp4a",
			m_index);
		if (m_decoder->Query(command) == 1) {
			m_sampleEntry = m_decoder->GetQueryResult();
			g_beOsClib.snprintf(command, sizeof(command),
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
		g_beOsClib.snprintf(command, sizeof(command), "GetBox path /moov/trak:%d/mdia/minf/stbl/stsd/ac-3",
			m_index);
		if (m_decoder->Query(command) == 1) {
			m_sampleEntry = m_decoder->GetQueryResult();
			m_decoderConfig = 0;
			m_type = BE_ISOBMF_TRACK_AC3;
		}
		g_beOsClib.snprintf(command, sizeof(command), "GetBox path /moov/trak:%d/mdia/minf/stbl/stsd/ec-3",
			m_index);
		if (m_decoder->Query(command) == 1) {
			m_sampleEntry = m_decoder->GetQueryResult();
			m_decoderConfig = 0;
			m_type = BE_ISOBMF_TRACK_EAC3;
		}
	}

	g_beOsClib.snprintf(command, sizeof(command), "GetBox path /moov/trak:%d/mdia/minf/stbl/stts", m_index);
	if (m_decoder->Query(command) != 1) {
		Reset();
		return false;
	}
	m_timeToSample = m_decoder->GetQueryResult();
	g_beOsClib.snprintf(command, sizeof(command), "GetBox path /moov/trak:%d/mdia/minf/stbl/ctts", m_index);
	if (m_decoder->Query(command) == 1)
		m_compositionOffset = m_decoder->GetQueryResult();
	g_beOsClib.snprintf(command, sizeof(command), "GetBox path /moov/trak:%d/mdia/minf/stbl/stsc", m_index);
	if (m_decoder->Query(command) != 1) {
		Reset();
		return false;
	}
	m_sampleToChunk = m_decoder->GetQueryResult();
	g_beOsClib.snprintf(command, sizeof(command), "GetBox path /moov/trak:%d/mdia/minf/stbl/stsz", m_index);
	if (m_decoder->Query(command) == 1) {
		m_sampleSize = m_decoder->GetQueryResult();
	} else {
		g_beOsClib.snprintf(command, sizeof(command), "GetBox path /moov/trak:%d/mdia/minf/stbl/stz2",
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

	g_beOsClib.snprintf(command, sizeof(command), "GetBox path /moov/trak:%d/mdia/minf/stbl/stco", m_index);
	if (m_decoder->Query(command) == 1) {
		m_chunkOffset = m_decoder->GetQueryResult();
	} else {
		g_beOsClib.snprintf(command, sizeof(command), "GetBox path /moov/trak:%d/mdia/minf/stbl/co64",
			m_index);
		if (m_decoder->Query(command) != 1) {
			Reset();
			return false;
		}
		m_chunkOffset = m_decoder->GetQueryResult();
	}
	g_beOsClib.snprintf(command, sizeof(command), "GetBox path /moov/trak:%d/mdia/minf/stbl/stss", m_index);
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

	g_beOsClib.memset(language, 0, BE_ISOBMF_LANGUAGE_SIZE);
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
					g_beOsClib.snprintf(command, sizeof(command),
						"GetBox path /moov/trak:%d/mdia/minf/stbl/stsd/avc1:%d", m_index, index - 1);
					if (m_decoder->Query(command) == 1) {
						m_sampleEntry = m_decoder->GetQueryResult();
						g_beOsClib.snprintf(command, sizeof(command),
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
