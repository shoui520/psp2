/*
 * Packed audio segments (ADTS frames after ID3 tags, the first tag carrying Apple's PRIV transport
 * stream timestamp) are converted to a transport stream for the demuxer: a PAT and a PMT, then one
 * PES for up to a second of frames, with the tag's picture sent ahead in null packets.
 */
#include <libkernel/libkernel.h>
#include "ls_globals.h"
#include "ls_session.h"
#include "ls_pts.h"

#define LS_TS_SYNC_BYTE			0x47
#define LS_TS_PAYLOAD_SIZE		184	/* after the 4-byte header */
#define LS_TS_PID_PAT			0x0000
#define LS_TS_PID_PMT			0x01E0
#define LS_TS_PID_AUDIO			0x0101
#define LS_TS_PID_NULL			0x1FFF
#define LS_TS_STREAM_TYPE_ADTS		0x0F
#define LS_PSI_TABLE_PAT		0x00
#define LS_PSI_TABLE_PMT		0x02
#define LS_PAT_SECTION_LENGTH		13
#define LS_PMT_SECTION_LENGTH		18
#define LS_PES_STREAM_ID_AUDIO		0xC0
#define LS_PES_HEADER_SIZE		9	/* start code, stream ID, length and the flags */
#define LS_PES_PTS_SIZE			5
#define LS_PES_DURATION			1000000.0	/* microseconds of frames per PES at most */
#define LS_PTS_TICK			(1000000.0 / 90000.0)	/* microseconds */
#define LS_ID3_HEADER_SIZE		10
#define LS_ID3_FLAG_FOOTER		0x10
#define LS_ID3_VERSION_MIN		0x0400	/* ID3v2.4 */
#define LS_ID3_VERSION_MAX		0x04FF
#define LS_ID3_TAG_MIN			72	/* a header and the PRIV timestamp frame */
#define LS_PRIV_SEARCH_SIZE		64	/* the timestamp frame ends the first tag */
#define LS_PRIV_COMPARE_SIZE		54	/* of s_privTimestamp, the frame's size and flags not compared */
#define LS_PRIV_TIMESTAMP_OFFSET	55	/* the frame header and the owner with its NUL */
#define LS_PRIV_TIMESTAMP_SIZE		8
#define LS_ADTS_HEADER_MIN		10	/* less than this cannot start another frame */
#define LS_ADTS_FRAME_MIN		17	/* less than this is no tag worth parsing either */
#define LS_ADTS_SAMPLES			1024	/* per raw data block */

/* The 4-byte transport stream packet header. */
typedef struct LsTsHeader {
	SceUInt8 sync;
	char pidHigh : 5;
	char priority : 1;
	char unitStart : 1;
	char error : 1;
	SceUInt8 pidLow;
	char counter : 4;
	char adaptation : 2;		/* bit 1: an adaptation field, bit 0: a payload */
	char scrambling : 2;
} LsTsHeader;

/* The three bytes starting a PSI section. */
typedef struct LsPsiHeader {
	SceUInt8 tableId;
	char lengthHigh : 4;
	char reserved : 2;
	char zero : 1;
	char syntax : 1;
	SceUInt8 lengthLow;
} LsPsiHeader;

/* The section's transport stream ID or program number. */
typedef struct LsPsiId {
	SceUInt8 high;
	SceUInt8 low;
} LsPsiId;

typedef struct LsPsiVersion {
	char current : 1;
	char version : 5;
	char reserved : 2;
	SceUInt8 section;
	SceUInt8 lastSection;
} LsPsiVersion;

typedef struct LsPatProgram {
	SceUInt8 numberHigh;
	SceUInt8 numberLow;
	char pidHigh : 5;
	char reserved : 3;
	SceUInt8 pidLow;
} LsPatProgram;

typedef struct LsPmtProgram {
	char pcrPidHigh : 5;
	char pcrReserved : 3;
	SceUInt8 pcrPidLow;
	char infoLengthHigh : 4;
	char infoReserved : 4;
	SceUInt8 infoLengthLow;
} LsPmtProgram;

typedef struct LsPmtStream {
	SceUInt8 type;
	char pidHigh : 5;
	char pidReserved : 3;
	SceUInt8 pidLow;
	char infoLengthHigh : 4;
	char infoReserved : 4;
	SceUInt8 infoLengthLow;
} LsPmtStream;

typedef struct LsPesHeader {
	SceUInt8 prefix[3];
	SceUInt8 streamId;
	SceUInt8 lengthHigh;
	SceUInt8 lengthLow;
} LsPesHeader;

typedef struct LsPesFlags {
	char original : 1;
	char copyright : 1;
	char alignment : 1;
	char priority : 1;
	char scrambling : 2;
	char marker : 2;
	char extension : 1;
	char crc : 1;
	char copyInfo : 1;
	char trickMode : 1;
	char esRate : 1;
	char escr : 1;
	char ptsDts : 2;
	SceUInt8 headerLength;
} LsPesFlags;

typedef struct LsPesPts {
	char marker0 : 1;
	char bits32to30 : 3;
	char prefix : 4;
	char bits29to22 : 8;
	char marker1 : 1;
	char bits21to15 : 7;
	char bits14to7 : 8;
	char marker2 : 1;
	char bits6to0 : 7;
} LsPesPts;

/* CRC-32/MPEG-2 */
static SceUInt32 s_crcTable[256] = {
	0x00000000, 0x04C11DB7, 0x09823B6E, 0x0D4326D9,
	0x130476DC, 0x17C56B6B, 0x1A864DB2, 0x1E475005,
	0x2608EDB8, 0x22C9F00F, 0x2F8AD6D6, 0x2B4BCB61,
	0x350C9B64, 0x31CD86D3, 0x3C8EA00A, 0x384FBDBD,
	0x4C11DB70, 0x48D0C6C7, 0x4593E01E, 0x4152FDA9,
	0x5F15ADAC, 0x5BD4B01B, 0x569796C2, 0x52568B75,
	0x6A1936C8, 0x6ED82B7F, 0x639B0DA6, 0x675A1011,
	0x791D4014, 0x7DDC5DA3, 0x709F7B7A, 0x745E66CD,
	0x9823B6E0, 0x9CE2AB57, 0x91A18D8E, 0x95609039,
	0x8B27C03C, 0x8FE6DD8B, 0x82A5FB52, 0x8664E6E5,
	0xBE2B5B58, 0xBAEA46EF, 0xB7A96036, 0xB3687D81,
	0xAD2F2D84, 0xA9EE3033, 0xA4AD16EA, 0xA06C0B5D,
	0xD4326D90, 0xD0F37027, 0xDDB056FE, 0xD9714B49,
	0xC7361B4C, 0xC3F706FB, 0xCEB42022, 0xCA753D95,
	0xF23A8028, 0xF6FB9D9F, 0xFBB8BB46, 0xFF79A6F1,
	0xE13EF6F4, 0xE5FFEB43, 0xE8BCCD9A, 0xEC7DD02D,
	0x34867077, 0x30476DC0, 0x3D044B19, 0x39C556AE,
	0x278206AB, 0x23431B1C, 0x2E003DC5, 0x2AC12072,
	0x128E9DCF, 0x164F8078, 0x1B0CA6A1, 0x1FCDBB16,
	0x018AEB13, 0x054BF6A4, 0x0808D07D, 0x0CC9CDCA,
	0x7897AB07, 0x7C56B6B0, 0x71159069, 0x75D48DDE,
	0x6B93DDDB, 0x6F52C06C, 0x6211E6B5, 0x66D0FB02,
	0x5E9F46BF, 0x5A5E5B08, 0x571D7DD1, 0x53DC6066,
	0x4D9B3063, 0x495A2DD4, 0x44190B0D, 0x40D816BA,
	0xACA5C697, 0xA864DB20, 0xA527FDF9, 0xA1E6E04E,
	0xBFA1B04B, 0xBB60ADFC, 0xB6238B25, 0xB2E29692,
	0x8AAD2B2F, 0x8E6C3698, 0x832F1041, 0x87EE0DF6,
	0x99A95DF3, 0x9D684044, 0x902B669D, 0x94EA7B2A,
	0xE0B41DE7, 0xE4750050, 0xE9362689, 0xEDF73B3E,
	0xF3B06B3B, 0xF771768C, 0xFA325055, 0xFEF34DE2,
	0xC6BCF05F, 0xC27DEDE8, 0xCF3ECB31, 0xCBFFD686,
	0xD5B88683, 0xD1799B34, 0xDC3ABDED, 0xD8FBA05A,
	0x690CE0EE, 0x6DCDFD59, 0x608EDB80, 0x644FC637,
	0x7A089632, 0x7EC98B85, 0x738AAD5C, 0x774BB0EB,
	0x4F040D56, 0x4BC510E1, 0x46863638, 0x42472B8F,
	0x5C007B8A, 0x58C1663D, 0x558240E4, 0x51435D53,
	0x251D3B9E, 0x21DC2629, 0x2C9F00F0, 0x285E1D47,
	0x36194D42, 0x32D850F5, 0x3F9B762C, 0x3B5A6B9B,
	0x0315D626, 0x07D4CB91, 0x0A97ED48, 0x0E56F0FF,
	0x1011A0FA, 0x14D0BD4D, 0x19939B94, 0x1D528623,
	0xF12F560E, 0xF5EE4BB9, 0xF8AD6D60, 0xFC6C70D7,
	0xE22B20D2, 0xE6EA3D65, 0xEBA91BBC, 0xEF68060B,
	0xD727BBB6, 0xD3E6A601, 0xDEA580D8, 0xDA649D6F,
	0xC423CD6A, 0xC0E2D0DD, 0xCDA1F604, 0xC960EBB3,
	0xBD3E8D7E, 0xB9FF90C9, 0xB4BCB610, 0xB07DABA7,
	0xAE3AFBA2, 0xAAFBE615, 0xA7B8C0CC, 0xA379DD7B,
	0x9B3660C6, 0x9FF77D71, 0x92B45BA8, 0x9675461F,
	0x8832161A, 0x8CF30BAD, 0x81B02D74, 0x857130C3,
	0x5D8A9099, 0x594B8D2E, 0x5408ABF7, 0x50C9B640,
	0x4E8EE645, 0x4A4FFBF2, 0x470CDD2B, 0x43CDC09C,
	0x7B827D21, 0x7F436096, 0x7200464F, 0x76C15BF8,
	0x68860BFD, 0x6C47164A, 0x61043093, 0x65C52D24,
	0x119B4BE9, 0x155A565E, 0x18197087, 0x1CD86D30,
	0x029F3D35, 0x065E2082, 0x0B1D065B, 0x0FDC1BEC,
	0x3793A651, 0x3352BBE6, 0x3E119D3F, 0x3AD08088,
	0x2497D08D, 0x2056CD3A, 0x2D15EBE3, 0x29D4F654,
	0xC5A92679, 0xC1683BCE, 0xCC2B1D17, 0xC8EA00A0,
	0xD6AD50A5, 0xD26C4D12, 0xDF2F6BCB, 0xDBEE767C,
	0xE3A1CBC1, 0xE760D676, 0xEA23F0AF, 0xEEE2ED18,
	0xF0A5BD1D, 0xF464A0AA, 0xF9278673, 0xFDE69BC4,
	0x89B8FD09, 0x8D79E0BE, 0x803AC667, 0x84FBDBD0,
	0x9ABC8BD5, 0x9E7D9662, 0x933EB0BB, 0x97FFAD0C,
	0xAFB010B1, 0xAB710D06, 0xA6322BDF, 0xA2F33668,
	0xBCB4666D, 0xB8757BDA, 0xB5365D03, 0xB1F740B4
};

static int s_pesCounter = 0;
static int s_patCounter = 0;
static int s_streamPmtCounter = 0;
static int s_pmtCounter = 0;

static const char s_privTimestamp[] = "PRIV      com.apple.streaming.transportStreamTimestamp";

/* Hz, by the ADTS sampling frequency index */
static const SceUInt32 s_adtsSampleRates[16] = {
	96000, 88200, 64000, 48000, 44100, 32000, 24000, 22050, 16000, 12000, 11025, 8000, 7350, 0, 0, 0
};

static inline SceUInt32 lsTsCrc32(const SceUInt8 *data, SceSize size)
{
	SceUInt32 crc = 0xFFFFFFFF;

	while (size != 0) {
		crc = (crc << 8) ^ s_crcTable[(crc >> 24) ^ *data++];
		size--;
	}
	return crc;
}

static inline SceUInt32 lsId3SyncSafe(const SceUInt8 *bytes)
{
	return (((((bytes[0] & 0x7F) << 7) | (bytes[1] & 0x7F)) << 7 | (bytes[2] & 0x7F)) << 7) | (bytes[3] & 0x7F);
}

/* Starts a transport packet at *out; the counter is the PID's continuity counter. */
LsTsHeader *lsTsWriteHeader(SceUInt8 **out, SceSize *written, int pid, char unitStart, char adaptation,
	int counter)
{
	LsTsHeader *header = (LsTsHeader *)*out;

	header->sync = LS_TS_SYNC_BYTE;
	header->error = 0;
	header->unitStart = unitStart;
	header->priority = 0;
	header->pidHigh = pid >> 8;
	header->pidLow = pid;
	header->scrambling = 0;
	header->adaptation = (adaptation << 1) | 1;
	header->counter = counter;
	*out += sizeof(LsTsHeader);
	*written += sizeof(LsTsHeader);
	return header;
}

/* Ends a section with its CRC, of the bytes written since start, and pads the packet. */
static inline void lsTsEndSection(SceUInt8 **out, SceSize *written, const SceUInt8 *section, SceSize start)
{
	SceUInt8 *crcField = *out;
	SceUInt32 crc = lsTsCrc32(section, *written - start);
	SceUInt32 used;

	crcField[0] = (SceUInt8)(crc >> 24);
	crcField[1] = (SceUInt8)(crc >> 16);
	crcField[2] = (SceUInt8)(crc >> 8);
	crcField[3] = (SceUInt8)crc;
	*out += 4;
	*written += 4;
	used = *written % LS_TS_PACKET_SIZE;
	if (used != 0) {
		SceUInt32 padding = LS_TS_PACKET_SIZE - used;

		sceClibMemset(*out, 0xFF, padding);
		*out += padding;
		*written += padding;
	}
}

/* A section's pointer field; returns the section's first byte, and the count it starts at in *start. */
static inline SceUInt8 *lsTsBeginSection(SceUInt8 **out, SceSize *written, SceSize *start)
{
	**out = 0;
	++*out;
	++*written;
	*start = *written;
	return *out;
}

static inline void lsTsWritePsiHeader(SceUInt8 **out, SceSize *written, SceUInt8 tableId, SceUInt32 length)
{
	LsPsiHeader *psi = (LsPsiHeader *)*out;

	psi->tableId = tableId;
	psi->syntax = 1;
	psi->zero = 0;
	psi->reserved = 0;
	psi->lengthHigh = length >> 8;
	psi->lengthLow = length;
	*out += sizeof(LsPsiHeader);
	*written += sizeof(LsPsiHeader);
}

static inline void lsTsWritePsiId(SceUInt8 **out, SceSize *written, SceUInt16 value)
{
	LsPsiId *id = (LsPsiId *)*out;

	id->high = value >> 8;
	id->low = value;
	*out += sizeof(LsPsiId);
	*written += sizeof(LsPsiId);
}

static inline void lsTsWritePsiVersion(SceUInt8 **out, SceSize *written)
{
	LsPsiVersion *version = (LsPsiVersion *)*out;

	version->reserved = 0;
	version->version = 0;
	version->current = 1;
	version->section = 0;
	version->lastSection = 0;
	*out += sizeof(LsPsiVersion);
	*written += sizeof(LsPsiVersion);
}

static inline void lsTsWritePmtBody(SceUInt8 **out, SceSize *written, SceUInt8 streamType, SceUInt16 pid)
{
	LsPmtProgram *program = (LsPmtProgram *)*out;
	LsPmtStream *stream;

	program->pcrReserved = 0;
	program->pcrPidHigh = LS_TS_PID_NULL >> 8;
	program->pcrPidLow = LS_TS_PID_NULL & 0xFF;
	program->infoReserved = 0;
	program->infoLengthHigh = 0;
	program->infoLengthLow = 0;
	*out += sizeof(LsPmtProgram);
	*written += sizeof(LsPmtProgram);
	stream = (LsPmtStream *)*out;
	stream->type = streamType;
	stream->pidReserved = 0;
	stream->pidHigh = pid >> 8;
	stream->pidLow = pid;
	stream->infoReserved = 0;
	stream->infoLengthHigh = 0;
	stream->infoLengthLow = 0;
	*out += sizeof(LsPmtStream);
	*written += sizeof(LsPmtStream);
}

/* A packet with the PAT listing program 1 at the PMT PID. */
void lsTsWritePat(SceUInt8 **out, SceSize *written, SceUInt16 pmtPid)
{
	LsPatProgram *program;
	SceUInt8 *section;
	SceSize start;

	lsTsWriteHeader(out, written, LS_TS_PID_PAT, 1, 0, s_patCounter);
	s_patCounter = (s_patCounter + 1) & 0xF;
	section = lsTsBeginSection(out, written, &start);
	lsTsWritePsiHeader(out, written, LS_PSI_TABLE_PAT, LS_PAT_SECTION_LENGTH);
	lsTsWritePsiId(out, written, 0);
	lsTsWritePsiVersion(out, written);
	program = (LsPatProgram *)*out;
	program->numberHigh = 0;
	program->numberLow = 1;
	program->reserved = 0;
	program->pidHigh = pmtPid >> 8;
	program->pidLow = pmtPid;
	*out += sizeof(LsPatProgram);
	*written += sizeof(LsPatProgram);
	lsTsEndSection(out, written, section, start);
}

/* A PMT for program 1 with one stream and no PCR; withHeader false leaves the packet header unwritten. */
void lsTsWritePmt(SceUInt8 **out, SceSize *written, SceUInt16 pmtPid, SceUInt8 streamType, int pid, char withHeader)
{
	SceUInt8 *section;
	SceSize start;

	if (withHeader) {
		lsTsWriteHeader(out, written, pmtPid, 1, 0, s_streamPmtCounter);
		s_streamPmtCounter = (s_streamPmtCounter + 1) & 0xF;
	} else {
		*out += sizeof(LsTsHeader);
		*written += sizeof(LsTsHeader);
	}
	section = lsTsBeginSection(out, written, &start);
	lsTsWritePsiHeader(out, written, LS_PSI_TABLE_PMT, LS_PMT_SECTION_LENGTH);
	lsTsWritePsiId(out, written, 1);
	lsTsWritePsiVersion(out, written);
	lsTsWritePmtBody(out, written, streamType, pid);
	lsTsEndSection(out, written, section, start);
}

/* A packet with the PMT for program 1 carrying ADTS audio. */
void lsTsWriteAdtsPmt(SceUInt8 **out, SceSize *written, SceUInt16 pmtPid, SceUInt16 audioPid)
{
	SceUInt8 *section;
	SceSize start;

	lsTsWriteHeader(out, written, pmtPid, 1, 0, s_pmtCounter);
	s_pmtCounter = (s_pmtCounter + 1) & 0xF;
	section = lsTsBeginSection(out, written, &start);
	lsTsWritePsiHeader(out, written, LS_PSI_TABLE_PMT, LS_PMT_SECTION_LENGTH);
	lsTsWritePsiId(out, written, 1);
	lsTsWritePsiVersion(out, written);
	lsTsWritePmtBody(out, written, LS_TS_STREAM_TYPE_ADTS, audioPid);
	lsTsEndSection(out, written, section, start);
}

/*
 * One packet of a PES: the PES header with the PTS when unitStart, then as much of *data as fits,
 * the packet padded through its adaptation field. *data and *size move past what was taken.
 */
void lsTsWritePes(const LsPackedAudio *audio, SceUInt8 **out, SceSize *written, int pid,
	const SceUInt8 **data, SceSize *size, char unitStart, char withPts)
{
	LsTsHeader *header = lsTsWriteHeader(out, written, pid, unitStart & 1, 0, s_pesCounter);
	SceSize left = *size;
	SceUInt8 *payload = *out;
	SceUInt32 headerSize = sizeof(LsTsHeader);
	SceUInt32 room;
	SceSize count;
	SceUInt32 stuffing;

	s_pesCounter = (s_pesCounter + 1) & 0xF;
	if (unitStart) {
		headerSize = sizeof(LsTsHeader) + LS_PES_HEADER_SIZE;
		if (withPts)
			headerSize = sizeof(LsTsHeader) + LS_PES_HEADER_SIZE + LS_PES_PTS_SIZE;
	}
	room = LS_TS_PACKET_SIZE - headerSize;
	count = left > room ? room : left;
	stuffing = room - count;
	if (stuffing != 0) {
		SceUInt32 fill = stuffing - 1;
		SceUInt8 *field;

		header->adaptation |= 2;
		field = *out;
		*field = fill;
		++*out;
		++*written;
		/* payload is not moved past a lone length byte, which the payload then overwrites */
		if (fill >= 1) {
			field[1] = 0;	/* no adaptation flags */
			fill = stuffing - 2;
			++*out;
			++*written;
			payload = *out;
		}
		while (fill != 0) {
			*payload = 0xFF;
			fill--;
			++*out;
			++*written;
			payload = *out;
		}
	}
	if (unitStart) {
		LsPesHeader *pes = (LsPesHeader *)payload;
		LsPesFlags *flags;
		SceUInt32 length = *size + 3;

		if (withPts)
			length = *size + 3 + LS_PES_PTS_SIZE;
		if (length > 0xFFFF)
			length = 0xFFFF;
		pes->prefix[0] = 0;
		pes->prefix[1] = 0;
		pes->prefix[2] = 1;
		pes->streamId = LS_PES_STREAM_ID_AUDIO;
		pes->lengthHigh = (SceUInt8)(length >> 8);
		pes->lengthLow = length;
		*out += sizeof(LsPesHeader);
		*written += sizeof(LsPesHeader);
		flags = (LsPesFlags *)*out;
		flags->marker = 2;
		flags->scrambling = 0;
		flags->priority = 0;
		flags->alignment = 1;
		flags->copyright = 0;
		flags->original = 0;
		if (withPts)
			flags->ptsDts = 2;
		else
			flags->ptsDts = 0;
		flags->escr = 0;
		flags->esRate = 0;
		flags->trickMode = 0;
		flags->copyInfo = 0;
		flags->crc = 0;
		flags->extension = 0;
		if (withPts)
			flags->headerLength = LS_PES_PTS_SIZE;
		else
			flags->headerLength = 0;
		*out += sizeof(LsPesFlags);
		*written += sizeof(LsPesFlags);
		payload = *out;
		if (withPts) {
			LsPesPts *pts = (LsPesPts *)payload;

			/* from the PTS's low 32 bits */
			pts->prefix = 2;
			pts->bits32to30 = (audio->pts >> 30) & 0x3;	/* bit 32 is dropped */
			pts->marker0 = 1;
			pts->bits29to22 = (audio->pts >> 22) & 0xFF;
			pts->bits21to15 = (audio->pts >> 15) & 0x7F;
			pts->marker1 = 1;
			pts->bits14to7 = (audio->pts >> 7) & 0xFF;
			pts->bits6to0 = audio->pts & 0x7F;
			pts->marker2 = 1;
			*out += sizeof(LsPesPts);
			*written += sizeof(LsPesPts);
			payload = *out;
		}
	}
	sceClibMemcpy_safe(payload, *data, count);
	*out += count;
	*written += count;
	*data += count;
	*size -= count;
}

/*
 * Finds the timestamp: the first read starts with an ID3v2.4 tag ending in Apple's PRIV frame, the
 * tags after it may carry an APIC picture. LS_ERROR_AUDIO_INVALID with status->error set when the
 * read ended inside the tag or the frame.
 */
int lsPackedAudioParseTimestamp(LsPackedAudio *audio, const SceUInt8 **data, SceSize *size, LsPackedAudioStatus *status)
{
	SceSize left;

	audio->metadata = 0;
	audio->timestampFound = 0;
	left = *size;
	if (status->error == 0) {
		const SceUInt8 *tag;
		int version;
		SceUInt32 tagSize;

		tag = *data;
		if (left < LS_ID3_TAG_MIN || tag[0] != 'I' || tag[1] != 'D' || tag[2] != '3' || tag[3] == 0xFF || tag[4] == 0xFF ||
			tag[6] >= 0x80 || tag[7] >= 0x80 || tag[8] >= 0x80 || tag[9] >= 0x80)
			return LS_ERROR_AUDIO_INVALID;
		version = (tag[3] << 8) | tag[4];
		if (version < LS_ID3_VERSION_MIN || version > LS_ID3_VERSION_MAX)
			return LS_ERROR_AUDIO_INVALID;
		tagSize = lsId3SyncSafe(&tag[6]) + LS_ID3_HEADER_SIZE;
		if (tagSize > left && status->skip == 0) {
			status->error = LS_ERROR_AUDIO_INCOMPLETE;
			status->skip = tagSize - *size;
			return LS_ERROR_AUDIO_INVALID;
		}
		*data = &tag[tagSize - LS_PRIV_SEARCH_SIZE];
		left = left - tagSize + LS_PRIV_SEARCH_SIZE;
		*size = left;
	}
	if (status->skip != 0) {
		if (status->skip >= left) {
			status->error = LS_ERROR_AUDIO_INCOMPLETE;
			status->skip -= *size;
			return LS_ERROR_AUDIO_INVALID;
		}
		*data += status->skip - LS_PRIV_SEARCH_SIZE;
		left -= status->skip - LS_PRIV_SEARCH_SIZE;
		*size = left;
	}
	while (left != 0 && !audio->timestampFound) {
		SceUInt32 privLeft = status->privLeft;
		SceUInt32 count = left < privLeft ? left : privLeft;
		const SceUInt8 *frame = *data;
		SceUInt8 offset = LS_PRIV_COMPARE_SIZE - privLeft;
		const char *expected = &s_privTimestamp[LS_PRIV_COMPARE_SIZE - privLeft];
		SceUInt32 i;

		for (i = 0; i < count; i++) {
			if ((i < offset + 4U || i > offset + 9U) && ((const char *)frame)[i] != expected[offset + i])
				break;
		}
		if (i < count) {
			*data = frame + 1;
			left--;
			*size = left;
			continue;
		}
		if (count != privLeft) {
			status->error = LS_ERROR_AUDIO_INCOMPLETE;
			status->privLeft = privLeft + count;
			break;
		}
		*data = &frame[LS_PRIV_TIMESTAMP_OFFSET];
		audio->pts = ((SceUInt64)frame[55] << 56 | (SceUInt64)frame[56] << 48 | (SceUInt64)frame[57] << 40 |
			(SceUInt64)frame[58] << 32 | (SceUInt64)frame[59] << 24 | (SceUInt64)frame[60] << 16 |
			(SceUInt64)frame[61] << 8 | frame[62]) & 0x1FFFFFFFFULL;
		audio->timestampFound = 1;
		*data += LS_PRIV_TIMESTAMP_SIZE;
		*size -= LS_PRIV_TIMESTAMP_SIZE;
		left = *size;
	}
	if (!audio->timestampFound) {
		status->error = LS_ERROR_AUDIO_INCOMPLETE;
		return LS_ERROR_AUDIO_INVALID;
	}
	while (left >= LS_ADTS_FRAME_MIN && audio->metadata == 0) {
		const SceUInt8 *tag = *data;

		if (tag[0] == 'I' && tag[1] == 'D' && tag[2] == '3') {
			SceUInt8 flags = tag[5];
			SceUInt32 tagSize = lsId3SyncSafe(&tag[6]);
			const SceUInt8 *frame = &tag[LS_ID3_HEADER_SIZE];

			*data = frame;
			left -= LS_ID3_HEADER_SIZE;
			*size = left;
			if (frame[0] == 'A' && frame[1] == 'P' && frame[2] == 'I' && frame[3] == 'C' && left >= tagSize) {
				SceUInt32 frameSize;
				const SceUInt8 *picture;

				audio->metadata = frame;
				frameSize = lsId3SyncSafe(&frame[4]);
				audio->metadataLeft = frameSize;
				picture = &frame[LS_ID3_HEADER_SIZE + 1];	/* past the text encoding */
				while (*picture != 0)	/* the MIME type */
					picture++;
				picture += 2;		/* its NUL and the picture type */
				while (*picture != 0)	/* the description */
					picture++;
				picture++;
				audio->metadataHeader = picture - *data;
				audio->metadataCrc = lsTsCrc32(picture, frameSize - audio->metadataHeader);
				left = *size;
			}
			if (flags & LS_ID3_FLAG_FOOTER)
				tagSize += LS_ID3_HEADER_SIZE;
			if (left <= tagSize)
				tagSize = left;
			*data = &frame[tagSize];
			left -= tagSize;
			*size = left;
		} else {
			*data = tag + 1;
			left--;
			*size = left;
		}
	}
	return 0;
}

/*
 * Finds the next ADTS frame, giving its size and setting the duration of its samples. An ID3 tag on
 * the way gives LS_ERROR_AUDIO_INVALID, as does running out of data while the segment has more.
 */
int lsPackedAudioFindFrame(const LsSession *session, LsPackedAudio *audio, const SceUInt8 **data, SceSize *size,
	SceUInt32 *frameSize)
{
	SceSize left;

	*frameSize = 0;
	audio->syncFound = 0;
	left = *size;
	while (left >= 2) {
		const SceUInt8 *frame = *data;

		if (frame[0] == 0xFF && (frame[1] & 0xF6) == 0xF0) {
			audio->syncFound = 1;
			break;
		}
		if (left >= 3 && frame[0] == 'I' && frame[1] == 'D' && frame[2] == '3')
			return LS_ERROR_AUDIO_INVALID;
		*data = frame + 1;
		left--;
		*size = left;
	}
	if (audio->syncFound) {
		const SceUInt8 *frame = *data;
		SceUInt32 rate = s_adtsSampleRates[(frame[2] & 0x3C) >> 2];

		*frameSize = (frame[3] & 3) << 11;
		*frameSize |= frame[4] << 3;
		*frameSize |= frame[5] >> 5;
		audio->frameDuration = 1000000.0 / ((double)rate / LS_ADTS_SAMPLES) * ((frame[6] & 3) + 1U);
		return 0;
	}
	if (session->recordWritten != 0)
		return LS_ERROR_AUDIO_INVALID;
	return LS_ERROR_NO_AUDIO_FRAME;
}

/*
 * Converts the next read of a packed audio segment into transport packets at out, *written giving
 * their size. The conversion's state is kept in the session between reads.
 */
int lsSessionConvertPackedAudio(LsSession *session, const SceUInt8 *data, SceSize size, SceUInt8 *out,
	SceSize *written)
{
	LsPackedAudio *audio = &session->audioConverter;
	LsPackedAudioStatus *status = &session->audioStatus;
	const SceUInt8 *input = data;
	SceSize left = size;
	SceUInt8 *output = out;
	SceUInt32 frameSize = 0;
	SceUInt32 nextSize = 0;
	int result = 0;

	*written = 0;
	while (left != 0 && result == 0) {
		switch (audio->state) {
		case LS_PACKED_AUDIO_STATE_START:
			audio->frameDuration = 0;
			audio->timestampFound = 0;
			audio->syncFound = 0;
			audio->state = LS_PACKED_AUDIO_STATE_TIMESTAMP;
			audio->metadata = 0;
			session->metadataBytes = 0;
			/* fallthrough */
		case LS_PACKED_AUDIO_STATE_TIMESTAMP: {
			const SceUInt8 *scan = input;
			SceSize scanLeft = left;
			int error = LS_ERROR_AUDIO_INVALID;

			/* the timestamp tag is looked for byte by byte; without one, the first frame is */
			while (error != 0) {
				if (scanLeft < LS_ADTS_HEADER_MIN)
					return LS_ERROR_NO_AUDIO_FRAME;
				error = lsPackedAudioParseTimestamp(audio, &scan, &scanLeft, status);
				if (error == 0)
					break;
				if (scanLeft == 0 || error == LS_ERROR_AUDIO_INVALID) {
					if (lsPackedAudioFindFrame(session, audio, &input, &left, &frameSize) != 0) {
						status->error = LS_ERROR_AUDIO_INCOMPLETE;
						return LS_ERROR_AUDIO_INCOMPLETE;
					}
					break;
				}
				scanLeft--;
				scan++;
			}
			if (error == 0) {
				SceUInt32 skip = status->skip;

				/* the tags are skipped from the read's start; only the timestamp was taken */
				if (left >= 3) {
					while (input[0] == 'I' && input[1] == 'D' && input[2] == '3') {
						if (left < LS_ID3_HEADER_SIZE) {
							left -= 3;
							input += 3;
						} else {
							SceUInt32 tagSize = lsId3SyncSafe(&input[6]) + LS_ID3_HEADER_SIZE;
							SceUInt32 skipped;

							if (input[5] & LS_ID3_FLAG_FOOTER)
								tagSize = lsId3SyncSafe(&input[6]) + 2 * LS_ID3_HEADER_SIZE;
							skipped = left <= tagSize ? left : tagSize;
							left -= skipped;
							input += skipped;
						}
						if (left < 3)
							break;
					}
				}
				if (skip != 0) {
					input += skip - LS_PRIV_SEARCH_SIZE;
					left -= skip - LS_PRIV_SEARCH_SIZE;
				}
			}
			session->segmentFirstPts = audio->pts;
			session->videoPts = audio->pts;
			session->segmentInfo.pts = audio->pts;
			if (audio->metadata == 0) {
				audio->state = LS_PACKED_AUDIO_STATE_FIRST;
			} else if (audio->metadataCrc == session->metadataCrc) {
				audio->metadata = 0;
				audio->metadataLeft = 0;
				audio->metadataHeader = 0;
				session->metadataSize = 0;
				audio->state = LS_PACKED_AUDIO_STATE_FIRST;
			} else {
				session->metadataCrc = audio->metadataCrc;
				session->metadataSize = audio->metadataLeft - audio->metadataHeader;
				audio->state = LS_PACKED_AUDIO_STATE_METADATA;
			}
		}
			/* fallthrough */
		case LS_PACKED_AUDIO_STATE_METADATA:
			session->metadataSent = 1;
			while (audio->metadataLeft != 0) {
				SceUInt32 count;
				SceUInt32 padding;

				lsTsWriteHeader(&output, written, LS_TS_PID_NULL, 0, 0, 0);
				count = audio->metadataLeft < LS_TS_PAYLOAD_SIZE ? audio->metadataLeft : LS_TS_PAYLOAD_SIZE;
				sceClibMemcpy_safe(output, audio->metadata, count);
				audio->metadataLeft -= count;
				audio->metadata += count;
				output += count;
				*written += count;
				padding = LS_TS_PAYLOAD_SIZE - count;
				if (padding != 0) {
					sceClibMemset(output, 0xFF, padding);
					*written += padding;
					output += padding;
				}
				session->metadataBytes += LS_TS_PACKET_SIZE;
				session->audioOverhead += LS_TS_PACKET_SIZE;
			}
			audio->state = LS_PACKED_AUDIO_STATE_FIRST;
			/* fallthrough */
		case LS_PACKED_AUDIO_STATE_FIRST:
			result = lsPackedAudioFindFrame(session, audio, &input, &left, &frameSize);
			if (result != 0) {
				if (result == LS_ERROR_AUDIO_INVALID)
					result = 0;
				break;
			}
			audio->state = LS_PACKED_AUDIO_STATE_TABLES;
			if (frameSize != 0 && frameSize < left) {
				double duration = audio->frameDuration;
				const SceUInt8 *next = &input[frameSize];
				SceSize nextLeft = left - frameSize;

				for (;;) {
					const SceUInt8 *scan = next;
					SceSize scanLeft = nextLeft;

					if (nextLeft <= LS_ADTS_HEADER_MIN || !(duration < LS_PES_DURATION))
						break;
					result = lsPackedAudioFindFrame(session, audio, &scan, &scanLeft, &nextSize);
					if (nextSize > scanLeft || result != 0)
						break;
					frameSize += nextSize;
					next = &scan[nextSize];
					nextLeft = scanLeft - nextSize;
					duration += audio->frameDuration;
				}
				if (result == LS_ERROR_AUDIO_INVALID)
					result = 0;
				audio->frameDuration = duration;
			}
			if (result != 0)
				break;
			/* fallthrough */
		case LS_PACKED_AUDIO_STATE_TABLES:
			if (frameSize == 0)
				break;
			{
				const SceUInt8 *start = input;
				SceUInt8 *begin = output;

				lsTsWritePat(&output, written, LS_TS_PID_PMT);
				lsTsWriteAdtsPmt(&output, written, LS_TS_PID_PMT, LS_TS_PID_AUDIO);
				lsTsWritePes(audio, &output, written, LS_TS_PID_AUDIO, &input, &frameSize, 1, 1);
				audio->state = LS_PACKED_AUDIO_STATE_FRAMES;
				session->audioOverhead += (output - begin) - (input - start);
				left -= input - start;
				result = 0;
				if (frameSize == 0) {
					SceInt64 pts = lsPtsAdd(audio->pts, (SceUInt64)(audio->frameDuration / LS_PTS_TICK));

					audio->pts = pts;
					session->segmentLastPts = pts;
					session->audioPts = pts;
				}
			}
			/* fallthrough */
		case LS_PACKED_AUDIO_STATE_FRAMES: {
			char unitStart = 0;

			if (frameSize == 0) {
				double duration = 0.0;
				const SceUInt8 *next;
				SceSize nextLeft;

				if (left >= 3 && input[0] == 'I' && input[1] == 'D' && input[2] == '3') {
					if (left < LS_ID3_HEADER_SIZE) {
						input += 3;
						left -= 3;
					} else {
						SceUInt32 tagSize = lsId3SyncSafe(&input[6]) + LS_ID3_HEADER_SIZE;

						if (input[5] & LS_ID3_FLAG_FOOTER)
							tagSize = lsId3SyncSafe(&input[6]) + 2 * LS_ID3_HEADER_SIZE;
						if (left < tagSize)
							tagSize = left;
						input += tagSize;
						left -= tagSize;
					}
				}
				next = input;
				nextLeft = left;
				for (;;) {
					const SceUInt8 *scan = next;
					SceSize scanLeft = nextLeft;

					if (nextLeft <= LS_ADTS_HEADER_MIN || !(duration < LS_PES_DURATION))
						break;
					result = lsPackedAudioFindFrame(session, audio, &scan, &scanLeft, &nextSize);
					if (nextSize > scanLeft || result != 0)
						break;
					frameSize += nextSize;
					next = &scan[nextSize];
					nextLeft = scanLeft - nextSize;
					duration += audio->frameDuration;
				}
				if (result == LS_ERROR_AUDIO_INVALID)
					result = 0;
				audio->frameDuration = duration;
				unitStart = 1;
				if (frameSize == 0) {
					left = 0;
					break;
				}
			}
			{
				const SceUInt8 *start = input;
				SceUInt8 *begin = output;

				lsTsWritePes(audio, &output, written, LS_TS_PID_AUDIO, &input, &frameSize, unitStart, 1);
				left -= input - start;
				session->audioOverhead += (output - begin) - (input - start);
				result = 0;
				if (frameSize == 0) {
					SceInt64 pts = lsPtsAdd(audio->pts, (SceUInt64)(audio->frameDuration / LS_PTS_TICK));

					audio->pts = pts;
					session->segmentLastPts = pts;
					session->audioPts = pts;
				}
			}
			break;
		}
		default:
			break;
		}
	}
	return result;
}
