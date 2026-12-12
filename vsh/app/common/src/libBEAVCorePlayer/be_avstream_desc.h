/*
 * The descriptors of the payloads a stream is read in ("avstream"): where the payload's bytes
 * sit in the stream and how long the stream is. A payload past the stream's last byte carries no
 * data and the end descriptor in place of the data one.
 *
 * The class, member and constant names are ours: Sony's binary carries none.
 */
#ifndef BE_AVSTREAM_DESC_H
#define BE_AVSTREAM_DESC_H

#include <stdint.h>
#include <scetypes.h>
#include "be_component_desc.h"

#define BE_DESC_KIND_AVSTREAM		1
#define BE_DESC_KIND_AVSTREAM_END	2

/* The data of both kinds. */
class BeAvStreamData {
public:
	BeAvStreamData() : position(-1), streamSize(-1) {}
	virtual ~BeAvStreamData() {}

	SceInt64 position;		/* the stream offset of the payload's first byte */
	SceInt64 streamSize;		/* not above 0 while it is unknown */
};

class BeAvStreamDesc : public BeComponentDesc {
public:
	virtual ~BeAvStreamDesc() = 0;
	BeAvStreamData m_data;
};

inline BeAvStreamDesc::~BeAvStreamDesc() {}

template<int Kind>
class BeAvStreamPayloadDesc : public BeAvStreamDesc {
public:
	BeAvStreamPayloadDesc()
	{
		m_upstream = 0;
		beOsAtomicExchange32(&m_refCount, 1);
		m_kind = Kind;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}
};

#endif
