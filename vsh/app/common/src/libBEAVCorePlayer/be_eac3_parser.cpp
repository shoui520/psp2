/* Enhanced AC-3 independent and dependent substreams. */
#include "be_frame_parser.h"

static const int s_eac3BitRates[] = {
	32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 384, 448, 512, 576, 640
};

struct BeEac3Header {
	uint8_t streamType;
	uint8_t substreamId;
	uint16_t frameSizeCode;
	uint8_t frequencyCode;
	uint8_t blockCode;
	uint8_t bitstreamId;

	void Read(const uint8_t *data)
	{
		g_beClibMemset(this, 0, sizeof(*this));
		streamType = data[2] >> 6;
		substreamId = (data[2] >> 3) & 7;
		frameSizeCode = ((data[2] & 7) << 8) | data[3];
		frequencyCode = data[4] >> 6;
		blockCode = (data[4] >> 4) & 3;
		bitstreamId = data[5] >> 3;
	}
};

struct BeAc3SizeCode {
	uint8_t frequency;
	uint8_t size;

	unsigned int Read(const uint8_t *data)
	{
		g_beClibMemset(this, 0, sizeof(*this));
		frequency = data[4] >> 6;
		size = data[4] & 63;
		unsigned int index = size >> 1;
		if (index >= sizeof(s_eac3BitRates) / sizeof(s_eac3BitRates[0]))
			return 0;
		int rate = s_eac3BitRates[index];
		switch (frequency) {
		case 0:
			return 4 * rate;
		case 1:
			return 2 * (320 * rate / 147 + size % 2);
		case 2:
			return 6 * rate;
		default:
			return 0;
		}
	}
};

BeEac3FrameParser::BeEac3FrameParser()
{
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

BeEac3FrameParser::~BeEac3FrameParser()
{
}

void BeEac3FrameParser::Reset(const BeFrameParserOption *option)
{
}

int BeEac3FrameParser::Parse(BeMediaFrame *frame, bool final)
{
	const uint8_t *start = frame->data;
	unsigned int length = frame->size;
	if (length <= 6)
		return 1;

	unsigned int step = 1;
	bool independent = false;
	for (unsigned int offset = 0; offset < length - 6; offset += step) {
		const uint8_t *data = &start[offset];
		if (data[0] != 0x0b || data[1] != 0x77)
			continue;

		BeEac3Header header;
		header.Read(data);
		unsigned int available = length - offset;
		unsigned int size;
		if (header.bitstreamId <= 8 && header.frequencyCode < 3) {
			BeAc3SizeCode code;
			size = code.Read(data);
			if (!size)
				continue;
		} else {
			if (header.bitstreamId <= 10 || header.bitstreamId > 16) {
				frame->data = 0;
				frame->size = offset;
				return -1;
			}
			size = 2 * (header.frameSizeCode + 1);
			switch (header.streamType) {
			case 0:
				step = size;
				if (header.substreamId)
					continue;
				if (independent)
					return 0;
				independent = true;
				break;
			case 1:
				if (independent) {
					if (size > available) {
						frame->size = available;
						return 1;
					}
					frame->size += size;
				}
				step = size;
				continue;
			case 2:
				if (independent)
					return 0;
				break;
			default:
				frame->data = 0;
				frame->size = offset + size;
				return -1;
			}
		}
		frame->data = data;
		if (size > available) {
			frame->size = available;
			return 1;
		}
		frame->size = size;
		frame->type = BE_FRAME_INTRA;
		if (header.bitstreamId <= 8 || header.streamType == 2)
			return 0;
	}
	if (independent)
		return 0;
	frame->data = 0;
	frame->size = length;
	return -1;
}

BeEac3UnitParser::BeEac3UnitParser()
{
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

BeEac3UnitParser::~BeEac3UnitParser()
{
}

void BeEac3UnitParser::Reset(const BeFrameParserOption *option)
{
}

int BeEac3UnitParser::Parse(BeMediaFrame *frame, bool final)
{
	if (final) {
		frame->type = BE_FRAME_INTRA;
		return 0;
	}
	frame->type = 'U';
	return 1;
}
