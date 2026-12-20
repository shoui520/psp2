#include <stdint.h>
#include <stddef.h>

extern void sndxMemZero(void *dst, unsigned int size);
extern int sndxStrLen(const char *str);
extern void sndxStrCopyN(char *dst, unsigned int dstSize, const char *src);
extern void sndxSortArray(void *base, unsigned int count, unsigned int elemSize,
			  int (*cmp)(const void *, const void *));

typedef struct SndxBuilderWriter {
	unsigned int m_written;
	uint8_t *m_cursor;
	unsigned int m_capacity;
} SndxBuilderWriter;

typedef struct SndxBuilderPatch {
	uint8_t *m_addr;
	int m_width;
} SndxBuilderPatch;

typedef struct SndxOptSend {
	uint32_t m_bus;
	uint32_t m_index;
	float m_pitch;
	float m_gainA;
	float m_gainB;
} SndxOptSend;

typedef struct SndxOptFilter {
	uint32_t m_type;
	uint32_t m_mode;
	float m_freq;
	float m_q;
	float m_gain;
} SndxOptFilter;

typedef struct SndxOptEq {
	uint32_t m_band;
	uint32_t m_type;
	float m_gain;
} SndxOptEq;

typedef struct SndxOptMarker {
	const char *m_name;
	uint32_t m_pos;
	uint32_t m_len;
} SndxOptMarker;

typedef struct SndxOptLoop {
	float m_start;
	float m_end;
} SndxOptLoop;

typedef struct SndxOptPan {
	uint32_t m_p0;
	uint32_t m_p1;
	uint32_t m_p2;
	uint32_t m_p3;
} SndxOptPan;

typedef struct SndxOptBag {
	unsigned int m_sendCount;
	const SndxOptSend *m_sends;
	unsigned int m_filterCount;
	const SndxOptFilter *m_filters;
	unsigned int m_eqCount;
	const SndxOptEq *m_eqs;
	unsigned int m_markerCount;
	const SndxOptMarker *m_markers;
	unsigned int m_tagCount;
	const uint32_t *m_tags;
	const SndxOptLoop *m_loop;
	const SndxOptPan *m_pan;
	uint32_t m_category;
	uint32_t m_priority;
	const char *m_name;
} SndxOptBag;

typedef struct SndxBuildWave {
	uint32_t m_flags;
	uint32_t m_format;
	uint32_t m_channels;
	float m_sampleRate;
	uint32_t m_loopStart;
	float m_volume;
	float m_pitch;
	uint32_t m_loopEnd;
	uint32_t m_samples;
	uint32_t m_frameSize;
	const void *m_data;
	uint32_t m_dataSize;
	uint32_t m_sendCount;
	const char *m_name;
	const SndxOptSend *m_sends;
	unsigned int m_filterCount;
	const SndxOptFilter *m_filters;
	unsigned int m_eqCount;
	const SndxOptEq *m_eqs;
	unsigned int m_markerCount;
	const SndxOptMarker *m_markers;
	unsigned int m_tagCount;
	const uint32_t *m_tags;
	const SndxOptLoop *m_loop;
	const SndxOptPan *m_pan;
} SndxBuildWave;

typedef struct SndxBuildSeq {
	uint32_t m_flags;
	uint32_t m_type;
	uint32_t m_tempo;
	float m_volume;
	float m_pitch;
	const void *m_data;
	uint32_t m_dataSize;
	const SndxOptLoop *m_loop;
	const SndxOptPan *m_pan;
} SndxBuildSeq;

typedef struct SndxBuildReq {
	uint32_t m_flags;
	const char *m_name;
	uint32_t m_toneId;
	uint32_t m_subId;
	uint32_t m_paramA;
	uint32_t m_mode;
	uint32_t m_refId;
	float m_volume;
	uint32_t m_paramB;
} SndxBuildReq;

typedef struct SndxBuildZone {
	uint32_t m_flags;
	uint32_t m_keyLow;
	uint32_t m_keyHigh;
	uint32_t m_velLow;
	uint32_t m_velHigh;
	int m_basePitch;
	float m_finePitch;
	uint32_t m_waveIdx;
	uint32_t m_param;
} SndxBuildZone;

typedef struct SndxBuildSplit {
	uint32_t m_id;
	unsigned int m_zoneCount;
	const SndxBuildZone *m_zones;
} SndxBuildSplit;

typedef struct SndxBuildTone {
	unsigned int m_splitCount;
	const SndxBuildSplit *m_splits;
} SndxBuildTone;

typedef struct SndxBuildBank {
	const char *m_name;
	unsigned int m_waveCount;
	const SndxBuildWave *m_waves;
	unsigned int m_seqCount;
	const SndxBuildSeq *m_seqs;
	unsigned int m_reqCount;
	const SndxBuildReq *m_reqs;
	unsigned int m_toneCount;
	const SndxBuildTone *m_tones;
} SndxBuildBank;

typedef struct SndxNameEntry {
	uint8_t *m_strAddr;
	uint32_t m_hash;
	uint32_t m_index;
} SndxNameEntry;

/* 0x810a2054 */
static void sndxBuilderWriteU32(SndxBuilderWriter *w, uint32_t val)
{
	uint8_t buf[4];
	unsigned int next = w->m_written + 4u;
	buf[0] = (uint8_t)(val & 0xFFu);
	buf[1] = (uint8_t)((val >> 8) & 0xFFu);
	buf[2] = (uint8_t)((val >> 16) & 0xFFu);
	buf[3] = (uint8_t)((val >> 24) & 0xFFu);
	w->m_written = next;
	if (w->m_cursor != NULL && w->m_capacity >= next) {
		for (int i = 0; i < 4; ++i)
			*w->m_cursor++ = buf[i];
	}
}

/* 0x810a208c */
/* 0x810a208c */
__attribute__((noinline))
static void sndxBuilderWriteU8(SndxBuilderWriter *w, uint8_t val)
{
	unsigned int next = w->m_written + 1u;
	w->m_written = next;
	if (w->m_cursor != NULL && w->m_capacity >= next)
		*w->m_cursor++ = val;
}

/* 0x810a20a8 */
static void sndxBuilderWriteZero(SndxBuilderWriter *w, unsigned int count)
{
	unsigned int next = w->m_written + count;
	w->m_written = next;
	if (w->m_cursor != NULL && w->m_capacity >= next) {
		for (unsigned int i = 0; i < count; ++i)
			*w->m_cursor++ = 0u;
	}
}

/* 0x810a2102 */
static void sndxBuilderWriteBytes(SndxBuilderWriter *w, const void *src, unsigned int count)
{
	const uint8_t *bytes = (const uint8_t *)src;
	unsigned int next = w->m_written + count;
	w->m_written = next;
	if (w->m_cursor != NULL && w->m_capacity >= next) {
		for (unsigned int i = 0; i < count; ++i)
			*w->m_cursor++ = *bytes++;
	}
}

/* 0x810a213e */
static void sndxBuilderPatchUInt(const SndxBuilderPatch *patch, uint32_t val)
{
	if (patch->m_addr == NULL)
		return;
	if (patch->m_width == 4) {
		patch->m_addr[0] = (uint8_t)(val & 0xFFu);
		patch->m_addr[1] = (uint8_t)((val >> 8) & 0xFFu);
		patch->m_addr[2] = (uint8_t)((val >> 16) & 0xFFu);
		patch->m_addr[3] = (uint8_t)((val >> 24) & 0xFFu);
	} else if (patch->m_width > 0) {
		patch->m_addr[0] = (uint8_t)(val & 0xFFu);
		if (patch->m_width > 1)
			patch->m_addr[1] = (uint8_t)((val >> 8) & 0xFFu);
	}
}

/* 0x810a2188 */
static int sndxBuilderHasOptions(const SndxOptBag *opt)
{
	if ((opt->m_sends != NULL && opt->m_sendCount != 0u) ||
	    (opt->m_filters != NULL && opt->m_filterCount != 0u) ||
	    (opt->m_eqs != NULL && opt->m_eqCount != 0u) ||
	    (opt->m_markers != NULL && opt->m_markerCount != 0u) ||
	    (opt->m_tags != NULL && opt->m_tagCount != 0u) ||
	    opt->m_loop != NULL ||
	    opt->m_pan != NULL ||
	    opt->m_category != 0u ||
	    opt->m_priority != 0u)
		return 1;
	if (opt->m_name != NULL && opt->m_name[0] != '\0')
		return 1;
	return 0;
}

/* 0x810a21f2 */
static void sndxBuilderWriteU16(SndxBuilderWriter *w, uint16_t val)
{
	uint8_t buf[2];
	unsigned int next = w->m_written + 2u;
	buf[0] = (uint8_t)(val & 0xFFu);
	buf[1] = (uint8_t)((val >> 8) & 0xFFu);
	w->m_written = next;
	if (w->m_cursor != NULL && w->m_capacity >= next) {
		*w->m_cursor++ = buf[0];
		*w->m_cursor++ = buf[1];
	}
}

/* 0x810a222c */
static int sndxBuilderWriteOptions(SndxBuilderWriter *w, const SndxOptBag *opt)
{
	SndxBuilderPatch sizePatch;
	SndxBuilderPatch markerPatch;
	SndxBuilderPatch namePatch;
	sndxMemZero(&sizePatch, sizeof(sizePatch));
	sndxMemZero(&markerPatch, sizeof(markerPatch));
	sndxMemZero(&namePatch, sizeof(namePatch));

	if (opt->m_sends != NULL && opt->m_sendCount != 0u) {
		sndxBuilderWriteU8(w, 0u);
		sndxBuilderWriteU8(w, (uint8_t)opt->m_sendCount);
		sizePatch.m_addr = w->m_cursor;
		sizePatch.m_width = 2;
		sndxBuilderWriteZero(w, 2u);
		for (unsigned int i = 0; i < opt->m_sendCount; ++i) {
			const SndxOptSend *s = &opt->m_sends[i];
			sndxBuilderWriteU8(w, (uint8_t)s->m_bus);
			sndxBuilderWriteU8(w, (uint8_t)s->m_index);
			sndxBuilderWriteU16(w, (uint16_t)(int)(s->m_pitch * 4096.0f));
			sndxBuilderWriteU16(w, (uint16_t)(int)(s->m_gainA * 16384.0f));
			sndxBuilderWriteU16(w, (uint16_t)(int)(s->m_gainB * 16384.0f));
			sndxBuilderWriteU16(w, 0u);
			sndxBuilderWriteU16(w, 0u);
		}
		sndxBuilderPatchUInt(&sizePatch, (uint32_t)(w->m_cursor - sizePatch.m_addr));
	}

	if (opt->m_filters != NULL && opt->m_filterCount != 0u) {
		sndxBuilderWriteU8(w, 2u);
		sndxBuilderWriteU8(w, (uint8_t)opt->m_filterCount);
		sizePatch.m_addr = w->m_cursor;
		sizePatch.m_width = 2;
		sndxBuilderWriteZero(w, 2u);
		for (unsigned int i = 0; i < opt->m_filterCount; ++i) {
			const SndxOptFilter *f = &opt->m_filters[i];
			sndxBuilderWriteU8(w, (uint8_t)f->m_type);
			sndxBuilderWriteU8(w, (uint8_t)f->m_mode);
			sndxBuilderWriteU16(w, (uint16_t)(unsigned int)f->m_freq);
			sndxBuilderWriteU16(w, (uint16_t)(int)(f->m_q * 16384.0f));
			sndxBuilderWriteU16(w, (uint16_t)(int)(f->m_gain * 4096.0f));
		}
		sndxBuilderPatchUInt(&sizePatch, (uint32_t)(w->m_cursor - sizePatch.m_addr));
	}

	if (opt->m_eqs != NULL && opt->m_eqCount != 0u) {
		sndxBuilderWriteU8(w, 3u);
		sndxBuilderWriteU8(w, (uint8_t)opt->m_eqCount);
		sizePatch.m_addr = w->m_cursor;
		sizePatch.m_width = 2;
		sndxBuilderWriteZero(w, 2u);
		for (unsigned int i = 0; i < opt->m_eqCount; ++i) {
			const SndxOptEq *e = &opt->m_eqs[i];
			sndxBuilderWriteU8(w, (uint8_t)e->m_band);
			sndxBuilderWriteU8(w, (uint8_t)e->m_type);
			sndxBuilderWriteU16(w, (uint16_t)(int)(e->m_gain * 16384.0f));
		}
		sndxBuilderPatchUInt(&sizePatch, (uint32_t)(w->m_cursor - sizePatch.m_addr));
	}

	if (opt->m_markers != NULL && opt->m_markerCount != 0u) {
		sndxBuilderWriteU8(w, 4u);
		sndxBuilderWriteU8(w, 0u);
		sizePatch.m_addr = w->m_cursor;
		sizePatch.m_width = 2;
		sndxBuilderWriteZero(w, 2u);
		sndxBuilderWriteU32(w, opt->m_markerCount);
		markerPatch.m_addr = w->m_cursor;
		markerPatch.m_width = 4;
		sndxBuilderWriteZero(w, 4u);
		sndxBuilderPatchUInt(&sizePatch, (uint32_t)(w->m_cursor - sizePatch.m_addr));
	}

	if (opt->m_tags != NULL && opt->m_tagCount != 0u) {
		sndxBuilderWriteU8(w, 10u);
		sndxBuilderWriteU8(w, (uint8_t)opt->m_tagCount);
		sizePatch.m_addr = w->m_cursor;
		sizePatch.m_width = 2;
		sndxBuilderWriteZero(w, 2u);
		for (unsigned int i = 0; i < opt->m_tagCount; ++i)
			sndxBuilderWriteU32(w, opt->m_tags[i]);
		sndxBuilderPatchUInt(&sizePatch, (uint32_t)(w->m_cursor - sizePatch.m_addr));
	}

	if (opt->m_loop != NULL) {
		sndxBuilderWriteU8(w, 5u);
		sndxBuilderWriteU8(w, 0u);
		sizePatch.m_addr = w->m_cursor;
		sizePatch.m_width = 2;
		sndxBuilderWriteZero(w, 2u);
		sndxBuilderWriteU16(w, (uint16_t)(int)(opt->m_loop->m_start * 128.0f));
		sndxBuilderWriteU16(w, (uint16_t)(int)(opt->m_loop->m_end * 128.0f));
		sndxBuilderPatchUInt(&sizePatch, (uint32_t)(w->m_cursor - sizePatch.m_addr));
	}

	if (opt->m_pan != NULL) {
		sndxBuilderWriteU8(w, 6u);
		sndxBuilderWriteU8(w, 0u);
		sizePatch.m_addr = w->m_cursor;
		sizePatch.m_width = 2;
		sndxBuilderWriteZero(w, 2u);
		sndxBuilderWriteU8(w, (uint8_t)opt->m_pan->m_p0);
		sndxBuilderWriteU8(w, (uint8_t)opt->m_pan->m_p1);
		sndxBuilderWriteU8(w, (uint8_t)opt->m_pan->m_p2);
		sndxBuilderWriteU8(w, (uint8_t)opt->m_pan->m_p3);
		sndxBuilderPatchUInt(&sizePatch, (uint32_t)(w->m_cursor - sizePatch.m_addr));
	}

	if (opt->m_category != 0u) {
		sndxBuilderWriteU8(w, 8u);
		sndxBuilderWriteU8(w, 0u);
		sizePatch.m_addr = w->m_cursor;
		sizePatch.m_width = 2;
		sndxBuilderWriteZero(w, 2u);
		sndxBuilderWriteU32(w, opt->m_category);
		sndxBuilderPatchUInt(&sizePatch, (uint32_t)(w->m_cursor - sizePatch.m_addr));
	}

	if (opt->m_priority != 0u) {
		sndxBuilderWriteU8(w, 7u);
		sndxBuilderWriteU8(w, 0u);
		sizePatch.m_addr = w->m_cursor;
		sizePatch.m_width = 2;
		sndxBuilderWriteZero(w, 2u);
		sndxBuilderWriteU8(w, (uint8_t)opt->m_priority);
		sndxBuilderWriteU8(w, 0u);
		sndxBuilderWriteU8(w, 1u);
		sndxBuilderWriteU8(w, 2u);
		sndxBuilderPatchUInt(&sizePatch, (uint32_t)(w->m_cursor - sizePatch.m_addr));
	}

	if (opt->m_name != NULL && opt->m_name[0] != '\0') {
		sndxBuilderWriteU8(w, 9u);
		sndxBuilderWriteU8(w, 0u);
		sizePatch.m_addr = w->m_cursor;
		sizePatch.m_width = 2;
		sndxBuilderWriteZero(w, 2u);
		namePatch.m_addr = w->m_cursor;
		namePatch.m_width = 4;
		sndxBuilderWriteZero(w, 4u);
		sndxBuilderPatchUInt(&sizePatch, (uint32_t)(w->m_cursor - sizePatch.m_addr));
	}

	sndxBuilderPatchUInt(&sizePatch, (uint32_t)(w->m_cursor - sizePatch.m_addr));

	if (opt->m_markers != NULL && opt->m_markerCount != 0u) {
		SndxBuilderPatch mStrPatches[opt->m_markerCount];
		sndxBuilderPatchUInt(&markerPatch, (uint32_t)(w->m_cursor - markerPatch.m_addr));
		for (unsigned int i = 0; i < opt->m_markerCount; ++i) {
			sndxBuilderWriteU32(w, opt->m_markers[i].m_pos);
			sndxBuilderWriteU32(w, opt->m_markers[i].m_len);
			mStrPatches[i].m_addr = w->m_cursor;
			mStrPatches[i].m_width = 4;
			sndxBuilderWriteZero(w, 4u);
		}
		for (unsigned int i = 0; i < opt->m_markerCount; ++i) {
			if (opt->m_markers[i].m_name != NULL && opt->m_markers[i].m_name[0] != '\0') {
				sndxBuilderPatchUInt(&mStrPatches[i],
						     (uint32_t)(w->m_cursor - mStrPatches[i].m_addr));
				sndxBuilderWriteBytes(w, opt->m_markers[i].m_name,
						      (unsigned int)sndxStrLen(opt->m_markers[i].m_name) + 1u);
			}
		}
		sndxBuilderWriteZero(w, ((w->m_written + 3u) & ~3u) - w->m_written);
	}

	if (opt->m_name != NULL && opt->m_name[0] != '\0') {
		sndxBuilderPatchUInt(&namePatch, (uint32_t)(w->m_cursor - namePatch.m_addr));
		sndxBuilderWriteBytes(w, opt->m_name, (unsigned int)sndxStrLen(opt->m_name) + 1u);
		sndxBuilderWriteZero(w, ((w->m_written + 3u) & ~3u) - w->m_written);
	}

	return 0;
}

/* 0x810a418c */
static int sndxBuilderCmpNameHash(const void *lhs, const void *rhs)
{
	const SndxNameEntry *a = (const SndxNameEntry *)lhs;
	const SndxNameEntry *b = (const SndxNameEntry *)rhs;
	if (a->m_hash < b->m_hash)
		return -1;
	if (a->m_hash > b->m_hash)
		return 1;
	return 0;
}

/* 0x810a328e */
static int sndxBuilderPack(const SndxBuildBank *bank, uint8_t *sxdBuf, unsigned int sxdSize,
			   uint8_t *bodyBuf, unsigned int bodySize,
			   unsigned int *outSxdSize, unsigned int *outBodySize)
{
	SndxBuilderWriter hdrW;
	SndxBuilderWriter bodyW;
	SndxBuilderPatch sxdSizePatch;
	SndxBuilderPatch bodySizePatch;
	SndxBuilderPatch chunkSizePatch;
	SndxBuilderPatch wavePatches[bank->m_waveCount ? bank->m_waveCount : 1u];
	uint8_t magicPad[16];
	char nameBuf[64];

	if (outSxdSize != NULL)
		*outSxdSize = 0u;
	if (outBodySize != NULL)
		*outBodySize = 0u;
	if (bank == NULL)
		return -7;

	hdrW.m_written = 0u;
	hdrW.m_cursor = sxdBuf;
	hdrW.m_capacity = sxdSize;
	bodyW.m_written = 0u;
	bodyW.m_cursor = bodyBuf;
	bodyW.m_capacity = bodySize;

	sndxMemZero(magicPad, sizeof(magicPad));
	sndxMemZero(nameBuf, sizeof(nameBuf));
	sndxStrCopyN(nameBuf, sizeof(nameBuf), bank->m_name);

	sndxBuilderWriteU32(&hdrW, 0x46445853u); /* "SXDF" */
	sndxBuilderWriteU8(&hdrW, 18u);
	sndxBuilderWriteU8(&hdrW, 0u);
	sndxBuilderWriteZero(&hdrW, 2u);
	sxdSizePatch.m_addr = hdrW.m_cursor;
	sxdSizePatch.m_width = 4;
	sndxBuilderWriteZero(&hdrW, 4u);
	bodySizePatch.m_addr = hdrW.m_cursor;
	bodySizePatch.m_width = 4;
	sndxBuilderWriteZero(&hdrW, 4u);
	sndxBuilderWriteBytes(&hdrW, magicPad, sizeof(magicPad));
	sndxBuilderWriteBytes(&hdrW, nameBuf, sizeof(nameBuf));

	if (bank->m_waves != NULL && bank->m_waveCount != 0u) {
		sndxBuilderWriteU32(&hdrW, 0x45564157u); /* "WAVE" */
		chunkSizePatch.m_addr = hdrW.m_cursor;
		chunkSizePatch.m_width = 4;
		sndxBuilderWriteZero(&hdrW, 4u);
		sndxBuilderWriteU32(&hdrW, 0u);
		sndxBuilderWriteU32(&hdrW, bank->m_waveCount);
		for (unsigned int i = 0; i < bank->m_waveCount; ++i) {
			wavePatches[i].m_addr = hdrW.m_cursor;
			wavePatches[i].m_width = 4;
			sndxBuilderWriteZero(&hdrW, 4u);
		}
		for (unsigned int i = 0; i < bank->m_waveCount; ++i) {
			const SndxBuildWave *wv = &bank->m_waves[i];
			SndxOptBag opt;
			int hasOpt;
			sndxMemZero(&opt, sizeof(opt));
			opt.m_sendCount = wv->m_sendCount;
			opt.m_sends = wv->m_sends;
			opt.m_filterCount = wv->m_filterCount;
			opt.m_filters = wv->m_filters;
			opt.m_eqCount = wv->m_eqCount;
			opt.m_eqs = wv->m_eqs;
			opt.m_markerCount = wv->m_markerCount;
			opt.m_markers = wv->m_markers;
			opt.m_tagCount = wv->m_tagCount;
			opt.m_tags = wv->m_tags;
			opt.m_loop = wv->m_loop;
			opt.m_pan = wv->m_pan;
			opt.m_name = wv->m_name;
			sndxBuilderPatchUInt(&wavePatches[i], (uint32_t)(hdrW.m_cursor - wavePatches[i].m_addr));
			hasOpt = sndxBuilderHasOptions(&opt) ? 1 : 0;
			sndxBuilderWriteU32(&hdrW, (uint32_t)hasOpt);
			sndxBuilderWriteU8(&hdrW, (uint8_t)wv->m_format);
			sndxBuilderWriteU8(&hdrW, (uint8_t)wv->m_channels);
			sndxBuilderWriteU8( &hdrW, 0u);
			sndxBuilderWriteU8(&hdrW, 0u);
			sndxBuilderWriteU32(&hdrW, (unsigned int)wv->m_sampleRate);
			sndxBuilderWriteU16(&hdrW, (uint16_t)(int)(wv->m_volume * 16384.0f));
			sndxBuilderWriteU16(&hdrW, (uint16_t)(int)(wv->m_pitch * 4096.0f));
			sndxBuilderWriteU32(&hdrW, wv->m_loopStart);
			sndxBuilderWriteU32(&hdrW, wv->m_loopEnd);
			sndxBuilderWriteU32(&hdrW, wv->m_samples);
			sndxBuilderWriteU32(&hdrW, wv->m_frameSize);
			sndxBuilderWriteU32(&hdrW, wv->m_dataSize);
			if ((wv->m_flags & 1u) != 0u) {
				sndxBuilderWriteU32(&hdrW, (uint32_t)((const uint8_t *)wv->m_data - hdrW.m_cursor));
			} else {
				wavePatches[i].m_addr = hdrW.m_cursor;
				wavePatches[i].m_width = 4;
				sndxBuilderWriteZero(&hdrW, 4u);
			}
			if (hasOpt) {
				int err = sndxBuilderWriteOptions(&hdrW, &opt);
				if (err < 0)
					return err;
			}
		}
		sndxBuilderWriteZero(&hdrW, ((hdrW.m_written + 15u) & ~15u) - hdrW.m_written);
		sndxBuilderPatchUInt(&chunkSizePatch, (uint32_t)(hdrW.m_cursor - chunkSizePatch.m_addr - 4));
	}

	if (bank->m_seqs != NULL && bank->m_seqCount != 0u) {
		SndxBuilderPatch seqPatches[bank->m_seqCount];
		sndxBuilderWriteU32(&hdrW, 0x44514553u); /* "SEQD" */
		chunkSizePatch.m_addr = hdrW.m_cursor;
		chunkSizePatch.m_width = 4;
		sndxBuilderWriteZero(&hdrW, 4u);
		sndxBuilderWriteU32(&hdrW, 0u);
		sndxBuilderWriteU32(&hdrW, bank->m_seqCount);
		for (unsigned int i = 0; i < bank->m_seqCount; ++i) {
			seqPatches[i].m_addr = hdrW.m_cursor;
			seqPatches[i].m_width = 4;
			sndxBuilderWriteZero(&hdrW, 4u);
		}
		for (unsigned int i = 0; i < bank->m_seqCount; ++i) {
			const SndxBuildSeq *sq = &bank->m_seqs[i];
			SndxOptBag opt;
			int hasOpt;
			sndxMemZero(&opt, sizeof(opt));
			opt.m_loop = sq->m_loop;
			opt.m_pan = sq->m_pan;
			sndxBuilderPatchUInt(&seqPatches[i], (uint32_t)(hdrW.m_cursor - seqPatches[i].m_addr));
			hasOpt = sndxBuilderHasOptions(&opt) ? 1 : 0;
			sndxBuilderWriteU32(&hdrW, (uint32_t)hasOpt);
			sndxBuilderWriteU8(&hdrW, (uint8_t)sq->m_type);
			sndxBuilderWriteU8(&hdrW, 0u);
			sndxBuilderWriteU16(&hdrW, (uint16_t)sq->m_tempo);
			sndxBuilderWriteU16(&hdrW, (uint16_t)(int)(sq->m_volume * 16384.0f));
			sndxBuilderWriteU16(&hdrW, (uint16_t)(int)(sq->m_pitch * 4096.0f));
			sndxBuilderWriteU32(&hdrW, sq->m_dataSize);
			if ((sq->m_flags & 1u) != 0u) {
				sndxBuilderWriteU32(&hdrW, (uint32_t)((const uint8_t *)sq->m_data - hdrW.m_cursor));
			} else {
				seqPatches[i].m_addr = hdrW.m_cursor;
				seqPatches[i].m_width = 4;
				sndxBuilderWriteZero(&hdrW, 4u);
			}
			if (hasOpt) {
				int err = sndxBuilderWriteOptions(&hdrW, &opt);
				if (err < 0)
					return err;
			}
		}
		for (unsigned int i = 0; i < bank->m_seqCount; ++i) {
			const SndxBuildSeq *sq = &bank->m_seqs[i];
			if (sq->m_data != NULL && sq->m_dataSize != 0u && (sq->m_flags & 1u) == 0u) {
				sndxBuilderPatchUInt(&seqPatches[i], (uint32_t)(hdrW.m_cursor - seqPatches[i].m_addr));
				sndxBuilderWriteBytes(&hdrW, sq->m_data, sq->m_dataSize);
			}
		}
		sndxBuilderWriteZero(&hdrW, ((hdrW.m_written + 15u) & ~15u) - hdrW.m_written);
		sndxBuilderPatchUInt(&chunkSizePatch, (uint32_t)(hdrW.m_cursor - chunkSizePatch.m_addr - 4));
	}

	if (bank->m_reqs != NULL && bank->m_reqCount != 0u) {
		SndxBuilderPatch reqPatches[bank->m_reqCount];
		SndxNameEntry names[bank->m_reqCount];
		unsigned int nameCount = 0u;
		sndxBuilderWriteU32(&hdrW, 0x44514552u); /* "REQD" */
		chunkSizePatch.m_addr = hdrW.m_cursor;
		chunkSizePatch.m_width = 4;
		sndxBuilderWriteZero(&hdrW, 4u);
		sndxBuilderWriteU32(&hdrW, 0u);
		sndxBuilderWriteU32(&hdrW, bank->m_reqCount);
		for (unsigned int i = 0; i < bank->m_reqCount; ++i) {
			reqPatches[i].m_addr = hdrW.m_cursor;
			reqPatches[i].m_width = 4;
			sndxBuilderWriteZero(&hdrW, 4u);
		}
		for (unsigned int i = 0; i < bank->m_reqCount; ++i) {
			const SndxBuildReq *rq = &bank->m_reqs[i];
			sndxBuilderPatchUInt(&reqPatches[i], (uint32_t)(hdrW.m_cursor - reqPatches[i].m_addr));
			sndxBuilderWriteU32(&hdrW, 0u);
			sndxBuilderWriteU8(&hdrW, (uint8_t)rq->m_mode);
			sndxBuilderWriteU8(&hdrW, 0u);
			sndxBuilderWriteU16(&hdrW, (uint16_t)(int)(rq->m_volume * 16384.0f));
			sndxBuilderWriteU32(&hdrW, rq->m_refId);
			reqPatches[i].m_addr = hdrW.m_cursor;
			reqPatches[i].m_width = 4;
			sndxBuilderWriteZero(&hdrW, 4u);
		}
		for (unsigned int i = 0; i < bank->m_reqCount; ++i) {
			const SndxBuildReq *rq = &bank->m_reqs[i];
			if (rq->m_name != NULL && rq->m_name[0] != '\0') {
				uint32_t hash = 0u;
				const char *p = rq->m_name;
				sndxBuilderPatchUInt(&reqPatches[i], (uint32_t)(hdrW.m_cursor - reqPatches[i].m_addr));
				names[nameCount].m_strAddr = hdrW.m_cursor;
				while (*p != '\0')
					hash = hash * 131u + (uint32_t)(signed char)*p++;
				names[nameCount].m_hash = hash;
				names[nameCount].m_index = i;
				++nameCount;
				sndxBuilderWriteBytes(&hdrW, rq->m_name, (unsigned int)sndxStrLen(rq->m_name) + 1u);
			}
		}
		sndxBuilderWriteZero(&hdrW, ((hdrW.m_written + 15u) & ~15u) - hdrW.m_written);
		sndxBuilderPatchUInt(&chunkSizePatch, (uint32_t)(hdrW.m_cursor - chunkSizePatch.m_addr - 4));
		if (nameCount != 0u) {
			sndxBuilderWriteU32(&hdrW, 0x454D414Eu); /* "NAME" */
			chunkSizePatch.m_addr = hdrW.m_cursor;
			chunkSizePatch.m_width = 4;
			sndxBuilderWriteZero(&hdrW, 4u);
			sndxSortArray(names, nameCount, sizeof(SndxNameEntry), sndxBuilderCmpNameHash);
			sndxBuilderWriteU32(&hdrW, 0u);
			sndxBuilderWriteU32(&hdrW, nameCount);
			for (unsigned int i = 0; i < nameCount; ++i) {
				sndxBuilderWriteU32(&hdrW, (uint32_t)(names[i].m_strAddr - hdrW.m_cursor));
				sndxBuilderWriteU32(&hdrW, names[i].m_hash);
				sndxBuilderWriteU32(&hdrW, names[i].m_index);
			}
			sndxBuilderWriteZero(&hdrW, ((hdrW.m_written + 15u) & ~15u) - hdrW.m_written);
			sndxBuilderPatchUInt(&chunkSizePatch, (uint32_t)(hdrW.m_cursor - chunkSizePatch.m_addr - 4));
		}
	}

	if (bank->m_tones != NULL && bank->m_toneCount != 0u) {
		SndxBuilderPatch tonePatches[bank->m_toneCount];
		unsigned int totalSplits = 0u;
		sndxBuilderWriteU32(&hdrW, 0x454E4F54u); /* "TONE" */
		chunkSizePatch.m_addr = hdrW.m_cursor;
		chunkSizePatch.m_width = 4;
		sndxBuilderWriteZero(&hdrW, 4u);
		sndxBuilderWriteU32(&hdrW, 0u);
		sndxBuilderWriteU32(&hdrW, bank->m_toneCount);
		for (unsigned int i = 0; i < bank->m_toneCount; ++i) {
			const SndxBuildTone *t = &bank->m_tones[i];
			uint32_t lo = 0u, hi = 0u;
			if (t->m_splitCount != 0u) {
				lo = t->m_splits[0].m_id;
				hi = lo;
				totalSplits += t->m_splits[0].m_zoneCount;
				for (unsigned int s = 1u; s < t->m_splitCount; ++s) {
					uint32_t id = t->m_splits[s].m_id;
					if (id < lo) lo = id;
					if (id > hi) hi = id;
					totalSplits += t->m_splits[s].m_zoneCount;
				}
			}
			sndxBuilderWriteU32(&hdrW, 0u);
			sndxBuilderWriteU16(&hdrW, (uint16_t)lo);
			sndxBuilderWriteU16(&hdrW, (uint16_t)hi);
			sndxBuilderWriteU16(&hdrW, (uint16_t)t->m_splitCount);
			sndxBuilderWriteU16(&hdrW, 0u);
			tonePatches[i].m_addr = hdrW.m_cursor;
			tonePatches[i].m_width = 4;
			sndxBuilderWriteZero(&hdrW, 4u);
		}
		{
			SndxBuilderPatch splitPatches[totalSplits ? totalSplits : 1u];
			unsigned int spIdx = 0u;
			for (unsigned int i = 0; i < bank->m_toneCount; ++i) {
				const SndxBuildTone *t = &bank->m_tones[i];
				if (t->m_splitCount != 0u) {
					sndxBuilderPatchUInt(&tonePatches[i],
							     (uint32_t)(hdrW.m_cursor - tonePatches[i].m_addr));
					for (unsigned int s = 0; s < t->m_splitCount; ++s) {
						const SndxBuildSplit *sp = &t->m_splits[s];
						uint32_t lo = 0u, hi = 0u;
						if (sp->m_zoneCount != 0u) {
							lo = sp->m_zones[0].m_keyLow;
							hi = sp->m_zones[0].m_keyHigh;
							for (unsigned int z = 1u; z < sp->m_zoneCount; ++z) {
								if (sp->m_zones[z].m_keyLow < lo)
									lo = sp->m_zones[z].m_keyLow;
								if (sp->m_zones[z].m_keyHigh > hi)
									hi = sp->m_zones[z].m_keyHigh;
							}
						}
						sndxBuilderWriteU32(&hdrW, 0u);
						sndxBuilderWriteU16(&hdrW, (uint16_t)sp->m_id);
						sndxBuilderWriteU16(&hdrW, (uint16_t)lo);
						sndxBuilderWriteU16(&hdrW, (uint16_t)hi);
						sndxBuilderWriteU16(&hdrW, (uint16_t)sp->m_zoneCount);
						splitPatches[spIdx].m_addr = hdrW.m_cursor;
						splitPatches[spIdx].m_width = 4;
						sndxBuilderWriteZero(&hdrW, 4u);
						++spIdx;
					}
				}
			}
			spIdx = 0u;
			for (unsigned int i = 0; i < bank->m_toneCount; ++i) {
				const SndxBuildTone *t = &bank->m_tones[i];
				for (unsigned int s = 0; s < t->m_splitCount; ++s) {
					const SndxBuildSplit *sp = &t->m_splits[s];
					sndxBuilderPatchUInt(&splitPatches[spIdx],
							     (uint32_t)(hdrW.m_cursor - splitPatches[spIdx].m_addr));
					++spIdx;
					for (unsigned int z = 0; z < sp->m_zoneCount; ++z) {
						const SndxBuildZone *zn = &sp->m_zones[z];
						int pitch = (int)(((float)zn->m_basePitch + zn->m_finePitch) * 128.0f);
						uint16_t zFlags = (zn->m_flags & 1u) ? 16u : 0u;
						sndxBuilderWriteU8(&hdrW, (uint8_t)zn->m_waveIdx);
						sndxBuilderWriteU8(&hdrW, (uint8_t)(pitch & 0x7F));
						sndxBuilderWriteU16(&hdrW, (uint16_t)(pitch >> 7));
						sndxBuilderWriteU16(&hdrW, (uint16_t)zn->m_param);
						sndxBuilderWriteU16(&hdrW, zFlags);
						sndxBuilderWriteU16(&hdrW, (uint16_t)zn->m_keyLow);
						sndxBuilderWriteU16(&hdrW, (uint16_t)zn->m_keyHigh);
					}
				}
			}
		}
		sndxBuilderWriteZero(&hdrW, ((hdrW.m_written + 15u) & ~15u) - hdrW.m_written);
		sndxBuilderPatchUInt(&chunkSizePatch, (uint32_t)(hdrW.m_cursor - chunkSizePatch.m_addr - 4));
	}

	if (bank->m_waves != NULL && bank->m_waveCount != 0u) {
		for (unsigned int i = 0; i < bank->m_waveCount; ++i) {
			const SndxBuildWave *wv = &bank->m_waves[i];
			if (wv->m_data != NULL && (wv->m_flags & 1u) == 0u) {
				if ((wv->m_flags & 2u) != 0u) {
					sndxBuilderPatchUInt(&wavePatches[i], 0u);
					sndxBuilderWriteBytes(&bodyW, wv->m_data, wv->m_dataSize);
				} else {
					sndxBuilderPatchUInt(&wavePatches[i],
							     (uint32_t)(hdrW.m_cursor - wavePatches[i].m_addr));
					sndxBuilderWriteBytes(&hdrW, wv->m_data, wv->m_dataSize);
				}
			}
		}
	}

	sndxBuilderPatchUInt(&sxdSizePatch, hdrW.m_written);
	sndxBuilderPatchUInt(&bodySizePatch, bodyW.m_written);
	if (outSxdSize != NULL)
		*outSxdSize = hdrW.m_written;
	if (outBodySize != NULL)
		*outBodySize = bodyW.m_written;
	return 0;
}

/* 0x810a414c */
int sceSndxBuilderGetSndxNeededMemorySize(const void *bank, unsigned int *outSxdSize,
					  unsigned int *outBodySize)
{
	return sndxBuilderPack((const SndxBuildBank *)bank, NULL, 0u, NULL, 0u,
			       outSxdSize, outBodySize);
}

/* 0x810a4166 */
int sceSndxBuildPackSndxd(const void *bank, void *sxdBuf, unsigned int sxdSize,
			  void *bodyBuf, unsigned int bodySize)
{
	return sndxBuilderPack((const SndxBuildBank *)bank, (uint8_t *)sxdBuf, sxdSize,
			       (uint8_t *)bodyBuf, bodySize, NULL, NULL);
}
