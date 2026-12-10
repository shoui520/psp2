/*
 * The audio frame buffer's properties: the "framebuf" marker and the frame count, the frames held
 * back, frame size, alignment and external buffer. The strings are Sony's; the class names are
 * ours.
 */
#ifndef BE_AFRAMEBUF_PROPERTY_H
#define BE_AFRAMEBUF_PROPERTY_H

#include "be_property.h"

/* The stream a frame buffer holds: "afrmbuf" read as a big-endian 64-bit value. */
#define BE_AVDATAID_AFRMBUF	0x6166726D62756600ULL

/* Marks a component as an audio frame buffer ("framebuf"). */
class BeFramebufProperty : public BeProperty {
public:
	virtual ~BeFramebufProperty();
	BeFramebufProperty();

	virtual BeProperty *Create()
	{
		return new BeFramebufProperty;
	}
};

/* How many frames the buffer holds ("aframebuf-count"). */
class BeAframebufCountProperty : public BeProperty {
public:
	virtual ~BeAframebufCountProperty();
	BeAframebufCountProperty();
	bool SetSupported();
	bool Set(uint32_t count);

	virtual BeProperty *Create()
	{
		return new BeAframebufCountProperty;
	}
};

/* How many frames the buffer holds back ("aframebuf-hold-cnt"). */
class BeAframebufHoldCountProperty : public BeProperty {
public:
	virtual ~BeAframebufHoldCountProperty();
	BeAframebufHoldCountProperty();
	bool SetSupported();
	bool Set(uint32_t count);

	virtual BeProperty *Create()
	{
		return new BeAframebufHoldCountProperty;
	}
};

/* A frame's size ("aframebuf-size"). */
class BeAframebufSizeProperty : public BeProperty {
public:
	virtual ~BeAframebufSizeProperty();
	BeAframebufSizeProperty();
	bool SetSupported();
	bool Set(uint32_t size);

	virtual BeProperty *Create()
	{
		return new BeAframebufSizeProperty;
	}
};

/* The buffer's alignment ("aframebuf-align"). */
class BeAframebufAlignProperty : public BeProperty {
public:
	virtual ~BeAframebufAlignProperty();
	BeAframebufAlignProperty();
	bool SetSupported();
	bool Set(uint32_t align);

	virtual BeProperty *Create()
	{
		return new BeAframebufAlignProperty;
	}
};

/* A buffer the caller provides; a buffer offering none accepts only none ("aframebuf-extbuf"). */
class BeAframebufExtBufProperty : public BeProperty {
public:
	virtual ~BeAframebufExtBufProperty();
	BeAframebufExtBufProperty();
	virtual bool Accepts(BeProperty *other);
	bool SetSupported();
	bool Set(void *buffer);

	virtual BeProperty *Create()
	{
		return new BeAframebufExtBufProperty;
	}
};

#endif
