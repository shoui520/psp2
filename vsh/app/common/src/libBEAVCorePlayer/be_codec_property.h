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
#define BE_DECODER_ID_AVCDEC	0x6176636465630000ULL	/* "avcdec" */
#define BE_DECODER_ID_MP3DEC	0x6D70336465630000ULL	/* "mp3dec" */
#define BE_DECODER_ID_MPEG2TS	0x6D70656732747300ULL	/* "mpeg2ts" */
#define BE_DECODER_ID_CCDATA	0x6363646174610000ULL	/* "ccdata" */
#define BE_DECODER_ID_ISOBMF	0x69736F626D660000ULL	/* "isobmf" */

/* The closed-caption decoder's id ("closed-caption"), set on construction. */
class BeClosedCaptionProperty : public BeProperty {
public:
	virtual ~BeClosedCaptionProperty();
	BeClosedCaptionProperty();
	/* The id is set on construction: nothing more to support or set. */
	bool SetSupported();
	bool Set();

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

class BeStreamInfo;

/* What the demultiplexer is opened with ("tsdecopt"); copied into its BeTsDemuxerParam. */
typedef struct BeTsdecOption {
	void *userData;
	int32_t extraHeaderSize;	/* bytes before each packet's sync byte; never negative */
	bool extraHeaderBeforeSync;
	BeStreamInfo *streamInfo;
} BeTsdecOption;

class BeTsdecOptProperty : public BeProperty {
public:
	virtual ~BeTsdecOptProperty();
	BeTsdecOptProperty();
	virtual bool Accepts(BeProperty *other);
	bool SetSupported();
	bool Set(BeTsdecOption *option);

	virtual BeProperty *Create()
	{
		return new BeTsdecOptProperty;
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

/* The MP4 demultiplexer's system-decoder id ("sdec"), set on construction. */
class BeIsobmfSdecProperty : public BeProperty {
public:
	virtual ~BeIsobmfSdecProperty();
	BeIsobmfSdecProperty();

	virtual BeProperty *Create()
	{
		return new BeIsobmfSdecProperty;
	}
};

/* The pages the MP4 parser reads the file in ("isobmf-pagesize"), at most 1024. */
class BeIsobmfPageSizeProperty : public BeProperty {
public:
	virtual ~BeIsobmfPageSizeProperty();
	BeIsobmfPageSizeProperty();
	bool SetSupported();
	bool Set(uint32_t size);

	virtual BeProperty *Create()
	{
		return new BeIsobmfPageSizeProperty;
	}
};

/* The order the demultiplexer reads the tracks' samples in ("isobmfdec-dmux-order"): 0, 1 or 2. */
class BeIsobmfdecDmuxOrderProperty : public BeProperty {
public:
	virtual ~BeIsobmfdecDmuxOrderProperty();
	BeIsobmfdecDmuxOrderProperty();
	bool SetSupported();
	bool Set(uint8_t order);

	virtual BeProperty *Create()
	{
		return new BeIsobmfdecDmuxOrderProperty;
	}
};

/* Whether the demultiplexer starts over at the end ("isobmfdec-auto-rewind"). */
class BeIsobmfdecAutoRewindProperty : public BeProperty {
public:
	virtual ~BeIsobmfdecAutoRewindProperty();
	BeIsobmfdecAutoRewindProperty();
	bool SetSupported();
	bool Set(uint8_t flag);

	virtual BeProperty *Create()
	{
		return new BeIsobmfdecAutoRewindProperty;
	}
};

/* How long the demultiplexer waits for the start ("isobmfdec-start-timeout"), 0..300000. */
class BeIsobmfdecStartTimeoutProperty : public BeProperty {
public:
	virtual ~BeIsobmfdecStartTimeoutProperty();
	BeIsobmfdecStartTimeoutProperty();
	bool SetSupported();
	bool Set(int32_t timeout);

	virtual BeProperty *Create()
	{
		return new BeIsobmfdecStartTimeoutProperty;
	}
};

/* The track an output port carries ("isobmfdec-outport-trackidx"). */
class BeIsobmfdecOutportTrackIdxProperty : public BeProperty {
public:
	BeIsobmfdecOutportTrackIdxProperty();
	bool SetSupported();
	bool Set(uint16_t index);

	virtual ~BeIsobmfdecOutportTrackIdxProperty()
	{
		Clear();
	}

	virtual BeProperty *Create()
	{
		return new BeIsobmfdecOutportTrackIdxProperty;
	}
};

/* The stream kind an output port carries ("isobmfdec-outport-streamkind"). */
class BeIsobmfdecOutportStreamKindProperty : public BeProperty {
public:
	BeIsobmfdecOutportStreamKindProperty();
	bool SetSupported();
	bool Set(int32_t kind);

	virtual ~BeIsobmfdecOutportStreamKindProperty()
	{
		Clear();
	}

	virtual BeProperty *Create()
	{
		return new BeIsobmfdecOutportStreamKindProperty;
	}
};

/* The AVC decoder's video-decoder id ("vdec"), set on construction. */
class BeAvcVdecProperty : public BeProperty {
public:
	virtual ~BeAvcVdecProperty();
	BeAvcVdecProperty();

	virtual BeProperty *Create()
	{
		return new BeAvcVdecProperty;
	}
};

/* The stream's AVC profile ("avc-profile"): baseline, main, high or stereo high. */
class BeAvcProfileProperty : public BeProperty {
public:
	virtual ~BeAvcProfileProperty();
	BeAvcProfileProperty();
	bool SetSupported();
	bool Set(uint16_t profile);

	virtual BeProperty *Create()
	{
		return new BeAvcProfileProperty;
	}
};

/* The stream's AVC level ("avc-level") times ten, 111 for level 1b. */
class BeAvcLevelProperty : public BeProperty {
public:
	virtual ~BeAvcLevelProperty();
	BeAvcLevelProperty();
	bool SetSupported();
	bool Set(uint16_t level);

	virtual BeProperty *Create()
	{
		return new BeAvcLevelProperty;
	}
};

/* The reference frames the decoder keeps ("avc-refframes"), 1..16. */
class BeAvcRefFramesProperty : public BeProperty {
public:
	virtual ~BeAvcRefFramesProperty();
	BeAvcRefFramesProperty();
	bool SetSupported();
	bool Set(uint32_t count);

	virtual BeProperty *Create()
	{
		return new BeAvcRefFramesProperty;
	}
};

/* The widest picture the decoder takes ("avc-max-width"), 64..1920. */
class BeAvcMaxWidthProperty : public BeProperty {
public:
	virtual ~BeAvcMaxWidthProperty();
	BeAvcMaxWidthProperty();
	bool SetSupported();
	bool Set(uint32_t width);

	virtual BeProperty *Create()
	{
		return new BeAvcMaxWidthProperty;
	}
};

/* The tallest picture the decoder takes ("avc-max-height"), 64..1088. */
class BeAvcMaxHeightProperty : public BeProperty {
public:
	virtual ~BeAvcMaxHeightProperty();
	BeAvcMaxHeightProperty();
	bool SetSupported();
	bool Set(uint32_t height);

	virtual BeProperty *Create()
	{
		return new BeAvcMaxHeightProperty;
	}
};

/* The decoder's memory restriction ("avc-mem-restrict"). */
class BeAvcMemRestrictProperty : public BeProperty {
public:
	virtual ~BeAvcMemRestrictProperty();
	BeAvcMemRestrictProperty();
	bool SetSupported();
	bool Set(uint32_t restrict);

	virtual BeProperty *Create()
	{
		return new BeAvcMemRestrictProperty;
	}
};

/* Where the decoder's memory starts ("avc-dmem-offset"). */
class BeAvcDmemOffsetProperty : public BeProperty {
public:
	virtual ~BeAvcDmemOffsetProperty();
	BeAvcDmemOffsetProperty();
	bool SetSupported();
	bool Set(int64_t offset);

	virtual BeProperty *Create()
	{
		return new BeAvcDmemOffsetProperty;
	}
};

/* The size of the decoder's memory ("avc-dmem-size"). */
class BeAvcDmemSizeProperty : public BeProperty {
public:
	virtual ~BeAvcDmemSizeProperty();
	BeAvcDmemSizeProperty();
	bool SetSupported();
	bool Set(uint64_t size);

	virtual BeProperty *Create()
	{
		return new BeAvcDmemSizeProperty;
	}
};

#endif
