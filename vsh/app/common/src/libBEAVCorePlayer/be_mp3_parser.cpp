/* MPEG audio header and the access unit's format descriptor. */
#include "be_frame_parser.h"

struct BeMp3Header {
	unsigned int version;
	unsigned int layer;
	unsigned int bitRateIndex;
	unsigned int frequencyIndex;
	unsigned int padding;
	unsigned int channelMode;
	unsigned int bitRate;
	unsigned int sampleRate;
	unsigned int channels;
	unsigned int frameSize;

	void Read(const uint8_t *data)
	{
		g_beClibMemset(this, 0, sizeof(*this));
		version = (data[1] >> 3) & 3;
		layer = (data[1] >> 1) & 3;
		bitRateIndex = data[2] >> 4;
		/* This player uses only the low bit of the frequency index. */
		frequencyIndex = (data[2] >> 2) & 1;
		padding = (data[2] >> 1) & 1;
		channelMode = data[3] >> 6;

		unsigned int layerThree[4][16] = {
			{0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160, 0},
			{0},
			{0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160, 0},
			{0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 0}
		};
		unsigned int layerTwo[4][16] = {
			{0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160, 0},
			{0},
			{0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160, 0},
			{0, 32, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 384, 0}
		};
		unsigned int layerOne[4][16] = {
			{0, 32, 48, 56, 64, 80, 96, 112, 128, 144, 160, 176, 192, 224, 256, 0},
			{0},
			{0, 32, 48, 56, 64, 80, 96, 112, 128, 144, 160, 176, 192, 224, 256, 0},
			{0, 32, 64, 96, 128, 160, 192, 224, 256, 288, 320, 352, 384, 416, 448, 0}
		};
		unsigned int frequencies[4][4] = {
			{11025, 12000, 8000, 0}, {0}, {22050, 24000, 16000, 0}, {44100, 48000, 32000, 0}
		};
		unsigned int channelCounts[] = {2, 2, 2, 1};

		switch (layer) {
		case 1: bitRate = layerThree[version][bitRateIndex]; break;
		case 2: bitRate = layerTwo[version][bitRateIndex]; break;
		case 3: bitRate = layerOne[version][bitRateIndex]; break;
		default: bitRate = 0; break;
		}
		sampleRate = frequencies[version][frequencyIndex];
		channels = channelCounts[channelMode];
		if (sampleRate) {
			switch (layer) {
			case 1:
			case 2:
				frameSize = 144000 * bitRate / sampleRate + padding;
				break;
			case 3:
				frameSize = 4 * (12000 * bitRate / sampleRate + padding);
				break;
			}
		}
	}
};

BeMp3FrameParser::BeMp3FrameParser()
{
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

BeMp3FrameParser::~BeMp3FrameParser()
{
}

void BeMp3FrameParser::Reset(const BeFrameParserOption *option)
{
}

int BeMp3FrameParser::Parse(BeMediaFrame *frame, bool final)
{
	const uint8_t *data = frame->data;
	if (frame->size <= 4)
		return 1;
	for (unsigned int offset = 0; offset < frame->size - 4; ++offset, ++data) {
		if (data[0] != 0xff || (data[1] & 0xe0) != 0xe0)
			continue;
		BeMp3Header header;
		header.Read(data);
		if (header.frameSize < 5) {
			frame->size = offset + 4;
			return -1;
		}
		unsigned int available = frame->size - offset;
		frame->data = data;
		if (header.frameSize > available) {
			frame->size = available;
			return 1;
		}
		frame->size = header.frameSize;
		frame->type = BE_FRAME_INTRA;
		BeComponentDescRegistry *registry = g_beComponentDescRegistry;
		if (registry) {
			frame->format = registry->Create(BE_DESC_KIND_AU_MP3_FORMAT);
			if (frame->format) {
				BeAuMp3FormatDesc *desc = static_cast<BeAuMp3FormatDesc *>(frame->format->m_desc);
				if (desc) {
					desc->m_data.fields = BE_AU_MP3_FORMAT_VERSION | BE_AU_MP3_FORMAT_LAYER |
							      BE_AU_MP3_FORMAT_SAMPLE_RATE;
					desc->m_data.version = header.version;
					desc->m_data.layer = header.layer;
					desc->m_data.bitRate = header.bitRate;
					desc->m_data.sampleRate = header.sampleRate;
					desc->m_data.channels = header.channels;
				} else {
					registry->Release(frame->format);
					frame->format = 0;
				}
			}
		}
		return 0;
	}
	frame->data = 0;
	return -1;
}
