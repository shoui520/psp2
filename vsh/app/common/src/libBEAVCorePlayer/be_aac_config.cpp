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
	m_frameLengthFlag = 0;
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
	m_frameLengthFlag = 0;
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
