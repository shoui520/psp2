/*
 * The decoders' properties: which decoder a component is ("adec", "sdec", "closed-caption"), and
 * the audio and video decoders' settings. The strings are Sony's; the class and constant names
 * are ours.
 */
#ifndef BE_CODEC_PROPERTY_H
#define BE_CODEC_PROPERTY_H

#include "be_property.h"

/* The decoder ids, a name read as a big-endian 64-bit value like BE_AVDATAID_RAWDATA. */
#define BE_DECODER_ID_AACDEC	0x6161636465630000ULL	/* "aacdec" */
#define BE_DECODER_ID_MP3DEC	0x6D70336465630000ULL	/* "mp3dec" */
#define BE_DECODER_ID_MPEG2TS	0x6D70656732747300ULL	/* "mpeg2ts" */
#define BE_DECODER_ID_CCDATA	0x6363646174610000ULL	/* "ccdata" */

/* The closed-caption decoder's id ("closed-caption"), set on construction. */
class BeClosedCaptionProperty : public BeProperty {
public:
	virtual ~BeClosedCaptionProperty();
	BeClosedCaptionProperty();
	/* The id is set on construction: nothing more to support. */
	bool SetSupported();

	virtual BeProperty *Create()
	{
		return new BeClosedCaptionProperty;
	}
};

/* The AAC decoder's audio-decoder id ("adec"), set on construction. */
class BeAacAdecProperty : public BeProperty {
public:
	virtual ~BeAacAdecProperty();
	BeAacAdecProperty();

	virtual BeProperty *Create()
	{
		return new BeAacAdecProperty;
	}
};

/* Whether the AAC stream carries ADTS headers ("aac-adts-flag"). */
class BeAacAdtsFlagProperty : public BeProperty {
public:
	virtual ~BeAacAdtsFlagProperty();
	BeAacAdtsFlagProperty();
	bool SetSupported();
	bool Set(uint32_t flag);

	virtual BeProperty *Create()
	{
		return new BeAacAdtsFlagProperty;
	}
};

/* Whether the AAC decoder is initialised with SBR ("aac-initwith-sbrflag"). */
class BeAacInitWithSbrFlagProperty : public BeProperty {
public:
	virtual ~BeAacInitWithSbrFlagProperty();
	BeAacInitWithSbrFlagProperty();
	bool SetSupported();
	bool Set(uint8_t flag);

	virtual BeProperty *Create()
	{
		return new BeAacInitWithSbrFlagProperty;
	}
};

/* The video decoder's output pixel type ("vdec-pixeltype"). */
class BeVdecPixelTypeProperty : public BeProperty {
public:
	virtual ~BeVdecPixelTypeProperty();
	BeVdecPixelTypeProperty();
	bool SetSupported();
	bool Set(uint32_t pixelType);

	virtual BeProperty *Create()
	{
		return new BeVdecPixelTypeProperty;
	}
};

/* The video decoder's maximum frame rate in frames per 1000 seconds ("vdec-max-frate"). */
class BeVdecMaxFrameRateProperty : public BeProperty {
public:
	virtual ~BeVdecMaxFrameRateProperty();
	BeVdecMaxFrameRateProperty();
	bool SetSupported();
	bool Set(uint32_t frameRate);

	virtual BeProperty *Create()
	{
		return new BeVdecMaxFrameRateProperty;
	}
};

/* The audio channel count ("a-chcnt"). */
class BeAudioChannelCountProperty : public BeProperty {
public:
	virtual ~BeAudioChannelCountProperty();
	BeAudioChannelCountProperty();
	bool SetSupported();
	bool Set(uint32_t channelCount);

	virtual BeProperty *Create()
	{
		return new BeAudioChannelCountProperty;
	}
};

/* The audio sampling rate in Hz ("a-smplrate"). */
class BeAudioSampleRateProperty : public BeProperty {
public:
	virtual ~BeAudioSampleRateProperty();
	BeAudioSampleRateProperty();
	bool SetSupported();
	bool Set(uint32_t sampleRate);

	virtual BeProperty *Create()
	{
		return new BeAudioSampleRateProperty;
	}
};

/* The audio sample size in bits ("a-smplsize"). */
class BeAudioSampleSizeProperty : public BeProperty {
public:
	virtual ~BeAudioSampleSizeProperty();
	BeAudioSampleSizeProperty();
	bool SetSupported();
	bool Set(uint32_t sampleSize);

	virtual BeProperty *Create()
	{
		return new BeAudioSampleSizeProperty;
	}
};

/*
 * Whether the audio decoder passes the bitstream through undecoded ("a-bs-bypass"). Any two
 * uint32 values accept each other: only the type is compared.
 */
class BeAudioBitstreamBypassProperty : public BeProperty {
public:
	virtual ~BeAudioBitstreamBypassProperty();
	BeAudioBitstreamBypassProperty();
	virtual bool Accepts(BeProperty *other);
	bool SetSupported();
	bool Set(uint32_t bypass);

	virtual BeProperty *Create()
	{
		return new BeAudioBitstreamBypassProperty;
	}
};

/* The MP3 decoder's audio-decoder id ("adec"), set on construction. */
class BeMp3AdecProperty : public BeProperty {
public:
	virtual ~BeMp3AdecProperty();
	BeMp3AdecProperty();

	virtual BeProperty *Create()
	{
		return new BeMp3AdecProperty;
	}
};

/* The MPEG audio version ("mp3-version"). */
class BeMp3VersionProperty : public BeProperty {
public:
	virtual ~BeMp3VersionProperty();
	BeMp3VersionProperty();
	bool SetSupported();
	bool Set(uint32_t version);

	virtual BeProperty *Create()
	{
		return new BeMp3VersionProperty;
	}
};

/* Whether the AAC decoder is initialised with unmapped memory ("aac-initwith-unmapmem"). */
class BeAacInitWithUnmapMemProperty : public BeProperty {
public:
	virtual ~BeAacInitWithUnmapMemProperty();
	BeAacInitWithUnmapMemProperty();
	bool SetSupported();
	bool Set(uint8_t flag);

	virtual BeProperty *Create()
	{
		return new BeAacInitWithUnmapMemProperty;
	}
};

/* The transport-stream demultiplexer's system-decoder id ("sdec"), set on construction. */
class BeTsSdecProperty : public BeProperty {
public:
	virtual ~BeTsSdecProperty();
	BeTsSdecProperty();

	virtual BeProperty *Create()
	{
		return new BeTsSdecProperty;
	}
};

/* The demultiplexer's ring-buffer packet size ("tsdec-rbufpktsize"), 256..4096. */
class BeTsdecRbufPacketSizeProperty : public BeProperty {
public:
	virtual ~BeTsdecRbufPacketSizeProperty();
	BeTsdecRbufPacketSizeProperty();
	bool SetSupported();
	bool Set(uint32_t size);

	virtual BeProperty *Create()
	{
		return new BeTsdecRbufPacketSizeProperty;
	}
};

/* The PID an output port carries ("tsdec-outport-pid"), 0x11..0x1FFE. */
class BeTsdecOutportPidProperty : public BeProperty {
public:
	BeTsdecOutportPidProperty();
	bool SetSupported();
	bool Set(uint16_t pid);

	virtual ~BeTsdecOutportPidProperty()
	{
		Clear();
	}

	virtual BeProperty *Create()
	{
		return new BeTsdecOutportPidProperty;
	}
};

/* The stream kind an output port carries ("tsdec-outport-streamkind"). */
class BeTsdecOutportStreamKindProperty : public BeProperty {
public:
	BeTsdecOutportStreamKindProperty();
	bool SetSupported();
	bool Set(int32_t kind);

	virtual ~BeTsdecOutportStreamKindProperty()
	{
		Clear();
	}

	virtual BeProperty *Create()
	{
		return new BeTsdecOutportStreamKindProperty;
	}
};

#endif
