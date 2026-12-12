/*
 * The properties of the player's audio/video synchroniser: the "sync" marker, the clock it runs
 * on ("sync-rtc") and, on its output ports, the element the port belongs to ("sync-elemid",
 * "sync-elemkind" and the element's input port, "sync-inportptr"). The strings are Sony's; the
 * class and member names are ours.
 */
#ifndef BE_AVSYNC_PROPERTY_H
#define BE_AVSYNC_PROPERTY_H

#include "be_property.h"

class BeRtc;
class BeMport;

/* The "sync" property's value: "syncdef" read as a big-endian 64-bit value. */
#define BE_AVSYNC_ID	0x73796E6364656600ULL

class BeAvsyncProperty : public BeProperty {
public:
	BeAvsyncProperty();

	virtual ~BeAvsyncProperty()
	{
		Clear();
	}

	virtual BeProperty *Create()
	{
		return new BeAvsyncProperty;
	}
};

/* The clock the synchroniser runs on; without one it makes its own from the system time. */
class BeAvsyncRtcProperty : public BeProperty {
public:
	BeAvsyncRtcProperty();
	virtual bool Accepts(BeProperty *other);
	bool SetSupported();
	bool Set(BeRtc *rtc);

	virtual ~BeAvsyncRtcProperty()
	{
		Clear();
	}

	virtual BeProperty *Create()
	{
		return new BeAvsyncRtcProperty;
	}
};

class BeAvsyncElemIdProperty : public BeProperty {
public:
	BeAvsyncElemIdProperty();
	bool SetSupported();
	bool Set(int id);

	virtual ~BeAvsyncElemIdProperty()
	{
		Clear();
	}

	virtual BeProperty *Create()
	{
		return new BeAvsyncElemIdProperty;
	}
};

class BeAvsyncElemKindProperty : public BeProperty {
public:
	BeAvsyncElemKindProperty();
	bool SetSupported();
	bool Set(int kind);

	virtual ~BeAvsyncElemKindProperty()
	{
		Clear();
	}

	virtual BeProperty *Create()
	{
		return new BeAvsyncElemKindProperty;
	}
};

/* The input port of the element an output port is opened for. */
class BeAvsyncInportPtrProperty : public BeProperty {
public:
	BeAvsyncInportPtrProperty();
	virtual bool Accepts(BeProperty *other);
	bool SetSupported();
	bool Set(BeMport *port);

	virtual ~BeAvsyncInportPtrProperty()
	{
		Clear();
	}

	virtual BeProperty *Create()
	{
		return new BeAvsyncInportPtrProperty;
	}
};

#endif
