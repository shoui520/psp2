/*
 * The properties of a component's media ports: which stream a port carries ("avdataid"), its
 * number ("mportno"), its direction ("mportkind") and its data capability ("mportdatacap").
 * The strings are Sony's; the class and member names are ours.
 */
#ifndef BE_MPORT_PROPERTY_H
#define BE_MPORT_PROPERTY_H

#include "be_property.h"

#define BE_AVDATAID_AVSTREAM	0x617673747265616DULL	/* "avstream" */
#define BE_AVDATAID_ESSTREAM	0x657373747265616DULL	/* "esstream" */

/* A media port's direction ("mportkind"). */
enum BeMportKind {
	BE_MPORT_KIND_INPUT = 0,
	BE_MPORT_KIND_OUTPUT = 1
};

/* The stream id that matches every stream: "rawdata" read as a big-endian 64-bit value. */
#define BE_AVDATAID_RAWDATA	0x7261776461746100ULL

class BeAvDataIdProperty : public BeProperty {
public:
	virtual ~BeAvDataIdProperty();
	BeAvDataIdProperty();
	virtual bool Accepts(BeProperty *other);
	bool Set(uint64_t id);

	virtual BeProperty *Create()
	{
		return new BeAvDataIdProperty;
	}
};

class BeMportNoProperty : public BeProperty {
public:
	virtual ~BeMportNoProperty();
	BeMportNoProperty();
	bool Set(uint32_t number);
	bool SetSupported();

	virtual BeProperty *Create()
	{
		return new BeMportNoProperty;
	}

	virtual bool Accepts(BeProperty *other)
	{
		bool result = false;

		if (BeProperty::Accepts(other) &&
		    g_beOsClib.strncmp(m_name, "mportno", g_beOsClib.strlen("mportno")) == 0)
			result = true;
		return result;
	}
};

class BeMportKindProperty : public BeProperty {
public:
	virtual ~BeMportKindProperty();
	BeMportKindProperty();
	bool Set(uint32_t kind);
	bool SetSupported();

	virtual BeProperty *Create()
	{
		return new BeMportKindProperty;
	}
};

class BeMportDataCapProperty : public BeProperty {
public:
	virtual ~BeMportDataCapProperty();
	BeMportDataCapProperty();
	bool Set(uint32_t capability);

	virtual BeProperty *Create()
	{
		return new BeMportDataCapProperty;
	}
};

#endif
