/*
 * An MP4 audio track's MPEG-4 audio configuration, read from its esds box.
 */
#include "be_aac_config.h"

BeAacConfig::BeAacConfig()
{
	m_bufferSize = 0;
	m_maxBitrate = 0;
	m_avgBitrate = 0;
	m_audioObjectType = 0;
	m_samplingFrequencyIndex = 3;
	m_samplingFrequency = 0;
	m_channelConfiguration = 2;
	m_sbrPresent = -1;
	m_psPresent = -1;
	m_extensionAudioObjectType = 0;
	m_extensionSamplingFrequencyIndex = 0;
	m_extensionSamplingFrequency = 0;
	m_extensionChannelConfiguration = 0;
}

BeAacConfig::BeAacConfig(IsoBox *box)
{
	m_maxBitrate = 0;
	m_avgBitrate = 0;
	m_audioObjectType = 0;
	m_samplingFrequencyIndex = 3;
	m_samplingFrequency = 0;
	m_channelConfiguration = 2;
	m_sbrPresent = -1;
	m_psPresent = -1;
	m_extensionAudioObjectType = 0;
	m_extensionSamplingFrequencyIndex = 0;
	m_extensionSamplingFrequency = 0;
	m_extensionChannelConfiguration = 0;
	Parse(box);
}

BeAacConfig::~BeAacConfig()
{
}

int BeAacConfig::GetSamplingFrequency()
{
	int frequencies[BE_AAC_CONFIG_FREQUENCY_COUNT] = {
		96000, 88200, 64000, 48000, 44100, 32000, 24000, 22050,
		16000, 12000, 11025, 8000, 7350, 0, 0, 0
	};

	if (m_samplingFrequencyIndex == BE_AAC_CONFIG_EXPLICIT_FREQUENCY)
		return m_samplingFrequency;
	if (m_samplingFrequencyIndex < BE_AAC_CONFIG_FREQUENCY_COUNT)
		return frequencies[m_samplingFrequencyIndex];
	return frequencies[3];
}
/* ISO/IEC 14496-1 expandable descriptor sizes, high group first. */
static inline uint32_t readDescriptorSize(const uint8_t *data, uint32_t length, uint32_t &offset)
{
	uint32_t size = 0;
	while (offset < length) {
		uint8_t group = data[offset++];
		size = (size << 7) | (group & 0x7f);
		if (!(group & 0x80))
			return size;
	}
	return 0;
}

/* The decoder configuration and AudioSpecificConfig are both MSB first. */
class BeAacBits {
public:
	BeAacBits(const uint8_t *data, uint32_t size)
		: m_current(data), m_end(data + size), m_available(8) {}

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

	uint32_t Peek(int count) const
	{
		BeAacBits copy = *this;
		return copy.Read(count);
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

	int Remaining() const
	{
		return m_available + 8 * (m_end - m_current);
	}

	void ReadObjectType(uint8_t &type)
	{
		type = Read(5);
		if (type == 31)
			type = 32 + Read(6);
	}

	void ReadFrequency(uint8_t &index, int &frequency)
	{
		index = Read(4);
		if (index == BE_AAC_CONFIG_EXPLICIT_FREQUENCY)
			frequency = Read(24);
	}

private:
	const uint8_t *m_current;
	const uint8_t *m_end;
	int m_available;
	static const uint32_t s_mask[33];
};

const uint32_t BeAacBits::s_mask[33] = {
	0, 1, 3, 7, 15, 31, 63, 127, 255, 511, 1023, 2047, 4095, 8191, 16383, 32767,
	0xffff, 0x1ffff, 0x3ffff, 0x7ffff, 0xfffff, 0x1fffff, 0x3fffff, 0x7fffff,
	0xffffff, 0x1ffffff, 0x3ffffff, 0x7ffffff, 0xfffffff, 0x1fffffff, 0x3fffffff,
	0x7fffffff, 0xffffffff
};

bool BeAacConfig::Parse(IsoBox *box)
{
	if (!box || SceBeisobmf_18B99048(box) != BE_ISOBMF_BOX_ESDS)
		return false;
	if (!SceBeisobmf_B0208E0C(box, "ES_Descriptor"))
		return true;

	uint32_t length = SceBeisobmf_1047C50A(box, "ES_Descriptor");
	const uint8_t *data = static_cast<const uint8_t *>(SceBeisobmf_B0208E0C(box, "ES_Descriptor"));
	uint32_t offset = 0;
	if (!length || data[offset++] != 3 || !readDescriptorSize(data, length, offset))
		return false;

	/* ES_ID, stream dependence, URL and OCR stream. */
	if (length - offset < 3)
		return false;
	offset += 2;
	uint8_t flags = data[offset++];
	if (flags & 0x80)
		offset += 2;
	if (flags & 0x40) {
		if (offset >= length)
			return false;
		offset += 1 + data[offset];
	}
	if (flags & 0x20)
		offset += 2;
	if (offset >= length || data[offset++] != 4 || !readDescriptorSize(data, length, offset))
		return false;

	/* DecoderConfigDescriptor for MPEG-4 audio. Skip bufferSizeDB. */
	if (length - offset < 14 || data[offset] != 0x40 || (data[offset + 1] >> 2) != 5)
		return false;
	offset += 5;
	BeAacBits rates(&data[offset], 8);
	m_maxBitrate = rates.Read(32);
	m_avgBitrate = rates.Read(32);
	offset += 8;
	if (data[offset++] != 5)
		return false;
	uint32_t size = readDescriptorSize(data, length, offset);
	if (!size || size > length - offset)
		return false;

	BeAacBits config(&data[offset], size);
	config.ReadObjectType(m_audioObjectType);
	config.ReadFrequency(m_samplingFrequencyIndex, m_samplingFrequency);
	m_channelConfiguration = config.Read(4);
	if (m_audioObjectType == 5 || m_audioObjectType == 29) {
		m_sbrPresent = 1;
		if (m_audioObjectType == 29)
			m_psPresent = 1;
		m_extensionAudioObjectType = 5;
		config.ReadFrequency(m_extensionSamplingFrequencyIndex, m_extensionSamplingFrequency);
		config.ReadObjectType(m_audioObjectType);
		if (m_audioObjectType == 22)
			m_extensionChannelConfiguration = config.Read(4);
	} else {
		m_extensionAudioObjectType = 0;
		while (config.Remaining() >= 16) {
			if (config.Peek(11) != 0x2b7) {
				config.Skip(1);
				continue;
			}
			config.Skip(11);
			config.ReadObjectType(m_extensionAudioObjectType);
			if (m_extensionAudioObjectType == 5) {
				m_sbrPresent = config.Read(1);
				if (m_sbrPresent) {
					config.ReadFrequency(m_extensionSamplingFrequencyIndex, m_extensionSamplingFrequency);
					if (config.Remaining() >= 12 && config.Read(11) == 0x548)
						m_psPresent = config.Read(1);
				}
			}
		}
	}
	if (m_sbrPresent == 0 || (m_psPresent == -1 && m_audioObjectType != 2) ||
	    m_channelConfiguration > 1)
		m_psPresent = 0;
	return true;
}
