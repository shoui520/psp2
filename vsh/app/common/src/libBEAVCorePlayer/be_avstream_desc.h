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
	virtual ~BeAvStreamData() {}

	SceInt64 position;		/* the stream offset of the payload's first byte */
	SceInt64 streamSize;		/* not above 0 while it is unknown */
};

class BeAvStreamDesc : public BeComponentDesc {
public:
	virtual ~BeAvStreamDesc() {}

	BeAvStreamData m_data;
};

#endif
