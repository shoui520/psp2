/*
 * The component descriptors that travel with the access units a source or demultiplexer hands on
 * in its payloads: the unit's times and stream (BE_DESC_KIND_AU, the head of the payload's
 * chain), the sequence number the unit belongs to and the mark of a stream's first unit. Each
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
#define BE_DESC_KIND_AU_SEQUENCE	15010
#define BE_DESC_KIND_AU_FIRST		15011

/*
 * An access unit's times as its source gives them; a field equal to invalidTime (all ones by
 * default) carries no time. Times count timescale ticks a second and wrap after ptsBits bits; no
 * code we have reads the reserved field.
 */
typedef struct BeAuTimes {
	SceUInt64 pts;
	SceUInt64 dts;
	SceUInt64 invalidTime;
	SceUInt32 timescale;
	uint16_t reserved;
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
		g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
	}

	virtual ~BeAuDesc() {}

	BeAuData m_data;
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
		g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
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
		g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
	}

	virtual ~BeAuFirstDesc() {}

	BeAuFirstData m_data;
};

#endif
