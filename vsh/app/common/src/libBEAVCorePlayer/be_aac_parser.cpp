/* AAC frames behind ADTS headers in a byte stream and in an already delimited access unit. */
#include "be_frame_parser.h"

static const unsigned int s_aacSampleRates[] = {
	96000, 88200, 64000, 48000, 44100, 32000, 24000, 22050, 16000, 12000, 11025, 8000, 7350
};

struct BeAdtsHeader {
	unsigned int layer;
	unsigned int profile;
	unsigned int frequencyIndex;
	unsigned int channelConfiguration;
	unsigned int frameLength;

	void Read(const uint8_t *data)
	{
		g_beClibMemset(this, 0, sizeof(*this));
		layer = (data[1] >> 1) & 3;
		profile = (data[2] >> 6) & 3;
		frequencyIndex = (data[2] >> 2) & 15;
		channelConfiguration = (data[2] & 1) << 2 | (data[3] >> 6) & 3;
		frameLength = (data[3] & 3) << 11 | data[4] << 3 | data[5] >> 5;
	}

	void SetFormat(BeMediaFrame *frame) const
	{
		BeComponentDescRegistry *registry = g_beComponentDescRegistry;
		if (!registry)
			return;
		frame->format = registry->Create(BE_DESC_KIND_AU_AUDIO_FORMAT);
		if (!frame->format)
			return;
		BeAuAudioFormatDesc *desc = static_cast<BeAuAudioFormatDesc *>(frame->format->m_desc);
		if (!desc) {
			registry->Release(frame->format);
			frame->format = 0;
			return;
		}
		desc->m_data.fields = 0;
		if (frequencyIndex < sizeof(s_aacSampleRates) / sizeof(s_aacSampleRates[0])) {
			desc->m_data.fields = BE_AU_AUDIO_FORMAT_SAMPLE_RATE;
			desc->m_data.sampleRate = s_aacSampleRates[frequencyIndex];
		}
		if (channelConfiguration != 0 && channelConfiguration < 7) {
			desc->m_data.fields |= BE_AU_AUDIO_FORMAT_CHANNELS;
			desc->m_data.channels = channelConfiguration;
		} else if (channelConfiguration == 7) {
			/* Channel configuration 7 is 7.1. */
			desc->m_data.fields |= BE_AU_AUDIO_FORMAT_CHANNELS;
			desc->m_data.channels = channelConfiguration + 1;
		}
	}
};

BeAacFrameParser::BeAacFrameParser()
{
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

BeAacFrameParser::~BeAacFrameParser()
{
}

void BeAacFrameParser::Reset(const BeFrameParserOption *option)
{
}

int BeAacFrameParser::Parse(BeMediaFrame *frame, bool final)
{
	const uint8_t *data = frame->data;
	BeAdtsHeader header;
	SceUInt32 offset;
	SceUInt32 available;
	int result = -1;

	if (frame->size <= 7)
		return 1;
	for (offset = 0; offset < frame->size - 7; offset++, data++) {
		if (data[0] != 0xff || (data[1] & 0xf0) != 0xf0)
			continue;
		header.Read(data);
		available = frame->size - offset;
		if (header.frameLength > available) {
			frame->data = data;
			result = 1;
			frame->size = available;
		} else if (header.frameLength >= 8 && header.layer == 0) {
			frame->data = data;
			frame->size = header.frameLength;
			frame->type = BE_FRAME_INTRA;
			result = 0;
			header.SetFormat(frame);
		} else {
			/* Not a header after all: skip past its sync word. */
			frame->size = offset + 7;
		}
		return result;
	}
	frame->data = 0;
	return result;
}

BeAacUnitParser::BeAacUnitParser()
{
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

BeAacUnitParser::~BeAacUnitParser()
{
}

void BeAacUnitParser::Reset(const BeFrameParserOption *option)
{
}

int BeAacUnitParser::Parse(BeMediaFrame *frame, bool final)
{
	if (final) {
		frame->type = BE_FRAME_INTRA;
		return 0;
	}
	frame->type = 'U';
	return 1;
}
