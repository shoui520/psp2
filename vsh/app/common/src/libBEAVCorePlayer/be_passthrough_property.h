/*
 * The properties of the player's pass-through elements: the "pass-through" marker, the element's
 * id ("passthrough-elemid"), its stream kind ("passthrough-elemkind") and the size it reads its
 * input in ("passthrough-rchunksize"). The strings are Sony's; the class and member names are ours.
 */
#ifndef BE_PASSTHROUGH_PROPERTY_H
#define BE_PASSTHROUGH_PROPERTY_H

#include "be_property.h"

/* The "pass-through" property's value: "pass-thr" read as a big-endian 64-bit value. */
#define BE_PASSTHROUGH_ID	0x706173732D746872ULL

/* The read chunk sizes a pass-through element accepts. */
#define BE_PASSTHROUGH_RCHUNKSIZE_MIN	0x1000
#define BE_PASSTHROUGH_RCHUNKSIZE_MAX	0x40000

class BePassThroughProperty : public BeProperty {
public:
	BePassThroughProperty();

	virtual ~BePassThroughProperty()
	{
		Clear();
	}

	virtual BeProperty *Create()
	{
		return new BePassThroughProperty;
	}
};

class BePassThroughElemIdProperty : public BeProperty {
public:
	BePassThroughElemIdProperty();
	bool SetSupported();
	bool Set(int id);

	virtual ~BePassThroughElemIdProperty()
	{
		Clear();
	}

	virtual BeProperty *Create()
	{
		return new BePassThroughElemIdProperty;
	}
};

class BePassThroughElemKindProperty : public BeProperty {
public:
	BePassThroughElemKindProperty();
	bool SetSupported();
	bool Set(int kind);

	virtual ~BePassThroughElemKindProperty()
	{
		Clear();
	}

	virtual BeProperty *Create()
	{
		return new BePassThroughElemKindProperty;
	}
};

class BePassThroughRChunkSizeProperty : public BeProperty {
public:
	BePassThroughRChunkSizeProperty();
	bool SetSupported();
	bool Set(uint32_t size);

	virtual ~BePassThroughRChunkSizeProperty()
	{
		Clear();
	}

	virtual BeProperty *Create()
	{
		return new BePassThroughRChunkSizeProperty;
	}
};

#endif
