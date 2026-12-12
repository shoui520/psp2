/* MPEG video picture boundaries, sequence changes and ATSC caption data. */
#include "be_frame_parser.h"
#include "be_cc_component.h"

enum BeMpegStartCode {
	BE_MPEG_PICTURE = 0,
	BE_MPEG_USER_DATA = 0xb2,
	BE_MPEG_SEQUENCE = 0xb3,
	BE_MPEG_SEQUENCE_END = 0xb7,
	BE_MPEG_GROUP = 0xb8
};

static inline bool isPictureBoundary(uint8_t code)
{
	return code == BE_MPEG_GROUP || code == BE_MPEG_SEQUENCE_END ||
	       code == BE_MPEG_PICTURE || code == BE_MPEG_SEQUENCE;
}

static inline char pictureType(uint8_t type)
{
	switch (type) {
	case 1: return 'I';
	case 2: return 'P';
	case 3: return 'B';
	default: return 'U';
	}
}

static inline int nextPrefix(const uint8_t *data)
{
	if (!data[1] && !data[2] && data[3] == 1)
		return 1;
	if (!data[3])
		return data[2] ? 3 : 2;
	return 4;
}

static inline bool isCaptionId(const uint8_t *data)
{
	return data[0] == 'G' && data[1] == 'A' && data[2] == '9' && data[3] == '4';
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

BeMpegVideoFrameParser::BeMpegVideoFrameParser()
{
	m_ready = false;
	m_mode = 'N';
	m_pictures = 0;
	m_userDataState = 0;
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

BeMpegVideoFrameParser::~BeMpegVideoFrameParser()
{
}

void BeMpegVideoFrameParser::Reset(const BeFrameParserOption *option)
{
	m_type = 0;
	m_ready = false;
	m_pictures = 0;
	m_userDataState = 0;
	m_start = -1;
	m_next = -1;
	m_expected = 0;
	m_caption.data = 0;
	m_caption.size = 0;
	if (option && option->kind == 2)
		m_mode = option->mode;
}

int BeMpegVideoFrameParser::FindPicture(const uint8_t *data, int length, const uint8_t **start,
					int *size, uint8_t *type)
{
	const uint8_t *first = 0;
	bool found = false;
	*type = 0;
	if (m_start >= 0) {
		if (m_start < length) {
			first = &data[m_start];
			*type = m_type;
			found = m_type != 0;
		} else {
			m_type = 0;
			m_start = m_next = -1;
		}
	}
	int offset = m_next < 0 ? 0 : m_next;
	while (offset < length - 4) {
		const uint8_t *pos = &data[offset];
		if (pos[0] || pos[1] || pos[2] != 1) {
			if (m_userDataState == 1) {
				if (isCaptionId(pos)) {
					m_userDataState = 2;
					offset += 4;
				} else {
					m_userDataState = 0;
				}
			} else if (m_userDataState == 2) {
				if (*pos == 3) {
					m_caption.data = &pos[1];
					offset += 2;
				}
				m_userDataState = 0;
			} else {
				offset += nextPrefix(pos);
			}
			continue;
		}
		if (m_caption.data && m_caption.size)
			m_caption.size = pos - m_caption.data;
		uint8_t code = pos[3];
		if (isPictureBoundary(code)) {
			if (found) {
				if (code == BE_MPEG_SEQUENCE_END)
					pos += 4;
				*start = first;
				*size = pos - first;
				m_start = m_next = -1;
				m_type = 0;
				return *size;
			}
			if (code == BE_MPEG_PICTURE && offset + 5 < length) {
				found = true;
				*type = (pos[5] >> 3) & 7;
				m_temporalReference = (pos[4] << 2) | (pos[5] >> 6);
			}
			if (!first)
				first = pos;
		} else if (code == BE_MPEG_USER_DATA) {
			m_userDataState = 1;
		}
		offset += 4;
	}
	*start = first;
	if (first) {
		*size = length - (first - data);
		m_start = 0;
		m_next = offset - (first - data);
		m_type = *type;
	} else {
		*size = offset;
		m_type = 0;
		m_start = m_next = -1;
	}
	return 0;
}

int BeMpegVideoFrameParser::Parse(BeMediaFrame *frame, bool final)
{
	const uint8_t *start = 0;
	int size = frame->size;
	uint8_t type = 0;
	int result = -1;
	if (static_cast<unsigned int>(m_start) >= frame->size) {
		m_start = m_next = -1;
		m_type = 0;
	}
	if (FindPicture(frame->data, size, &start, &size, &type) <= 0) {
		if (start)
			result = 1;
	} else {
		result = 0;
		if (!m_ready) {
			if (m_pictures < 2) {
				if ((!m_pictures && type == 1) ||
				    (m_pictures == 1 && (type == 1 || type == 2) && m_temporalReference >= m_expected)) {
					if (!m_pictures)
						m_expected = (m_temporalReference + 1) % 1024;
					++m_pictures;
				} else {
					result = -1;
				}
			}
			if (m_pictures >= 2 || (m_mode != 'N' && type == 1))
				m_ready = true;
		}
		if (result == 0) {
			if (m_caption.data && m_caption.size && g_beComponentDescRegistry) {
				appendCaption(frame, m_caption.data, m_caption.size, g_beComponentDescRegistry);
				m_caption.data = 0;
				m_caption.size = 0;
			}
			m_start = -1;
			m_type = 0;
		}
	}
	if (result == -1) {
		if (start)
			size += start - frame->data;
		start = frame->data;
		m_start = m_next = -1;
		m_type = 0;
		m_caption.data = 0;
		m_caption.size = 0;
		if (!size)
			size = frame->size;
	}
	frame->data = start;
	frame->size = size;
	frame->type = pictureType(type);
	return result;
}

BeMpegVideoUnitParser::BeMpegVideoUnitParser()
{
	m_ready = false;
	m_mode = 'N';
	m_pictures = 0;
	m_expected = 0;
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

BeMpegVideoUnitParser::~BeMpegVideoUnitParser()
{
}

void BeMpegVideoUnitParser::Reset(const BeFrameParserOption *option)
{
	m_ready = false;
	m_pictures = 0;
	m_expected = 0;
	if (option && option->kind == 2)
		m_mode = option->mode;
}

int BeMpegVideoUnitParser::Parse(BeMediaFrame *frame, bool final)
{
	frame->type = 'U';
	const uint8_t *caption = 0;
	int captionSize = 0;
	uint16_t reference = 0xffff;
	uint8_t type = 0;
	int length = frame->size;
	int offset = 0;
	while (offset < length - 4 && final) {
		const uint8_t *pos = &frame->data[offset];
		if (pos[0] || pos[1] || pos[2] != 1) {
			offset += nextPrefix(pos);
			continue;
		}
		if (caption && !captionSize)
			captionSize = pos - caption;
		if (pos[3] == BE_MPEG_PICTURE && offset + 5 < length) {
			reference = (pos[4] << 2) | (pos[5] >> 6);
			type = (pos[5] >> 3) & 7;
		} else if (pos[3] == BE_MPEG_USER_DATA && offset + 10 < length - 4 && isCaptionId(&pos[4])) {
			offset += 8;
			if (pos[8] == 3) {
				caption = &pos[9];
				offset += 2;
			}
			continue;
		}
		offset += 4;
	}
	if (caption && !captionSize)
		captionSize = &frame->data[offset] - caption;
	if (!type)
		return final ? -1 : 1;
	frame->type = pictureType(type);
	int result = 0;
	if (!m_ready) {
		if (m_pictures < 2) {
			if ((!m_pictures && type == 1) ||
			    (m_pictures == 1 && (type == 2 || type == 3) && reference >= m_expected)) {
				if (!m_pictures)
					m_expected = (reference + 1) % 1024;
				++m_pictures;
			} else {
				result = -1;
			}
		}
		if (m_pictures >= 2 || m_mode == 'T')
			m_ready = true;
	}
	if (!result && caption && captionSize && g_beComponentDescRegistry)
		appendCaption(frame, caption, captionSize, g_beComponentDescRegistry);
	return result;
}
