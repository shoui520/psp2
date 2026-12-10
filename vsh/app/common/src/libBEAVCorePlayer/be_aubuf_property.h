/*
 * The access-unit buffer's properties: the stream it holds, its element type, size, alignment,
 * external buffer and how deep access-unit processing may recurse. The strings are Sony's; the
 * class names are ours.
 */
#ifndef BE_AUBUF_PROPERTY_H
#define BE_AUBUF_PROPERTY_H

#include "be_property.h"

/* The streams an access-unit buffer holds, names read as big-endian 64-bit values. */
#define BE_AVDATAID_USEBOUND	0x757365626F756E64ULL	/* "usebound" */
#define BE_AVDATAID_IGNBOUND	0x69676E626F756E64ULL	/* "ignbound" */
#define BE_AVDATAID_MP4MDAT	0x6D70346D64617400ULL	/* "mp4mdat" */

/* The stream an access-unit buffer holds ("aubuf"). */
class BeAubufProperty : public BeProperty {
public:
	virtual ~BeAubufProperty();
	BeAubufProperty();
	bool SetSupported();
	bool Set(uint64_t id);

	virtual BeProperty *Create()
	{
		return new BeAubufProperty;
	}
};

/* The stream kind of the buffered elements ("aubuf-elemtype"). */
class BeAubufElemTypeProperty : public BeProperty {
public:
	virtual ~BeAubufElemTypeProperty();
	BeAubufElemTypeProperty();
	bool SetSupported();
	bool Set(int32_t type);

	virtual BeProperty *Create()
	{
		return new BeAubufElemTypeProperty;
	}
};

/* The buffer's size ("aubuf-size"). */
class BeAubufSizeProperty : public BeProperty {
public:
	virtual ~BeAubufSizeProperty();
	BeAubufSizeProperty();
	bool SetSupported();
	bool Set(uint32_t size);

	virtual BeProperty *Create()
	{
		return new BeAubufSizeProperty;
	}
};

/* The buffer's alignment ("aubuf-align"). */
class BeAubufAlignProperty : public BeProperty {
public:
	virtual ~BeAubufAlignProperty();
	BeAubufAlignProperty();
	bool SetSupported();
	bool Set(uint32_t align);

	virtual BeProperty *Create()
	{
		return new BeAubufAlignProperty;
	}
};

/* A buffer the caller provides; a buffer offering none accepts only none ("aubuf-extbuf"). */
class BeAubufExtBufProperty : public BeProperty {
public:
	virtual ~BeAubufExtBufProperty();
	BeAubufExtBufProperty();
	virtual bool Accepts(BeProperty *other);
	bool SetSupported();
	bool Set(void *buffer);

	virtual BeProperty *Create()
	{
		return new BeAubufExtBufProperty;
	}
};

/* How deep access-unit processing may recurse ("aubuf-procau-maxrecur"). */
class BeAubufProcAuMaxRecurProperty : public BeProperty {
public:
	virtual ~BeAubufProcAuMaxRecurProperty();
	BeAubufProcAuMaxRecurProperty();
	bool SetSupported();
	bool Set(uint32_t depth);

	virtual BeProperty *Create()
	{
		return new BeAubufProcAuMaxRecurProperty;
	}
};

#endif
