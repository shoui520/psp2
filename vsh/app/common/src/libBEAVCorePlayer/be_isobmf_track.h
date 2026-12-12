/*
 * A track of an MP4 file as the player's ISOBMF demultiplexer reads it: the boxes of the track's
 * header, media header and sample table, the codec the sample description names, and the
 * cursor of the sample the demultiplexer is at.
 *
 * The class, method and member names are ours: Sony's binary carries none.
 */
#ifndef BE_ISOBMF_TRACK_H
#define BE_ISOBMF_TRACK_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <scetypes.h>
#include "be_isobmf.h"
#include "be_stream_kind.h"

/* The track types: the handler's media kind, refined by the sample description's codec. */
#define BE_ISOBMF_TRACK_VIDEO		0
#define BE_ISOBMF_TRACK_AVC		4
#define BE_ISOBMF_TRACK_AUDIO		10000
#define BE_ISOBMF_TRACK_AC3		10001
#define BE_ISOBMF_TRACK_MPEG1_AUDIO	10005
#define BE_ISOBMF_TRACK_MPEG2_AUDIO	10006
#define BE_ISOBMF_TRACK_AAC		10008
#define BE_ISOBMF_TRACK_EAC3		10010
#define BE_ISOBMF_TRACK_TEXT		30000

/* The player parameter that lets a track switch between its sample descriptions (a flag of 1). */
#define BE_ISOBMF_TRACK_SAMPLE_ENTRY_PARAM	27

/* A track's clean aperture (clap), as numerator and denominator pairs. */
typedef struct BeIsobmfCleanAperture {
	SceUInt32 widthN;
	SceUInt32 widthD;
	SceUInt32 heightN;
	SceUInt32 heightD;
	SceUInt32 horizOffN;
	SceUInt32 horizOffD;
	SceUInt32 vertOffN;
	SceUInt32 vertOffD;
} BeIsobmfCleanAperture;

/* A track's pixel aspect ratio (pasp). */
typedef struct BeIsobmfPixelAspect {
	SceUInt32 hSpacing;
	SceUInt32 vSpacing;
} BeIsobmfPixelAspect;

/* An entry of a sample-to-chunk (stsc) table. */
typedef struct BeIsobmfSampleToChunkEntry {
	SceUInt32 firstChunk;
	SceUInt32 samplesPerChunk;
	SceUInt32 sampleDescriptionIndex;	/* from 1 */
} BeIsobmfSampleToChunkEntry;

/* An entry of a decoding time (stts) table. */
typedef struct BeIsobmfTimeToSampleEntry {
	SceUInt32 sampleCount;
	SceUInt32 sampleDelta;
} BeIsobmfTimeToSampleEntry;

/* An entry of a composition offset (ctts) table. */
typedef struct BeIsobmfCompositionOffsetEntry {
	SceUInt32 sampleCount;
	SceInt32 sampleOffset;
} BeIsobmfCompositionOffsetEntry;

/* The entries of a sample table box; an entry outside the table is a null one. */
template <typename T> struct BeIsobmfTable {
	const T *entries;
	int count;

	const T *Get(int index) const
	{
		if (entries != 0 && index >= 0 && index < count)
			return &entries[index];
		return 0;
	}
};

typedef BeIsobmfTable<BeIsobmfTimeToSampleEntry> BeIsobmfTimeToSample;
typedef BeIsobmfTable<BeIsobmfCompositionOffsetEntry> BeIsobmfCompositionOffsets;
typedef BeIsobmfTable<SceUInt32> BeIsobmfSyncSamples;
typedef BeIsobmfTable<BeIsobmfSampleToChunkEntry> BeIsobmfSampleToChunk;

/* A track's chunk offsets, as its stco or co64 box holds them. */
typedef struct BeIsobmfChunkOffsets {
	BeIsobmfChunkOffsets()
	{
		entries = 0;
		count = 0;
		is64 = false;
	}

	const void *entries;
	int count;
	bool is64;
} BeIsobmfChunkOffsets;

/* What the demultiplexer passes on of the sample a track's cursor is at. */
typedef struct BeIsobmfSampleInfo {
	int sample;
	SceUInt64 offset;
	SceUInt32 size;
	SceUInt32 reserved;
	SceUInt64 dts;			/* 33 bits at 90 kHz */
	SceUInt64 pts;
	bool sync;
	bool first;			/* the first (sync) sample */
	bool last;			/* the last (sync) sample */
	bool valid;
} BeIsobmfSampleInfo;

/* The size of a language code: three letters and their terminator. */
#define BE_ISOBMF_LANGUAGE_SIZE		4

/* The size of the box query commands. */
#define BE_ISOBMF_COMMAND_SIZE		256

/* The esds objectTypeIndication values of the audio codecs. */
#define BE_ISOBMF_OTI_MPEG4_AUDIO	0x40
#define BE_ISOBMF_OTI_MPEG2_AAC_MAIN	0x66
#define BE_ISOBMF_OTI_MPEG2_AAC_LC	0x67
#define BE_ISOBMF_OTI_MPEG2_AAC_SSR	0x68
#define BE_ISOBMF_OTI_MPEG2_AUDIO	0x69
#define BE_ISOBMF_OTI_MPEG1_AUDIO	0x6b

/* The data reference flag of media in the same file. */
#define BE_ISOBMF_DATA_SELF_CONTAINED	1

/* The demultiplexer's position in a track's sample table. */
typedef struct BeIsobmfSampleCursor {
	int sample;			/* the sample's index */
	int timeEntry;			/* the decoding time (stts) entry and the sample in it */
	int timeEntrySample;
	int offsetEntry;		/* the composition offset (ctts) entry and the sample in it */
	int offsetEntrySample;
	int syncEntry;			/* the sync sample (stss) entry at or before the sample */
	int chunkEntry;			/* the sample-to-chunk (stsc) entry the chunk is in */
	int chunkSample;		/* the sample in the chunk */
	int chunk;			/* the chunk, from 1 */
	SceUInt64 offset;		/* the sample's file offset and size */
	SceUInt32 size;
	SceUInt64 decodeTime;		/* in the media's time scale */
	SceUInt64 compositionTime;
	bool sync;
} BeIsobmfSampleCursor;

/* Copies a cursor's members, up to its sync flag. */
static inline void beIsobmfCopySampleCursor(BeIsobmfSampleCursor *destination, const BeIsobmfSampleCursor *source)
{
	memcpy(destination, source, offsetof(BeIsobmfSampleCursor, sync) + sizeof(source->sync));
}

/* A track's sample sizes, as its stsz or stz2 box holds them. */
typedef struct BeIsobmfSampleSizes {
	const uint8_t *entries;		/* the table, or constantSize when that is set */
	int count;
	uint8_t fieldSize;		/* bits per entry: 4, 8, 16 or 32 */
	SceUInt32 constantSize;		/* every sample's size; 0 when they differ */
} BeIsobmfSampleSizes;

static inline void beIsobmfGetSampleSizes(IsoBox *box, BeIsobmfSampleSizes *sizes)
{
	sizes->entries = 0;
	sizes->count = 0;
	sizes->fieldSize = 0;
	sizes->constantSize = 0;
	if (box == 0)
		return;
	switch (SceBeisobmf_18B99048(box)) {
	case BE_ISOBMF_BOX_STSZ:
		sizes->constantSize = *(SceUInt32 *)SceBeisobmf_B0208E0C(box, "sample_size");
		sizes->fieldSize = 32;
		sizes->count = *(SceUInt32 *)SceBeisobmf_B0208E0C(box, "sample_count");
		if (sizes->constantSize != 0)
			sizes->entries = (const uint8_t *)&sizes->constantSize;
		else if (SceBeisobmf_B0208E0C(box, "Struct_entry_size") != 0)
			sizes->entries = (const uint8_t *)SceBeisobmf_B0208E0C(box, "Struct_entry_size");
		break;
	case BE_ISOBMF_BOX_STZ2:
		sizes->constantSize = 0;
		sizes->fieldSize = *(uint8_t *)SceBeisobmf_B0208E0C(box, "field_size");
		sizes->count = *(SceUInt32 *)SceBeisobmf_B0208E0C(box, "sample_count");
		sizes->entries = (const uint8_t *)SceBeisobmf_B0208E0C(box, "Struct_entry_size");
		break;
	}
}

/* The sample's size; a 4-bit entry keeps its nibble in place (the high one unshifted). */
static inline SceUInt32 beIsobmfGetSampleSize(const BeIsobmfSampleSizes *sizes, int sample)
{
	if (sample < 0 || sample >= sizes->count || sizes->entries == 0)
		return 0;
	switch (sizes->fieldSize) {
	case 4:
		return sizes->entries[sample / 2] & (sample % 2 == 0 ? 0xf0 : 0x0f);
	case 8:
		return sizes->entries[sample];
	case 16:
		return ((const uint16_t *)sizes->entries)[sample];
	case 32:
		if (sizes->constantSize != 0)
			return sizes->constantSize;
		return ((const SceUInt32 *)sizes->entries)[sample];
	default:
		return 0;
	}
}

static inline void beIsobmfGetTimeToSample(IsoBox *box, BeIsobmfTimeToSample *table)
{
	table->entries = 0;
	table->count = 0;
	if (box != 0 && SceBeisobmf_18B99048(box) == BE_ISOBMF_BOX_STTS) {
		table->count = *(int *)SceBeisobmf_B0208E0C(box, "entry_count");
		table->entries = (const BeIsobmfTimeToSampleEntry *)SceBeisobmf_B0208E0C(box, "Struct_sample_count");
	}
}

static inline void beIsobmfGetCompositionOffsets(IsoBox *box, BeIsobmfCompositionOffsets *table)
{
	table->entries = 0;
	table->count = 0;
	if (box != 0 && SceBeisobmf_18B99048(box) == BE_ISOBMF_BOX_CTTS) {
		table->count = *(int *)SceBeisobmf_B0208E0C(box, "entry_count");
		table->entries = (const BeIsobmfCompositionOffsetEntry *)SceBeisobmf_B0208E0C(box, "Struct_sample_count");
	}
}

static inline void beIsobmfGetSyncSamples(IsoBox *box, BeIsobmfSyncSamples *table)
{
	table->entries = 0;
	table->count = 0;
	if (box != 0 && SceBeisobmf_18B99048(box) == BE_ISOBMF_BOX_STSS) {
		table->count = *(int *)SceBeisobmf_B0208E0C(box, "entry_count");
		table->entries = (const SceUInt32 *)SceBeisobmf_B0208E0C(box, "Struct_sample_number");
	}
}

static inline void beIsobmfGetSampleToChunk(IsoBox *box, BeIsobmfSampleToChunk *table)
{
	table->entries = 0;
	table->count = 0;
	if (box != 0 && SceBeisobmf_18B99048(box) == BE_ISOBMF_BOX_STSC) {
		table->count = *(int *)SceBeisobmf_B0208E0C(box, "entry_count");
		table->entries = (const BeIsobmfSampleToChunkEntry *)SceBeisobmf_B0208E0C(box, "Struct_first_chunk");
	}
}

static inline void beIsobmfGetChunkOffsets(IsoBox *box, BeIsobmfChunkOffsets *offsets)
{
	offsets->entries = 0;
	offsets->count = 0;
	offsets->is64 = false;
	if (box == 0)
		return;
	switch (SceBeisobmf_18B99048(box)) {
	case BE_ISOBMF_BOX_CO64:
		offsets->is64 = true;
		/* fall through */
	case BE_ISOBMF_BOX_STCO:
		offsets->count = *(int *)SceBeisobmf_B0208E0C(box, "entry_count");
		offsets->entries = SceBeisobmf_B0208E0C(box, "Struct_chunk_offset");
		break;
	}
}

/* The file offset of chunk index (from 0); 0 outside the table. */
static inline SceUInt64 beIsobmfGetChunkOffset(const BeIsobmfChunkOffsets *offsets, int index)
{
	if (index < 0 || index >= offsets->count || offsets->entries == 0)
		return 0;
	if (offsets->is64)
		return ((const SceUInt64 *)offsets->entries)[index];
	return ((const SceUInt32 *)offsets->entries)[index];
}

/* The entry of a sample-to-chunk box a cursor is in; 0 when the box or the entry is missing. */
static inline const BeIsobmfSampleToChunkEntry *beIsobmfGetSampleToChunkEntry(IsoBox *box,
	const BeIsobmfSampleCursor *cursor)
{
	const BeIsobmfSampleToChunkEntry *entries;
	int count;

	if (box == 0 || SceBeisobmf_18B99048(box) != BE_ISOBMF_BOX_STSC)
		return 0;
	count = *(int *)SceBeisobmf_B0208E0C(box, "entry_count");
	entries = (const BeIsobmfSampleToChunkEntry *)SceBeisobmf_B0208E0C(box, "Struct_first_chunk");
	if (entries == 0 || cursor->chunkEntry < 0 || cursor->chunkEntry >= count)
		return 0;
	return &entries[cursor->chunkEntry];
}

/* Whether a track type is a video one: the video codecs, or a kind the stream-kind hook knows. */
static inline bool beIsobmfIsVideoTrack(int type)
{
	switch (type) {
	case 1:		/* the video codecs before AVC */
	case 2:
	case 3:
	case BE_ISOBMF_TRACK_AVC:
		return true;
	default:
		return g_beIsSourceStreamKind != 0 && g_beIsSourceStreamKind(type);
	}
}

/* Whether a track of type is an audio track. */
static inline bool beIsobmfIsAudioTrack(int type)
{
	switch (type) {
	case 10001:
	case 10002:
	case 10003:
	case 10004:
	case 10005:
	case 10006:
	case 10007:
	case 10008:
	case 10009:
	case 10010:
	case 10011:
		return true;
	default:
		return g_beIsDemuxStreamKind != 0 && g_beIsDemuxStreamKind(type);
	}
}

class BeIsobmfTrack {
public:
	BeIsobmfTrack();
	virtual ~BeIsobmfTrack();

	/* Forgets the track. */
	void Reset();
	/* Reads track index's boxes through decoder; false (and a reset track) when one is missing. */
	bool Init(BeIsobmfDecoder *decoder, int index);

	/* The track header's track_ID; 0 without a track header. */
	int GetTrackId();
	/* The track header's width and height in pixels. */
	bool GetTrackSize(float *width, float *height);
	/* The track header's volume (1.0 for full); 0 without a track header. */
	float GetVolume();
	/* The media header's language as three lower-case letters. */
	bool GetLanguage(char *language);
	/* The video sample entry's clean aperture. */
	bool GetCleanAperture(BeIsobmfCleanAperture *aperture);
	/* The video sample entry's pixel aspect ratio. */
	bool GetPixelAspect(BeIsobmfPixelAspect *aspect);
	/* The video sample entry's width and height in pixels. */
	bool GetVideoSize(uint16_t *width, uint16_t *height);
	/* Moves to the avc1 sample description the current chunk names; false when it stays. */
	bool UpdateSampleEntry();
	/* The number of samples the sample size box counts. */
	int GetSampleCount();
	/* BE_ISOBMF_TRACK_* */
	int GetType()
	{
		return m_type;
	}
	/* The largest sample's size in bytes. */
	SceUInt32 GetMaxSampleSize()
	{
		return m_maxSampleSize;
	}
	/* The avcC or esds box of the current sample description. */
	IsoBox *GetDecoderConfig()
	{
		return m_decoderConfig;
	}
	/* The stco or co64 box. */
	IsoBox *GetChunkOffsetBox()
	{
		return m_chunkOffset;
	}
	/* Moves the cursor to sample (from 0). */
	bool SetSample(int sample);
	/* The sample whose composition time is the last one at or before timeUs (or the sync sample
	   before it), and that time in microseconds; -1 past the track's end. */
	int FindSample(SceUInt64 timeUs, SceUInt64 *foundUs, bool sync);
	/* The file offset and size of sample. */
	bool GetSampleLocation(int sample, SceUInt64 *offset, SceUInt32 *size);
	/* What the demultiplexer passes on of the cursor's sample; first and last are of the sync
	   samples when sync is set. */
	bool GetSampleInfo(BeIsobmfSampleInfo *info, bool sync);
	/* Moves the cursor to the next sample, or the next sync sample. */
	bool NextSample(bool sync);
	/* Moves the cursor to the previous sample, or the previous sync sample. */
	bool PrevSample(bool sync);
	/* The end of the data the track needs in the file to play to timeUs; size when the time is
	   past the track's end, -1 without a sample table. */
	SceInt64 GetDataSizeForTime(SceUInt64 timeUs, SceInt64 size);
	/* The time in microseconds the track can play to with the file's first size bytes. */
	SceInt64 GetTimeForDataSize(SceUInt64 size);

private:
	BeIsobmfDecoder *m_decoder;
	int m_index;			/* the track's index in the movie, -1 when unset */
	int m_type;			/* BE_ISOBMF_TRACK_* */
	BeIsobmfSampleCursor m_cursor;
	SceUInt32 m_timescale;
	SceUInt64 m_duration;
	SceUInt32 m_maxSampleSize;
	int m_sampleEntryIndex;		/* the sample description the decoder configuration is of */
	IsoBox *m_trackHeader;		/* tkhd */
	IsoBox *m_mediaHeader;		/* mdhd */
	IsoBox *m_sampleDescription;	/* stsd */
	IsoBox *m_timeToSample;		/* stts */
	IsoBox *m_compositionOffset;	/* ctts */
	IsoBox *m_syncSample;		/* stss */
	IsoBox *m_sampleSize;		/* stsz or stz2 */
	IsoBox *m_sampleToChunk;	/* stsc */
	IsoBox *m_chunkOffset;		/* stco or co64 */
	IsoBox *m_sampleEntry;		/* avc1, mp4a, ac-3 or ec-3 */
	IsoBox *m_decoderConfig;	/* avcC or esds */
};

#endif
