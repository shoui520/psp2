/* AC-3 frames in a byte stream and in an already delimited access unit. */
#include "be_frame_parser.h"

static const int s_ac3BitRates[] = {
	32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 384, 448, 512, 576, 640
};
static const int s_ac3SampleRates[] = { 48000, 44100, 32000 };

struct BeAc3SyncInfo {
	uint8_t sync[2];
	uint8_t crc[2];
	unsigned int frequencyCode;
	unsigned int frameSizeCode;

	void Read(const uint8_t *data)
	{
		g_beClibMemset(this, 0, sizeof(*this));
		sync[0] = data[0];
		sync[1] = data[1];
		crc[0] = data[2];
		crc[1] = data[3];
		frequencyCode = data[4] >> 6;
		frameSizeCode = data[4] & 63;
	}

	unsigned int FrameSize() const
	{
		unsigned int index = frameSizeCode >> 1;
		if (index >= sizeof(s_ac3BitRates) / sizeof(s_ac3BitRates[0]))
			return 0;
		int rate = s_ac3BitRates[index];
		switch (frequencyCode) {
		case 0:
			return 4 * rate;
		case 1:
			return 2 * (320 * rate / 147 + (frameSizeCode & 1));
		case 2:
			return 6 * rate;
		default:
			return 0;
		}
	}

	void SetFormat(BeMediaFrame *frame) const
	{
		BeComponentDescRegistry *registry = g_beComponentDescRegistry;
		if (!registry)
			return;
		frame->format = registry->Create(BE_DESC_KIND_AU_AC3_FORMAT);
		if (!frame->format)
			return;
		BeAuAc3FormatDesc *desc = static_cast<BeAuAc3FormatDesc *>(frame->format->m_desc);
		if (!desc) {
			registry->Release(frame->format);
			frame->format = 0;
			return;
		}
		desc->m_data.fields = 0;
		if (frequencyCode != 3) {
			desc->m_data.fields = BE_AU_AUDIO_FORMAT_SAMPLE_RATE;
			desc->m_data.sampleRate = s_ac3SampleRates[frequencyCode];
		}
	}
};

BeAc3FrameParser::BeAc3FrameParser()
{
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

BeAc3FrameParser::~BeAc3FrameParser()
{
}

void BeAc3FrameParser::Reset(const BeFrameParserOption *option)
{
}

int BeAc3FrameParser::Parse(BeMediaFrame *frame, bool final)
{
	const uint8_t *data = frame->data;
	if (frame->size <= 5)
		return 1;
	for (unsigned int offset = 0; offset < frame->size - 5; ++offset, ++data) {
		if (data[0] != 0x0b || data[1] != 0x77)
			continue;
		BeAc3SyncInfo header;
		header.Read(data);
		unsigned int available = frame->size - offset;
		unsigned int size = header.FrameSize();
		frame->data = data;
		if (size > available) {
			frame->size = available;
			return 1;
		}
		frame->size = size;
		frame->type = BE_FRAME_INTRA;
		header.SetFormat(frame);
		return 0;
	}
	frame->data = 0;
	return -1;
}

BeAc3UnitParser::BeAc3UnitParser()
{
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

BeAc3UnitParser::~BeAc3UnitParser()
{
}

void BeAc3UnitParser::Reset(const BeFrameParserOption *option)
{
}

int BeAc3UnitParser::Parse(BeMediaFrame *frame, bool final)
{
	if (frame->data[0] == 0x0b && frame->data[1] == 0x77) {
		BeAc3SyncInfo header;
		header.Read(frame->data);
		if (header.FrameSize() <= frame->size) {
			header.SetFormat(frame);
			frame->type = BE_FRAME_INTRA;
			return 0;
		}
	}
	return final ? -1 : 1;
}
