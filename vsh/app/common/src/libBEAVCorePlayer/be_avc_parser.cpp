/*
 * AVC access units: the parameter sets of a stream, the access unit boundaries of an elementary
 * stream, the picture types, sizes and closed captions the access units carry. See be_avc_parser.h.
 */
#include "be_avc_parser.h"
#include "be_cc_component.h"
#include "be_vdec.h"
#include "be_mem.h"

#define BE_AVC_PARAMETER_SET_BUCKETS	4

/* NAL unit types. */
#define BE_AVC_NAL_UNSPECIFIED		0
#define BE_AVC_NAL_SLICE		1
#define BE_AVC_NAL_SLICE_DATA_A		2
#define BE_AVC_NAL_SLICE_DATA_B		3
#define BE_AVC_NAL_SLICE_DATA_C		4
#define BE_AVC_NAL_IDR_SLICE		5
#define BE_AVC_NAL_SEI			6
#define BE_AVC_NAL_SPS			7
#define BE_AVC_NAL_PPS			8
#define BE_AVC_NAL_AUD			9
#define BE_AVC_NAL_END_OF_SEQUENCE	10
#define BE_AVC_NAL_END_OF_STREAM	11
#define BE_AVC_NAL_FILLER		12
#define BE_AVC_NAL_NONE			120	/* no whole NAL unit */

/* The primary_pic_type of an access unit without a delimiter. */
#define BE_AVC_PRIMARY_PIC_TYPE_NONE	8

/* The SEI payload with registered user data (ITU-T T.35) and its closed caption flavours. */
#define BE_AVC_SEI_USER_DATA_REGISTERED	4
/* The country code (0xb5) and provider code of the payload, in the top bytes of a word. */
#define BE_AVC_T35_ATSC			0x3100b500	/* provider 0x0031 */
#define BE_AVC_T35_DIRECTV		0x2f00b500	/* provider 0x002f */
#define BE_AVC_ATSC_IDENTIFIER		0x34394147	/* "GA94" */
#define BE_AVC_CC_DATA			3

/* Reads the bits of an RBSP, most significant bit first, and stops at its end. */
class BeAvcBitReader {
public:
	BeAvcBitReader(const uint8_t *data, const uint8_t *end)
		: m_current(data), m_end(end), m_available(8) {}

	virtual ~BeAvcBitReader() {}

	uint32_t Read(int count)
	{
		uint32_t value = 0;

		while (m_current < m_end && count > 0) {
			int left = m_available - count;

			if (left >= 0) {
				value |= (*m_current >> left) & s_mask[count];
				m_available = left;
				if (!left) {
					++m_current;
					m_available = 8;
				}
				break;
			}
			value |= (*m_current++ & s_mask[m_available]) << -left;
			count -= m_available;
			m_available = 8;
		}
		return value;
	}

	uint32_t ReadBit()
	{
		uint32_t bit = 0;

		if (m_current < m_end) {
			bit = (*m_current >> --m_available) & 1;
			if (!m_available) {
				++m_current;
				m_available = 8;
			}
		}
		return bit;
	}

	void Skip(int count)
	{
		m_available -= count;
		if (m_available <= 0) {
			int bytes = (8 - m_available) / 8;

			m_current += bytes;
			m_available += bytes * 8;
		}
	}

	/* An unsigned Exp-Golomb code. */
	uint32_t ReadUe()
	{
		int zeros = 0;

		while (ReadBit() == 0 && m_current < m_end && zeros < 32)
			zeros++;
		return (1 << zeros) + Read(zeros) - 1;
	}

	/* A signed Exp-Golomb code. */
	int ReadSe()
	{
		int code = ReadUe();

		if (code & 1)
			return (code + 1) / 2;
		return -(code / 2);
	}

private:
	const uint8_t *m_current;
	const uint8_t *m_end;
	int m_available;
	static const uint32_t s_mask[33];
};

const uint32_t BeAvcBitReader::s_mask[33] = {
	0x00000000, 0x00000001, 0x00000003, 0x00000007, 0x0000000f, 0x0000001f, 0x0000003f,
	0x0000007f, 0x000000ff, 0x000001ff, 0x000003ff, 0x000007ff, 0x00000fff, 0x00001fff,
	0x00003fff, 0x00007fff, 0x0000ffff, 0x0001ffff, 0x0003ffff, 0x0007ffff, 0x000fffff,
	0x001fffff, 0x003fffff, 0x007fffff, 0x00ffffff, 0x01ffffff, 0x03ffffff, 0x07ffffff,
	0x0fffffff, 0x1fffffff, 0x3fffffff, 0x7fffffff, 0xffffffff
};

static uint32_t beAvcParameterSetHash(const int &id);
static void beAvcDeleteSps(BeAvcSps *sps);
static void beAvcDeletePps(BeAvcPps *pps);

void BeAvcParameterSets::Clear()
{
	if (m_ready) {
		m_spsMap.RemoveAll(true);
		m_ppsMap.RemoveAll(true);
	}
}

void BeAvcParameterSets::Init()
{
	if (m_ready) {
		Clear();
		return;
	}
	if (!m_spsMap.Init(BE_AVC_PARAMETER_SET_BUCKETS, beAvcParameterSetHash, beAvcDeleteSps))
		return;
	if (!m_ppsMap.Init(BE_AVC_PARAMETER_SET_BUCKETS, beAvcParameterSetHash, beAvcDeletePps)) {
		m_spsMap.Term(true);
		return;
	}
	m_ready = true;
}

BeAvcParameterSets::BeAvcParameterSets() : m_ready(false)
{
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	Init();
}

void BeAvcParameterSets::Term()
{
	if (m_ready) {
		m_spsMap.Term(true);
		m_ppsMap.Term(true);
	}
	m_ready = false;
}

BeAvcParameterSets::~BeAvcParameterSets()
{
	Term();
}

int BeAvcParameterSets::PutSps(const uint8_t *nal, SceSize size, const uint8_t *payload,
			       bool *changed)
{
	BeAvcSps *sps;
	uint8_t profileIdc;
	uint8_t levelIdc;
	int id;

	if (!m_ready)
		return -1;
	*changed = false;
	BeAvcBitReader reader(payload, nal + size);

	profileIdc = reader.Read(8);
	reader.Skip(8);
	levelIdc = reader.Read(8);
	id = reader.ReadUe();
	if (id < 0 || id > BE_AVC_MAX_PARAMETER_SET_ID)
		return -1;
	sps = m_spsMap.Get(id);
	if (sps != 0) {
		if (sps->size == size && g_beClibMemcmp(sps->data, nal, size) == 0)
			return id;
		m_spsMap.Remove(id, false);
	}
	sps = static_cast<BeAvcSps *>(beMalloc(sizeof(*sps)));
	if (sps == 0)
		return -1;
	sps->data = static_cast<uint8_t *>(beMalloc(size));
	if (sps->data == 0) {
		beFree(sps);
		return -1;
	}
	g_beClibMemcpy(sps->data, nal, size);
	sps->payload = sps->data + (payload - nal);
	sps->size = size;
	sps->profileIdc = profileIdc;
	sps->levelIdc = levelIdc;
	if (!m_spsMap.Put(id, sps)) {
		beAvcDeleteSps(sps);
		return -1;
	}
	*changed = true;

	/* The high profiles' chroma format, bit depths and scaling lists, which are skipped. */
	if (profileIdc == 100 || profileIdc == 110 || profileIdc == 122 || profileIdc == 144) {
		if (reader.ReadUe() == 3)
			reader.ReadBit();
		reader.ReadUe();
		reader.ReadUe();
		reader.ReadBit();
		if (reader.ReadBit()) {
			for (int list = 0; list < 8; list++) {
				if (reader.ReadBit()) {
					int count = list < 6 ? 16 : 64;
					uint8_t lastScale = 8;
					uint8_t nextScale = 8;

					for (int index = 0; index < count; index++) {
						if (nextScale != 0) {
							nextScale = lastScale + reader.ReadSe();
							if (nextScale != 0)
								lastScale = nextScale;
						}
					}
				}
			}
		}
	}
	sps->log2MaxFrameNum = reader.ReadUe() + 4;
	sps->picOrderCntType = reader.ReadUe();
	if (sps->picOrderCntType == 0)
		sps->log2MaxPicOrderCntLsb = reader.ReadUe() + 4;
	if (sps->picOrderCntType == 1) {
		uint32_t cycle;

		sps->deltaPicOrderAlwaysZero = reader.ReadBit() != 0;
		reader.ReadSe();
		reader.ReadSe();
		cycle = reader.ReadUe();
		for (uint32_t index = 0; index < cycle; index++)
			reader.ReadSe();
	}
	sps->maxNumRefFrames = reader.ReadUe();
	reader.ReadBit();
	sps->width = (reader.ReadUe() + 1) * 16;
	sps->height = (reader.ReadUe() + 1) * 16;
	sps->frameMbsOnly = reader.ReadBit() != 0;
	if (!sps->frameMbsOnly)
		sps->height *= 2;
	return id;
}

int BeAvcParameterSets::PutPps(const uint8_t *nal, SceSize size, const uint8_t *payload,
			       bool *changed)
{
	BeAvcPps *pps;
	int id;
	int spsId;

	if (!m_ready)
		return -1;
	BeAvcBitReader reader(payload, nal + size);

	id = reader.ReadUe();
	spsId = reader.ReadUe();
	*changed = false;
	if (id < 0 || id > BE_AVC_MAX_PARAMETER_SET_ID || spsId < 0 ||
	    spsId > BE_AVC_MAX_PARAMETER_SET_ID)
		return -1;
	pps = m_ppsMap.Get(id);
	if (pps != 0) {
		if (pps->size == size && g_beClibMemcmp(pps->data, nal, size) == 0 &&
		    pps->spsId == spsId)
			return id;
		m_ppsMap.Remove(id, false);
	}
	pps = static_cast<BeAvcPps *>(beMalloc(sizeof(*pps)));
	if (pps == 0)
		return -1;
	pps->data = static_cast<uint8_t *>(beMalloc(size));
	if (pps->data == 0) {
		beFree(pps);
		return -1;
	}
	g_beClibMemcpy(pps->data, nal, size);
	pps->payload = pps->data + (payload - nal);
	pps->size = size;
	pps->spsId = spsId;
	if (!m_ppsMap.Put(id, pps)) {
		beAvcDeletePps(pps);
		return -1;
	}
	*changed = true;
	reader.ReadBit();
	pps->bottomFieldPicOrderInFramePresent = reader.ReadBit() != 0;
	return id;
}

static uint32_t beAvcParameterSetHash(const int &id)
{
	return id & (BE_AVC_PARAMETER_SET_BUCKETS - 1);
}

static void beAvcDeleteSps(BeAvcSps *sps)
{
	if (sps != 0) {
		if (sps->data != 0) {
			beFree(sps->data);
			sps->data = 0;
		}
		beFree(sps);
	}
}

static void beAvcDeletePps(BeAvcPps *pps)
{
	if (pps != 0) {
		if (pps->data != 0) {
			beFree(pps->data);
			pps->data = 0;
		}
		beFree(pps);
	}
}

/* How far past data the next start code can be, when none starts there. */
static inline int beAvcNextPrefix(const uint8_t *data)
{
	if (!data[1] && !data[2] && data[3] == 1)
		return 1;
	if (!data[2])
		return data[3] ? 4 : 2;
	return data[3] ? 4 : 3;
}

/*
 * Finds the first whole NAL unit in the size bytes at data: *nal and *length give it with its
 * start code, *payload what follows its header; *reference is set when its nal_ref_idc is not 0.
 * Returns its type, or BE_AVC_NAL_NONE.
 */
static inline int beAvcNextNal(const uint8_t *data, int size, const uint8_t **nal, int *length,
			       const uint8_t **payload, bool *reference)
{
	const uint8_t *start = 0;
	const uint8_t *pos = data;
	int type = BE_AVC_NAL_NONE;
	bool inNal = false;

	while (&data[size] - pos > 4) {
		if (pos[0] || pos[1] || pos[2] != 1) {
			pos += beAvcNextPrefix(pos);
			continue;
		}
		if (inNal) {
			*nal = start;
			*length = pos - start;
			if (pos[-1] == 0)
				--*length;
			return type;
		}
		start = pos;
		if (pos != data && pos[-1] == 0)
			start = pos - 1;
		*payload = pos + 4;
		type = pos[3] & 0x1f;
		if (pos[3] & 0x60)
			*reference = true;
		pos += 4;
		inNal = true;
	}
	*nal = data;
	*length = 0;
	return BE_AVC_NAL_NONE;
}

/* The little-endian word at data, which need not be aligned. */
static inline uint32_t beAvcWord(const uint8_t *data)
{
	return *reinterpret_cast<const uint32_t *>(data);
}

/* Notes the closed caption data of a registered user data SEI payload of size bytes. */
static inline void beAvcFindCaption(const uint8_t *body, const uint8_t *end, BeAvcFrameState *state)
{
	uint32_t provider = beAvcWord(body) << 8;

	if (provider == BE_AVC_T35_ATSC && state != 0) {
		if (beAvcWord(&body[3]) == BE_AVC_ATSC_IDENTIFIER && body[7] == BE_AVC_CC_DATA) {
			state->caption = &body[8];
			state->captionSize = end - &body[8] - 1;
		}
	} else if (provider == BE_AVC_T35_DIRECTV && state != 0 && body[3] == BE_AVC_CC_DATA) {
		state->caption = &body[5];
		state->captionSize = end - &body[5] - 1;
	}
}

/* Walks the SEI messages of the RBSP from payload to end. */
static inline void beAvcParseSei(const uint8_t *payload, const uint8_t *end, BeAvcFrameState *state)
{
	const uint8_t *pos = payload;

	while (pos < end) {
		int payloadType = *pos++;
		int payloadSize = 0;
		const uint8_t *body;
		uint8_t byte;
		int index;

		do {
			byte = *pos++;
			payloadSize += byte;
		} while (byte == 0xff);
		body = pos;
		for (index = 0; index < payloadSize;) {
			if (pos + 3 >= end)
				break;
			if (index + 3 > payloadSize) {
				index++;
				pos++;
			} else if (!pos[0] && !pos[1] && pos[2] == 3) {
				/* an emulation prevention byte, which the payload size does not count */
				index += 2;
				pos += 3;
			} else if (pos[2]) {
				index += 3;
				pos += 3;
			} else if (pos[1]) {
				index += 2;
				pos += 2;
			} else {
				index++;
				pos++;
			}
		}
		switch (payloadType) {
		case BE_AVC_SEI_USER_DATA_REGISTERED:
			beAvcFindCaption(body, end, state);
			break;
		}
	}
}

/*
 * Finds the next access unit in the size bytes at data, going on from where state left off:
 * *start and *length give it, *keyFrame whether it holds an IDR picture. Returns its length,
 * or 0 while it is not complete.
 */
static int beAvcFindAccessUnit(const uint8_t *data, SceSize size, const uint8_t **start,
			       int *length, bool *keyFrame, BeAvcFrameState *state)
{
	const uint8_t *pos = data;
	const uint8_t *first = 0;
	bool started = false;
	int remaining;

	*keyFrame = false;
	state->unspecifiedNal = false;
	if (state->next >= 0)
		pos = &data[state->next];
	remaining = size - (pos - data);
	if (state->start >= 0) {
		started = true;
		first = &data[state->start];
	}
	if (state->keyFrame)
		*keyFrame = true;
	for (;;) {
		const uint8_t *nal;
		const uint8_t *payload = pos;
		const uint8_t *end;
		uint8_t primaryPicType;
		int nalSize;
		bool reference = false;
		int type = beAvcNextNal(pos, remaining, &nal, &nalSize, &payload, &reference);

		if (type == BE_AVC_NAL_NONE)
			break;
		state->next = nal - data;
		if (nalSize != remaining)
			state->next = nal + nalSize - data;
		primaryPicType = BE_AVC_PRIMARY_PIC_TYPE_NONE;
		if (state->start >= 0)
			primaryPicType = state->primaryPicType;
		end = nal + nalSize;
		switch (type) {
		case BE_AVC_NAL_SLICE:
		case BE_AVC_NAL_SLICE_DATA_A: {
			BeAvcBitReader reader(payload, end);

			reader.ReadUe();
			switch (reader.ReadUe()) {
			case 0:
			case 3:
			case 5:
			case 8:
				state->pictureType = 'P';
				break;
			case 1:
			case 6:
				state->pictureType = 'B';
				break;
			case 2:
			case 4:
			case 7:
			case 9:
				state->pictureType = 'I';
				break;
			default:
				state->pictureType = 'U';
				break;
			}
			break;
		}
		case BE_AVC_NAL_IDR_SLICE:
			*keyFrame = true;
			state->keyFrame = true;
			state->pictureType = 'I';
			break;
		case BE_AVC_NAL_SEI:
			beAvcParseSei(payload, end, state);
			break;
		case BE_AVC_NAL_AUD:
		case BE_AVC_NAL_END_OF_SEQUENCE:
		case BE_AVC_NAL_END_OF_STREAM:
			if (started) {
				*start = first;
				if (primaryPicType == 0 && state->configPos != 0)
					*keyFrame = true;
				*length = pos - first;
				if (type != BE_AVC_NAL_AUD)
					*length = pos + nalSize - first;
				state->start = -1;
				state->next = -1;
				state->primaryPicType = BE_AVC_PRIMARY_PIC_TYPE_NONE;
				state->keyFrame = false;
				return *length;
			}
			if (type == BE_AVC_NAL_AUD && payload != 0) {
				started = true;
				if (state != 0)
					state->primaryPicType = payload[0] >> 5;
			}
			if (first == 0) {
				first = nal;
				state->start = nal - data;
			}
			break;
		case BE_AVC_NAL_UNSPECIFIED:
		case 24:
		case 25:
		case 26:
		case 27:
		case 28:
		case 29:
		case 30:
		case 31:
			state->unspecifiedNal = true;
			break;
		default:
			break;
		}
		pos = end;
		if (size <= static_cast<SceSize>(pos - data)) {
			if (first != 0 && started) {
				int next = state->next - state->start;

				*length = size - (first - data);
				*start = first;
				state->start = 0;
				state->next = next;
				return 0;
			}
			*length = pos - data;
			*start = first;
			if (first != 0) {
				state->next -= state->start;
				state->start = 0;
			} else {
				state->start = -1;
			}
			return 0;
		}
		remaining = size - (pos - data);
	}
	*start = first;
	if (first != 0 && started)
		*length = size - (first - data);
	else
		*length = pos - data;
	if (first != 0) {
		state->next -= state->start;
		state->start = 0;
	} else {
		state->start = -1;
	}
	return 0;
}

static inline void appendCaption(BeMediaFrame *frame, const uint8_t *const &data, const uint16_t &size,
				 BeComponentDescRegistry *registry)
{
	BeComponentLink *link = registry->Create(BE_DESC_KIND_CC_DATA);

	if (!link)
		return;
	BeCcDataRefDesc *desc = static_cast<BeCcDataRefDesc *>(link->m_desc);

	if (!desc) {
		registry->Release(link);
		return;
	}
	desc->m_data.data = data;
	desc->m_data.size = size;
	if (frame->format)
		frame->format->Append(link);
	else
		frame->format = link;
}

static inline void appendVideoSize(BeMediaFrame *frame, const uint16_t &width, const uint16_t &height,
				   BeComponentDescRegistry *registry)
{
	BeComponentLink *link = registry->Create(BE_DESC_KIND_AU_VIDEO_SIZE);

	if (!link)
		return;
	BeAuVideoSizeDesc *desc = static_cast<BeAuVideoSizeDesc *>(link->m_desc);

	if (!desc) {
		registry->Release(link);
		return;
	}
	desc->m_data.width = width;
	desc->m_data.height = height;
	if (frame->format)
		frame->format->Append(link);
	else
		frame->format = link;
}

/* Hands the decoder the parameter sets the access unit refers to but does not carry. */
static inline void appendCodecConfig(BeMediaFrame *frame, const BeAvcSps *sps, const BeAvcPps *pps,
				     bool hasSps, bool hasPps, BeComponentDescRegistry *registry)
{
	BeComponentLink *link = registry->Create(BE_DESC_KIND_AU_CODEC_CONFIG);
	bool copied = false;

	if (!link)
		return;
	BeAuCodecConfigDesc *desc = static_cast<BeAuCodecConfigDesc *>(link->m_desc);

	if (desc != 0) {
		if (hasSps) {
			if (!hasPps && desc->m_data.Allocate(pps->size)) {
				g_beClibMemcpy(desc->m_data.data, pps->data, pps->size);
				copied = true;
			}
		} else if (!hasPps) {
			if (desc->m_data.Allocate(sps->size + pps->size)) {
				g_beClibMemcpy(desc->m_data.data, sps->data, sps->size);
				g_beClibMemcpy(&desc->m_data.data[sps->size], pps->data, pps->size);
				copied = true;
			}
		} else if (desc->m_data.Allocate(sps->size)) {
			g_beClibMemcpy(desc->m_data.data, sps->data, sps->size);
			copied = true;
		}
	}
	if (!copied) {
		registry->Release(link);
		return;
	}
	if (frame->format)
		frame->format->Append(link);
	else
		frame->format = link;
}

BeAvcFrameParser::BeAvcFrameParser() : m_ready(false)
{
	m_height = 0;
	m_width = 0;
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

BeAvcFrameParser::~BeAvcFrameParser()
{
}

void BeAvcFrameParser::Reset(const BeFrameParserOption *option)
{
	m_state.keyFrame = false;
	m_ready = false;
	m_state.start = -1;
	m_state.next = -1;
	m_state.primaryPicType = BE_AVC_PRIMARY_PIC_TYPE_NONE;
	m_state.configPos = 0;
	m_state.reserved = 0;
	m_state.sliceStart = -1;
	m_state.data = 0;
	m_state.caption = 0;
	m_state.captionSize = 0;
}

int BeAvcFrameParser::Parse(BeMediaFrame *frame, bool final)
{
	const uint8_t *start = 0;
	int length = frame->size;
	bool keyFrame = false;
	int result = -1;

	if (static_cast<SceUInt32>(m_state.start) >= frame->size || m_state.data != frame->data) {
		m_state.data = frame->data;
		m_state.start = -1;
		m_state.next = -1;
		m_state.keyFrame = false;
	}
	if (beAvcFindAccessUnit(frame->data, frame->size, &start, &length, &keyFrame, &m_state) > 0) {
		if (m_ready || keyFrame) {
			BeComponentDescRegistry *registry;

			if (!m_ready)
				m_ready = true;
			registry = g_beComponentDescRegistry;
			if (registry && m_state.caption && m_state.captionSize) {
				appendCaption(frame, m_state.caption, m_state.captionSize, registry);
				m_state.caption = 0;
				m_state.captionSize = 0;
			}
			int spsId = m_state.spsId;

			if (spsId != -1) {
				BeAvcSps *sps = m_parameterSets.m_spsMap.Get(spsId);

				if (sps != 0 && (sps->width != m_width || sps->height != m_height)) {
					if (registry)
						appendVideoSize(frame, sps->width, sps->height, registry);
					m_width = sps->width;
					m_height = sps->height;
				}
			}
			if (m_state.configPos != 0) {
				int configSpsId = m_state.spsId;
				BeAvcSps *sps = m_parameterSets.m_spsMap.Get(configSpsId);

				if (sps != 0) {
					int configPpsId = m_state.ppsId;
					BeAvcPps *pps = m_parameterSets.m_ppsMap.Get(configPpsId);

					if (pps != 0 && registry)
						appendCodecConfig(frame, sps, pps, m_state.hasSps,
								  m_state.hasPps, registry);
				}
			}
			result = 0;
			m_state.start = -1;
			m_state.next = -1;
			m_state.configPos = 0;
			m_state.data = 0;
			m_state.keyFrame = false;
		}
	} else if (m_ready || start) {
		result = start ? 1 : -1;
	}
	if (result == -1) {
		if (start)
			length += start - frame->data;
		start = frame->data;
		m_state.start = -1;
		m_state.next = -1;
		m_state.configPos = 0;
		m_state.data = 0;
		m_state.keyFrame = false;
		m_state.caption = 0;
		m_state.captionSize = 0;
		if (!length)
			length = frame->size;
	}
	frame->data = start;
	frame->size = length;
	frame->type = m_state.pictureType;
	if (result == -1 || result == 0)
		m_state.pictureType = 'U';
	return result;
}

/*
 * Looks through the NAL units from data up to the slice of size bytes at slice for the parameter
 * sets with spsId and ppsId; *hasSps and *hasPps tell which it found. Returns where the parameter
 * sets belong, after the delimiter or the last parameter set, or 0 when both are there.
 */
static __attribute__((noinline)) const uint8_t *beAvcFindParameterSets(const uint8_t *data, const uint8_t *slice,
					     int sliceSize, int spsId, int ppsId, bool *hasSps,
					     bool *hasPps)
{
	const uint8_t *position = 0;

	*hasPps = false;
	*hasSps = false;
	if (!data)
		return position;
	while (data < slice) {
		const uint8_t *nal;
		const uint8_t *payload = data;
		int length;
		bool reference = false;
		int type = beAvcNextNal(data, &slice[sliceSize] - data, &nal, &length, &payload,
					&reference);

		data = nal + length;
		if (type == BE_AVC_NAL_AUD)
			position = data;
		if (type == BE_AVC_NAL_SPS) {
			/* seq_parameter_set_id follows profile_idc, the constraint flags and level_idc */
			BeAvcBitReader reader(&payload[3], data);

			if (static_cast<int>(reader.ReadUe()) == spsId)
				*hasSps = true;
			position = data;
		}
		if (type == BE_AVC_NAL_PPS) {
			BeAvcBitReader reader(payload, data);

			if (static_cast<int>(reader.ReadUe()) == ppsId)
				*hasPps = true;
			position = data;
		}
	}
	if (*hasSps && *hasPps)
		return 0;
	return position;
}

/*
 * Whether the slice of size bytes at slice starts a new picture after the one whose slice is at
 * previous: the tests of the first slice of a primary coded picture in ITU-T H.264 7.4.1.2.4.
 */
static int beAvcIsNewPicture(const uint8_t *previous, const uint8_t *slice, int size,
			     BeAvcParameterSets *sets)
{
	const uint8_t *end = &slice[size];
	const uint8_t *previousStart = 0;
	const uint8_t *previousPayload = 0;
	const uint8_t *payload = 0;
	int previousSize = 0;
	uint8_t previousType = 0;
	uint8_t previousRefIdc = 0;
	uint8_t type = 0;
	uint8_t refIdc = 0;
	bool inNal = false;
	int offset;

	for (offset = 0; offset < end - previous - 4;) {
		const uint8_t *pos = &previous[offset];

		if (pos[0] || pos[1] || pos[2] != 1) {
			offset += beAvcNextPrefix(pos);
			continue;
		}
		if (inNal) {
			previousSize = pos - previousStart;
			if (pos[-1] == 0)
				previousSize--;
			break;
		}
		previousStart = pos;
		if (pos != previous && pos[-1] == 0)
			previousStart = pos - 1;
		previousType = pos[3] & 0x1f;
		previousPayload = pos + 4;
		previousRefIdc = (pos[3] >> 5) & 3;
		offset += 4;
		inNal = true;
	}
	for (offset = 0; offset < end - slice - 4;) {
		const uint8_t *pos = &slice[offset];

		if (!pos[0] && !pos[1] && pos[2] == 1) {
			type = pos[3] & 0x1f;
			refIdc = (pos[3] >> 5) & 3;
			payload = pos + 4;
			break;
		}
		offset += beAvcNextPrefix(pos);
	}
	if ((previousType == BE_AVC_NAL_IDR_SLICE && type != BE_AVC_NAL_IDR_SLICE) ||
	    (previousType != BE_AVC_NAL_IDR_SLICE && type == BE_AVC_NAL_IDR_SLICE) ||
	    (previousRefIdc == 0 && refIdc != 0) || (previousRefIdc != 0 && refIdc == 0))
		return 1;

	BeAvcBitReader previousReader(previousPayload, &previous[previousSize]);
	BeAvcBitReader reader(payload, end);
	int previousPpsId;
	int ppsId;

	/* first_mb_in_slice and slice_type */
	previousReader.ReadUe();
	reader.ReadUe();
	previousReader.ReadUe();
	reader.ReadUe();
	previousPpsId = previousReader.ReadUe();
	ppsId = reader.ReadUe();
	if (previousPpsId != ppsId)
		return 1;

	BeAvcPps *pps = sets->GetPps(previousPpsId);
	BeAvcSps *sps = 0;

	if (pps != 0)
		sps = sets->GetSps(sets->GetPps(previousPpsId)->spsId);
	if (sps == 0 || pps == 0) {
		/* without the parameter sets, frame_num is taken to have 16 bits */
		if (previousReader.Read(16) != reader.Read(16))
			return 1;
		return 0;
	}
	uint32_t previousFieldPic = 0;

	if (previousReader.Read(sps->log2MaxFrameNum) != reader.Read(sps->log2MaxFrameNum))
		return 1;
	if (!sps->frameMbsOnly) {
		previousFieldPic = previousReader.ReadBit();
		if (previousFieldPic != reader.ReadBit())
			return 1;
		if (previousFieldPic && previousReader.ReadBit() != reader.ReadBit())
			return 1;
	}
	if (previousType == BE_AVC_NAL_IDR_SLICE && previousReader.ReadUe() != reader.ReadUe())
		return 1;
	if (sps->picOrderCntType == 0) {
		if (previousReader.Read(sps->log2MaxPicOrderCntLsb) !=
		    reader.Read(sps->log2MaxPicOrderCntLsb))
			return 1;
		if (pps->bottomFieldPicOrderInFramePresent && !previousFieldPic &&
		    previousReader.ReadSe() != reader.ReadSe())
			return 1;
	}
	if (sps->picOrderCntType == 1 && sps->deltaPicOrderAlwaysZero) {
		if (previousReader.ReadSe() != reader.ReadSe())
			return 1;
		if (pps->bottomFieldPicOrderInFramePresent && !previousFieldPic &&
		    previousReader.ReadSe() != reader.ReadSe())
			return 1;
	}
	return 0;
}

/*
 * Notes where the parameter sets of the IDR picture whose slice of size bytes is at slice belong
 * in the access unit from first, and makes it a key frame when it has them or they can be added.
 */
static inline void beAvcFindConfig(BeAvcFrameState *state, BeAvcParameterSets *sets,
				   const BeAvcPps *pps, const uint8_t *first, const uint8_t *slice,
				   int size, bool *keyFrame)
{
	int spsId = pps != 0 ? pps->spsId : -1;

	state->spsId = spsId;
	if (sets->GetSps(spsId) == 0 || sets->GetPps(state->ppsId) == 0)
		return;
	state->configPos = beAvcFindParameterSets(first, slice, size, state->spsId, state->ppsId,
						  &state->hasSps, &state->hasPps);
	if (state->configPos != 0 || (state->hasSps && state->hasPps)) {
		*keyFrame = true;
		state->keyFrame = true;
	}
}

/* Hands out the access unit from first to end and starts the search for the next one. */
static inline int beAvcEndAccessUnit(BeAvcFrameState *state, const uint8_t *first,
				     const uint8_t *end, uint8_t primaryPicType,
				     const uint8_t **start, int *length, bool *keyFrame)
{
	*start = first;
	if (primaryPicType == 0 && state->configPos != 0)
		*keyFrame = true;
	*length = end - first;
	state->start = -1;
	state->next = -1;
	state->primaryPicType = BE_AVC_PRIMARY_PIC_TYPE_NONE;
	state->sliceStart = -1;
	state->keyFrame = false;
	return *length;
}

int BeAvcFrameParser::FindAccessUnit(const uint8_t *data, SceSize size, const uint8_t **start,
				     int *length, bool *keyFrame)
{
	const uint8_t *pos = data;
	const uint8_t *first = 0;
	const uint8_t *slice = 0;
	bool started = false;
	int remaining;

	*keyFrame = false;
	m_state.unspecifiedNal = false;
	if (m_state.next >= 0)
		pos = &data[m_state.next];
	remaining = size - (pos - data);
	if (m_state.start >= 0) {
		first = &data[m_state.start];
		started = true;
		if (m_state.sliceStart > 0)
			slice = &data[m_state.sliceStart];
	}
	if (m_state.keyFrame)
		*keyFrame = true;
	for (;;) {
		const uint8_t *nal;
		const uint8_t *payload = pos;
		const uint8_t *end;
		uint8_t primaryPicType;
		int nalSize;
		bool reference = false;
		bool changed;
		int type = beAvcNextNal(pos, remaining, &nal, &nalSize, &payload, &reference);

		if (type == BE_AVC_NAL_NONE)
			break;
		m_state.next = nal - data;
		if (nalSize != remaining)
			m_state.next = nal + nalSize - data;
		changed = false;
		primaryPicType = BE_AVC_PRIMARY_PIC_TYPE_NONE;
		if (m_state.start >= 0)
			primaryPicType = m_state.primaryPicType;
		end = nal + nalSize;
		switch (type) {
		case BE_AVC_NAL_UNSPECIFIED:
		case 24:
		case 25:
		case 26:
		case 27:
		case 28:
		case 29:
		case 30:
		case 31:
			m_state.unspecifiedNal = true;
			break;
		case BE_AVC_NAL_SLICE:
		case BE_AVC_NAL_SLICE_DATA_A: {
			if (!started) {
				m_state.start = nal - data;
				slice = nal;
				first = nal;
				m_state.sliceStart = nal - data;
				started = true;
			} else if (!slice) {
				m_state.sliceStart = nal - data;
				slice = nal;
			} else if (beAvcIsNewPicture(slice, nal, nalSize, &m_parameterSets)) {
				return beAvcEndAccessUnit(&m_state, first, pos, primaryPicType, start,
							  length, keyFrame);
			}

			BeAvcBitReader reader(payload, end);
			uint32_t sliceType;
			int ppsId;
			BeAvcPps *pps;

			reader.ReadUe();
			sliceType = reader.ReadUe();
			ppsId = reader.ReadUe();
			m_state.ppsId = ppsId;
			pps = m_parameterSets.GetPps(ppsId);
			m_state.spsId = pps != 0 ? pps->spsId : -1;
			switch (sliceType) {
			case 0:
			case 3:
			case 5:
			case 8:
				m_state.pictureType = 'P';
				break;
			case 1:
			case 6:
				m_state.pictureType = 'B';
				break;
			case 2:
			case 4:
			case 7:
			case 9:
				m_state.pictureType = 'I';
				if (!m_ready && reference)
					beAvcFindConfig(&m_state, &m_parameterSets, pps, first, nal,
							nalSize, keyFrame);
				break;
			default:
				m_state.pictureType = 'U';
				break;
			}
			break;
		}
		case BE_AVC_NAL_IDR_SLICE:
			if (!started) {
				m_state.start = nal - data;
				slice = nal;
				first = nal;
				m_state.sliceStart = nal - data;
				started = true;
			} else if (!slice) {
				m_state.sliceStart = nal - data;
				slice = nal;
			} else if (beAvcIsNewPicture(slice, nal, nalSize, &m_parameterSets)) {
				return beAvcEndAccessUnit(&m_state, first, pos, primaryPicType, start,
							  length, keyFrame);
			}
			if (!m_ready && reference) {
				BeAvcBitReader reader(payload, end);
				int ppsId;

				reader.ReadUe();
				reader.ReadUe();
				ppsId = reader.ReadUe();
				m_state.ppsId = ppsId;
				beAvcFindConfig(&m_state, &m_parameterSets,
						m_parameterSets.GetPps(ppsId), first, nal, nalSize,
						keyFrame);
			}
			m_state.pictureType = 'I';
			break;
		case BE_AVC_NAL_SEI:
			if (!started) {
				m_state.start = nal - data;
				first = nal;
				started = true;
				if (slice)
					m_state.sliceStart = slice - data;
			} else if (slice) {
				return beAvcEndAccessUnit(&m_state, first, pos, primaryPicType, start,
							  length, keyFrame);
			}
			beAvcParseSei(payload, end, &m_state);
			break;
		case BE_AVC_NAL_SPS:
			m_parameterSets.PutSps(nal, nalSize, payload, &changed);
			if (!started) {
				m_state.start = nal - data;
				first = nal;
				started = true;
				if (slice)
					m_state.sliceStart = slice - data;
			} else if (slice) {
				return beAvcEndAccessUnit(&m_state, first, pos, primaryPicType, start,
							  length, keyFrame);
			}
			break;
		case BE_AVC_NAL_PPS:
			m_parameterSets.PutPps(nal, nalSize, payload, &changed);
			if (!started) {
				m_state.start = nal - data;
				first = nal;
				started = true;
				if (slice)
					m_state.sliceStart = slice - data;
			} else if (slice) {
				return beAvcEndAccessUnit(&m_state, first, pos, primaryPicType, start,
							  length, keyFrame);
			}
			break;
		case BE_AVC_NAL_AUD:
		case BE_AVC_NAL_END_OF_SEQUENCE:
		case BE_AVC_NAL_END_OF_STREAM:
			if (!started) {
				if (type == BE_AVC_NAL_AUD && payload != 0) {
					m_state.primaryPicType = payload[0] >> 5;
					started = true;
				}
				if (first == 0) {
					m_state.start = nal - data;
					first = nal;
					m_state.sliceStart = -1;
					slice = 0;
				}
			} else if (slice) {
				*start = first;
				if (primaryPicType == 0 && m_state.configPos != 0)
					*keyFrame = true;
				*length = pos - first;
				if (type != BE_AVC_NAL_AUD)
					*length = pos - first + nalSize;
				m_state.start = -1;
				m_state.next = -1;
				m_state.primaryPicType = BE_AVC_PRIMARY_PIC_TYPE_NONE;
				m_state.sliceStart = -1;
				m_state.keyFrame = false;
				return *length;
			}
			break;
		default:
			break;
		}
		pos = end;
		if (size <= static_cast<SceSize>(pos - data)) {
			if (first != 0 && started) {
				int next = m_state.next - m_state.start;

				*length = size - (first - data);
				*start = first;
				m_state.start = 0;
				m_state.next = next;
				return 0;
			}
			*length = pos - data;
			*start = first;
			if (first != 0) {
				m_state.next -= m_state.start;
				m_state.start = 0;
			} else {
				m_state.start = -1;
			}
			return 0;
		}
		remaining = size - (pos - data);
	}
	*start = first;
	if (first != 0 && started)
		*length = size - (first - data);
	else
		*length = pos - data;
	if (first != 0) {
		m_state.next -= m_state.start;
		m_state.start = 0;
	} else {
		m_state.start = -1;
	}
	return 0;
}

BeAvcUnitParser::BeAvcUnitParser() : m_ready(false)
{
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	m_height = 0;
	m_width = 0;
}

BeAvcUnitParser::~BeAvcUnitParser()
{
}

void BeAvcUnitParser::Reset(const BeFrameParserOption *option)
{
}

/*
 * The frame holds one access unit: keeps the parameter sets it carries, takes its picture type
 * and closed captions, and hands it out once the stream has started at a key frame.
 */
int BeAvcUnitParser::Parse(BeMediaFrame *frame, bool final)
{
	const uint8_t *pos = frame->data;
	const uint8_t *end = &frame->data[frame->size];
	const uint8_t *limit = &frame->data[frame->size - 4];
	const uint8_t *nal = 0;
	const uint8_t *payload = 0;
	const uint8_t *caption = 0;
	uint16_t captionSize = 0;
	uint16_t width = m_width;
	uint16_t height = m_height;
	uint8_t type = BE_AVC_NAL_NONE;
	int spsId = -1;		/* of the parameter sets the frame carries */
	int ppsId = -1;
	int slicePpsId = -1;	/* of the parameter set the slices refer to */
	bool picture = false;
	bool keyFrame = false;
	bool needConfig = false;
	bool changed;
	int result = final ? -1 : 1;
	BeComponentDescRegistry *registry;

	frame->type = 'U';
	while (pos < limit) {
		if (pos[0] || pos[1] || pos[2] != 1) {
			pos += beAvcNextPrefix(pos);
			continue;
		}
		/* the NAL unit before this start code is whole now */
		switch (type) {
		case BE_AVC_NAL_SPS:
			spsId = m_parameterSets.PutSps(nal, pos - nal, payload, &changed);
			break;
		case BE_AVC_NAL_PPS:
			ppsId = m_parameterSets.PutPps(nal, pos - nal, payload, &changed);
			break;
		}
		type = pos[3] & 0x1f;
		nal = pos;
		payload = pos + 4;
		switch (type) {
		case BE_AVC_NAL_SLICE:
		case BE_AVC_NAL_SLICE_DATA_A: {
			BeAvcBitReader reader(payload, end);
			uint32_t sliceType;
			BeAvcPps *pps;

			reader.ReadUe();
			sliceType = reader.ReadUe();
			slicePpsId = reader.ReadUe();
			pps = m_parameterSets.GetPps(slicePpsId);
			if (pps != 0) {
				BeAvcSps *sps = m_parameterSets.GetSps(pps->spsId);

				if (sps != 0) {
					width = sps->width;
					height = sps->height;
				}
			}
			switch (sliceType) {
			case 0:
			case 3:
			case 5:
			case 8:
				picture = true;
				frame->type = 'P';
				break;
			case 1:
			case 6:
				picture = true;
				frame->type = 'B';
				break;
			case 2:
			case 4:
			case 7:
			case 9:
				picture = true;
				frame->type = 'I';
				break;
			default:
				frame->type = 'U';
				picture = false;
				break;
			}
			break;
		}
		case BE_AVC_NAL_IDR_SLICE: {
			BeAvcBitReader reader(payload, end);
			BeAvcPps *pps;

			reader.ReadUe();
			reader.ReadUe();
			slicePpsId = reader.ReadUe();
			pps = m_parameterSets.GetPps(slicePpsId);
			if (pps != 0) {
				BeAvcSps *sps = m_parameterSets.GetSps(pps->spsId);

				if (sps != 0) {
					width = sps->width;
					height = sps->height;
				}
			}
			frame->type = 'I';
			keyFrame = true;
			picture = true;
			break;
		}
		case BE_AVC_NAL_SEI: {
			const uint8_t *sei = payload;

			while (sei < limit) {
				int payloadType = *sei++;
				uint32_t payloadSize = 0;
				const uint8_t *body;
				uint32_t index;
				uint8_t byte;

				do {
					byte = *sei++;
					payloadSize += byte;
				} while (byte == 0xff);
				if (&sei[payloadSize] > limit)
					break;
				body = sei;
				for (index = 0; index < payloadSize;) {
					if (sei + 3 >= limit)
						break;
					if (index + 3 > payloadSize) {
						index++;
						sei++;
					} else if (!sei[0] && !sei[1] && sei[2] == 3) {
						/* an emulation prevention byte */
						index += 2;
						sei += 3;
					} else if (sei[2]) {
						index += 3;
						sei += 3;
					} else if (sei[1]) {
						index += 2;
						sei += 2;
					} else {
						index++;
						sei++;
					}
				}
				if (payloadType == BE_AVC_SEI_USER_DATA_REGISTERED) {
					uint32_t provider = beAvcWord(body) << 8;

					if (provider == BE_AVC_T35_ATSC) {
						if (beAvcWord(&body[3]) == BE_AVC_ATSC_IDENTIFIER &&
						    body[7] == BE_AVC_CC_DATA) {
							caption = &body[8];
							captionSize = sei - &body[8];
						}
					} else if (provider == BE_AVC_T35_DIRECTV &&
						   body[3] == BE_AVC_CC_DATA) {
						caption = &body[5];
						captionSize = sei - &body[5];
					}
				}
			}
			break;
		}
		default:
			break;
		}
		pos = payload;
	}
	if (picture) {
		if (!m_ready) {
			BeAvcPps *pps = m_parameterSets.GetPps(slicePpsId);

			if (pps != 0 &&
			    m_parameterSets.GetSps(m_parameterSets.GetPps(slicePpsId)->spsId) != 0 &&
			    frame->type == 'I') {
				/* the stream starts here: the decoder needs the parameter sets it lacks */
				if (ppsId != slicePpsId)
					needConfig = true;
				m_ready = true;
			}
		}
		if (keyFrame || m_ready) {
			result = 0;
			if (!m_ready)
				m_ready = true;
		}
	}
	if (result != 0)
		return result;
	registry = g_beComponentDescRegistry;
	if (caption && captionSize && registry)
		appendCaption(frame, caption, captionSize, registry);
	if (m_width != width || m_height != height) {
		if (registry)
			appendVideoSize(frame, width, height, registry);
		m_width = width;
		m_height = height;
	}
	if (needConfig) {
		int configSpsId = m_parameterSets.GetPps(slicePpsId)->spsId;
		BeAvcSps *sps = m_parameterSets.GetSps(configSpsId);
		BeAvcPps *pps = m_parameterSets.GetPps(slicePpsId);

		if (registry)
			appendCodecConfig(frame, sps, pps, spsId == configSpsId, ppsId == slicePpsId,
					  registry);
	}
	return result;
}
