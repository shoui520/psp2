/*
 * The component descriptors that travel with the access units a source or demultiplexer hands on
 * in its payloads: the unit's times and stream (BE_DESC_KIND_AU, the head of the payload's
 * chain), the audio format that changes with the unit, the sequence number the unit belongs to
 * and the mark of a stream's first unit. Each
 * descriptor holds its data in a member object of its own class.
 *
 * The class, member, function and constant names are ours: Sony's binary carries none.
 */
#ifndef BE_AU_DESC_H
#define BE_AU_DESC_H

#include <stdint.h>
#include <scetypes.h>
#include "be_component_desc.h"

#define BE_DESC_KIND_AU			15000
#define BE_DESC_KIND_AU_AUDIO_FORMAT	15002
#define BE_DESC_KIND_AU_MP3_FORMAT	15003
#define BE_DESC_KIND_AU_AC3_FORMAT	15004
#define BE_DESC_KIND_AU_SEQUENCE	15010
#define BE_DESC_KIND_AU_FIRST		15011

/*
 * An access unit's times as its source gives them; a field equal to invalidTime (all ones by
 * default) carries no time. Times count timescale ticks a second and wrap after ptsBits bits.
 */
typedef struct BeAuTimes {
	SceUInt64 pts;
	SceUInt64 dts;
	SceUInt64 invalidTime;
	SceUInt32 timescale;
	uint8_t valid;		/* the ISOBMF demultiplexer sets it with its times */
	uint16_t ptsBits;
} BeAuTimes;

/* The data of BE_DESC_KIND_AU: the unit's times and the kind and id of its stream. */
class BeAuData {
public:
	BeAuData()
	{
		position = 0;
		streamKind = -1;
		streamId = -1;
	}

	virtual ~BeAuData() {}

	BeAuTimes times;
	SceUInt64 position;
	int streamKind;
	int streamId;
};

class BeAuDesc : public BeComponentDesc {
public:
	BeAuDesc()
	{
		m_upstream = 0;
		beOsAtomicExchange32(&m_refCount, 1);
		m_kind = BE_DESC_KIND_AU;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	virtual ~BeAuDesc() {}

	BeAuData m_data;
};

/* BeAuAudioFormatData's fields: which of the values the unit changes. */
#define BE_AU_AUDIO_FORMAT_SAMPLE_RATE	0x1
#define BE_AU_AUDIO_FORMAT_CHANNELS	0x2

/* The data of BE_DESC_KIND_AU_AUDIO_FORMAT: the format the stream has from the unit on. */
class BeAuAudioFormatData {
public:
	BeAuAudioFormatData()
	{
		fields = 0;
		sampleRate = 0;
		channels = 0;
	}

	virtual ~BeAuAudioFormatData() {}

	SceUInt32 fields;
	SceUInt32 sampleRate;
	SceUInt32 channels;
};

class BeAuAudioFormatDesc : public BeComponentDesc {
public:
	BeAuAudioFormatDesc()
	{
		m_upstream = 0;
		beOsAtomicExchange32(&m_refCount, 1);
		m_kind = BE_DESC_KIND_AU_AUDIO_FORMAT;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	virtual ~BeAuAudioFormatDesc() {}

	BeAuAudioFormatData m_data;
};

class BeAuAc3FormatData {
public:
	BeAuAc3FormatData() : fields(0), sampleRate(0) {}
	virtual ~BeAuAc3FormatData() {}
	SceUInt32 fields;
	SceUInt32 sampleRate;
};

class BeAuAc3FormatDesc : public BeComponentDesc {
public:
	BeAuAc3FormatDesc()
	{
		m_upstream = 0;
		beOsAtomicExchange32(&m_refCount, 1);
		m_kind = BE_DESC_KIND_AU_AC3_FORMAT;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	BeAuAc3FormatData m_data;
};

/* BeAuMp3FormatData's fields: which of the values the unit's frame header gave. */
#define BE_AU_MP3_FORMAT_VERSION	0x1
#define BE_AU_MP3_FORMAT_LAYER		0x2
#define BE_AU_MP3_FORMAT_SAMPLE_RATE	0x4

/*
 * The data of BE_DESC_KIND_AU_MP3_FORMAT: what the unit's MPEG audio frame header says. version
 * and layer are the header's own fields, bitRate counts kilobits a second.
 */
class BeAuMp3FormatData {
public:
	BeAuMp3FormatData()
	{
		fields = 0;
		version = 0;
		layer = 0;
		bitRate = 0;
		sampleRate = 0;
		channels = 0;
	}

	virtual ~BeAuMp3FormatData() {}

	SceUInt32 fields;
	SceUInt32 version;
	SceUInt32 layer;
	SceUInt32 bitRate;
	SceUInt32 sampleRate;
	SceUInt32 channels;
};

class BeAuMp3FormatDesc : public BeComponentDesc {
public:
	BeAuMp3FormatDesc()
	{
		m_upstream = 0;
		beOsAtomicExchange32(&m_refCount, 1);
		m_kind = BE_DESC_KIND_AU_MP3_FORMAT;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	virtual ~BeAuMp3FormatDesc() {}

	BeAuMp3FormatData m_data;
};

/* The data of BE_DESC_KIND_AU_SEQUENCE: the sequence number of the unit. */
class BeAuSequenceData {
public:
	BeAuSequenceData()
	{
		sequence = -1;
	}

	virtual ~BeAuSequenceData() {}

	int sequence;
};

class BeAuSequenceDesc : public BeComponentDesc {
public:
	BeAuSequenceDesc()
	{
		m_upstream = 0;
		beOsAtomicExchange32(&m_refCount, 1);
		m_kind = BE_DESC_KIND_AU_SEQUENCE;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	virtual ~BeAuSequenceDesc() {}

	BeAuSequenceData m_data;
};

/* BE_DESC_KIND_AU_FIRST carries nothing: its presence marks the stream's first unit. */
class BeAuFirstData {
public:
	virtual ~BeAuFirstData() {}
};

class BeAuFirstDesc : public BeComponentDesc {
public:
	BeAuFirstDesc()
	{
		m_upstream = 0;
		beOsAtomicExchange32(&m_refCount, 1);
		m_kind = BE_DESC_KIND_AU_FIRST;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	virtual ~BeAuFirstDesc() {}

	BeAuFirstData m_data;
};

#endif
