/*
 * The ring buffer's properties: the "ringbuf" marker, its read chunk size, its size, its read
 * position, its temporary playlist URL and its flush wait. The strings are Sony's; the class names are ours.
 */
#ifndef BE_RINGBUF_PROPERTY_H
#define BE_RINGBUF_PROPERTY_H

#include "be_property.h"

/* Marks a component as a ring buffer ("ringbuf"); it carries no value. */
class BeRingbufProperty : public BeProperty {
public:
	virtual ~BeRingbufProperty();
	BeRingbufProperty();

	virtual BeProperty *Create()
	{
		return new BeRingbufProperty;
	}
};

/* The size the ring buffer reads in one chunk ("ringbuf-rchunksize"). */
class BeRingbufReadChunkSizeProperty : public BeProperty {
public:
	virtual ~BeRingbufReadChunkSizeProperty();
	BeRingbufReadChunkSizeProperty();
	bool SetSupported();
	bool Set(uint32_t size);

	virtual BeProperty *Create()
	{
		return new BeRingbufReadChunkSizeProperty;
	}
};

/* The ring buffer's size ("ringbuf-size"). */
class BeRingbufSizeProperty : public BeProperty {
public:
	virtual ~BeRingbufSizeProperty();
	BeRingbufSizeProperty();
	bool SetSupported();
	bool Set(uint32_t size);

	virtual BeProperty *Create()
	{
		return new BeRingbufSizeProperty;
	}
};

/* Where the ring buffer keeps its read position, 1 to 50 ("ringbuf-center"). */
class BeRingbufCenterProperty : public BeProperty {
public:
	virtual ~BeRingbufCenterProperty();
	BeRingbufCenterProperty();
	bool SetSupported();
	bool Set(uint32_t center);

	virtual BeProperty *Create()
	{
		return new BeRingbufCenterProperty;
	}
};

/*
 * The temporary playlist URL ("ringbuf-temppurl"). A buffer offering no URL accepts any local
 * path.
 */
class BeRingbufTempPurlProperty : public BeProperty {
public:
	virtual ~BeRingbufTempPurlProperty();
	BeRingbufTempPurlProperty();
	virtual bool Accepts(BeProperty *other);
	bool SetSupported();
	bool Set(const char *url);

	virtual BeProperty *Create()
	{
		return new BeRingbufTempPurlProperty;
	}
};

/* How long a flush waits, -1 for ever ("ringbuf-flushwait"). */
class BeRingbufFlushWaitProperty : public BeProperty {
public:
	virtual ~BeRingbufFlushWaitProperty();
	BeRingbufFlushWaitProperty();
	bool SetSupported();
	bool Set(int32_t wait);

	virtual BeProperty *Create()
	{
		return new BeRingbufFlushWaitProperty;
	}
};

#endif
