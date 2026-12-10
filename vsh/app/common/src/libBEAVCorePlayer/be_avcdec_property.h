/*
 * The AVC decoder's properties: the memory block type it allocates, whether it initialises with
 * unmapped memory and how long it waits to insert an access unit. The strings are Sony's; the
 * class names are ours.
 */
#ifndef BE_AVCDEC_PROPERTY_H
#define BE_AVCDEC_PROPERTY_H

#include "be_property.h"
#include <kernel/sysmem/memblock.h>

/* The memory block type the decoder allocates ("avc-memblock-type"). */
class BeAvcMemBlockTypeProperty : public BeProperty {
public:
	virtual ~BeAvcMemBlockTypeProperty();
	BeAvcMemBlockTypeProperty();
	bool SetSupported();
	bool Set(uint32_t type);

	virtual BeProperty *Create()
	{
		return new BeAvcMemBlockTypeProperty;
	}
};

/* Whether the decoder initialises with unmapped memory ("avc-initwith-unmapmem"). */
class BeAvcInitWithUnmapMemProperty : public BeProperty {
public:
	virtual ~BeAvcInitWithUnmapMemProperty();
	BeAvcInitWithUnmapMemProperty();
	bool SetSupported();
	bool Set(uint8_t flag);

	virtual BeProperty *Create()
	{
		return new BeAvcInitWithUnmapMemProperty;
	}
};

/* How long the decoder waits to insert an access unit, up to 600000 ("avc-au-insert-wait"). */
class BeAvcAuInsertWaitProperty : public BeProperty {
public:
	virtual ~BeAvcAuInsertWaitProperty();
	BeAvcAuInsertWaitProperty();
	bool SetSupported();
	bool Set(int32_t wait);

	virtual BeProperty *Create()
	{
		return new BeAvcAuInsertWaitProperty;
	}
};

#endif
