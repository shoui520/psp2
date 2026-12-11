/*
 * The video frame buffer's properties: the "framebuf" marker and the frame count, the frames held
 * back, frame size, alignment and external buffers. The strings are Sony's; the class names are
 * ours.
 */
#ifndef BE_VFRAMEBUF_PROPERTY_H
#define BE_VFRAMEBUF_PROPERTY_H

#include "be_property.h"

/* The stream a frame buffer holds: "vfrmbuf" read as a big-endian 64-bit value. */
#define BE_AVDATAID_VFRMBUF	0x7666726D62756600ULL

/* The fewest and the most frames a video frame buffer holds. */
#define BE_VFRAMEBUF_COUNT_MIN	2
#define BE_VFRAMEBUF_COUNT_MAX	10

/* Marks a component as a video frame buffer ("framebuf"). */
class BeVframebufProperty : public BeProperty {
public:
	virtual ~BeVframebufProperty();
	BeVframebufProperty();

	virtual BeProperty *Create()
	{
		return new BeVframebufProperty;
	}
};

/* How many frames the buffer holds ("vframebuf-count"). */
class BeVframebufCountProperty : public BeProperty {
public:
	virtual ~BeVframebufCountProperty();
	BeVframebufCountProperty();
	bool SetSupported();
	bool Set(uint32_t count);

	virtual BeProperty *Create()
	{
		return new BeVframebufCountProperty;
	}
};

/* How many frames the buffer holds back ("vframebuf-hold-cnt"). */
class BeVframebufHoldCountProperty : public BeProperty {
public:
	virtual ~BeVframebufHoldCountProperty();
	BeVframebufHoldCountProperty();
	bool SetSupported();
	bool Set(uint32_t count);

	virtual BeProperty *Create()
	{
		return new BeVframebufHoldCountProperty;
	}
};

/* A frame's size ("vframebuf-size"). */
class BeVframebufSizeProperty : public BeProperty {
public:
	virtual ~BeVframebufSizeProperty();
	BeVframebufSizeProperty();
	bool SetSupported();
	bool Set(uint32_t size);

	virtual BeProperty *Create()
	{
		return new BeVframebufSizeProperty;
	}
};

/* The buffer's alignment ("vframebuf-align"). */
class BeVframebufAlignProperty : public BeProperty {
public:
	virtual ~BeVframebufAlignProperty();
	BeVframebufAlignProperty();
	bool SetSupported();
	bool Set(uint32_t align);

	virtual BeProperty *Create()
	{
		return new BeVframebufAlignProperty;
	}
};

/*
 * The frames the caller provides, one buffer each; a buffer offering none accepts any number of
 * them ("vframebuf-extbuf").
 */
class BeVframebufExtBufProperty : public BeProperty {
public:
	virtual ~BeVframebufExtBufProperty();
	BeVframebufExtBufProperty();
	virtual bool Accepts(BeProperty *other);
	bool SetSupported();
	bool Set(void **buffers, uint32_t count);

	virtual BeProperty *Create()
	{
		return new BeVframebufExtBufProperty;
	}
};

#endif
