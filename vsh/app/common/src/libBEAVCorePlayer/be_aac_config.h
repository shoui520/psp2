/*
 * An MP4 audio track's MPEG-4 audio configuration: the bit rates of the decoder configuration
 * descriptor and the AudioSpecificConfig of the track's esds box.
 *
 * The class, method and member names are ours: Sony's binary carries none.
 */
#ifndef BE_AAC_CONFIG_H
#define BE_AAC_CONFIG_H

#include <stdint.h>
#include "be_isobmf.h"

/* The sampling frequency index whose frequency is written out in the configuration. */
#define BE_AAC_CONFIG_EXPLICIT_FREQUENCY	15
#define BE_AAC_CONFIG_FREQUENCY_COUNT		16

/* A codec configuration read from a track's sample description. */
class BeDecoderConfig {
public:
	virtual ~BeDecoderConfig() {}
};

class BeAacConfig : public BeDecoderConfig {
public:
	BeAacConfig();
	/* The configuration in box's ES descriptor; the defaults when box is no esds box. */
	BeAacConfig(IsoBox *box);
	virtual ~BeAacConfig();

	/* Reads the configuration from box's ES descriptor. */
	bool Parse(IsoBox *box);

	/* The sampling frequency in Hz the frequency index names (48 kHz for an invalid index). */
	int GetSamplingFrequency();

	uint32_t GetMaxBitrate()
	{
		return m_maxBitrate;
	}

	uint32_t GetAvgBitrate()
	{
		return m_avgBitrate;
	}

	uint8_t GetChannelConfiguration()
	{
		return m_channelConfiguration;
	}

	/* Whether the configuration signals SBR. */
	bool HasSbr()
	{
		return m_sbrPresent == 1;
	}

private:
	int m_bufferSize;		/* left as the constructors set it */
	uint32_t m_maxBitrate;
	uint32_t m_avgBitrate;
	uint8_t m_audioObjectType;
	uint8_t m_samplingFrequencyIndex;
	int m_samplingFrequency;		/* with BE_AAC_CONFIG_EXPLICIT_FREQUENCY */
	uint8_t m_channelConfiguration;
	int8_t m_sbrPresent;			/* -1 until the configuration says */
	int8_t m_psPresent;			/* -1 until the configuration says */
	uint8_t m_extensionAudioObjectType;
	uint8_t m_extensionSamplingFrequencyIndex;
	int m_extensionSamplingFrequency;
	uint8_t m_extensionChannelConfiguration;
};

#endif
