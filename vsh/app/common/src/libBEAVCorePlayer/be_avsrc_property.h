/*
 * The AV source's properties: the "avsrc" marker and the input stream it opens, with that
 * stream's URL, permission, options, instance and close option. The strings are Sony's; the class
 * names are ours.
 */
#ifndef BE_AVSRC_PROPERTY_H
#define BE_AVSRC_PROPERTY_H

#include "be_property.h"

/* The stream an AV source delivers: "istream" read as a big-endian 64-bit value. */
#define BE_AVDATAID_ISTREAM	0x6973747265616D00ULL

/* Marks a component as an AV source of an input stream ("avsrc"). */
class BeAvsrcProperty : public BeProperty {
public:
	virtual ~BeAvsrcProperty();
	BeAvsrcProperty();

	virtual BeProperty *Create()
	{
		return new BeAvsrcProperty;
	}

	virtual bool Accepts(BeProperty *other)
	{
		bool result = false;

		if (BeProperty::Accepts(other) &&
		    g_beOsClib.strncmp(m_name, "avsrc", g_beOsClib.strlen("avsrc")) == 0 &&
		    m_values.Get(0)->value.uint64Value == BE_AVDATAID_ISTREAM)
			result = true;
		return result;
	}
};

/* The input stream's URL; a source offering no URL accepts any ("istreamurl"). */
class BeIstreamUrlProperty : public BeProperty {
public:
	virtual ~BeIstreamUrlProperty();
	BeIstreamUrlProperty();
	virtual bool Accepts(BeProperty *other);
	bool SetSupported();
	bool Set(const char *url);

	virtual BeProperty *Create()
	{
		return new BeIstreamUrlProperty;
	}
};

/* The input stream's permission; a source offering 0 accepts any other ("istreamperm"). */
class BeIstreamPermProperty : public BeProperty {
public:
	virtual ~BeIstreamPermProperty();
	BeIstreamPermProperty();
	virtual bool Accepts(BeProperty *other);
	bool SetSupported();
	bool Set(uint32_t permission);

	virtual BeProperty *Create()
	{
		return new BeIstreamPermProperty;
	}
};

/* The input stream's options; a source offering none accepts any ("istreamoption"). */
class BeIstreamOptionProperty : public BeProperty {
public:
	virtual ~BeIstreamOptionProperty();
	BeIstreamOptionProperty();
	virtual bool Accepts(BeProperty *other);
	bool SetSupported();
	bool Set(void *option, SceSize size);

	virtual BeProperty *Create()
	{
		return new BeIstreamOptionProperty;
	}
};

/* The input stream object itself; a source offering none accepts any ("istreaminstance"). */
class BeIstreamInstanceProperty : public BeProperty {
public:
	virtual ~BeIstreamInstanceProperty();
	BeIstreamInstanceProperty();
	virtual bool Accepts(BeProperty *other);
	bool SetSupported();
	bool Set(void *instance);

	virtual BeProperty *Create()
	{
		return new BeIstreamInstanceProperty;
	}
};

/* Whether the source closes the input stream ("istreamcloseopt"). */
class BeIstreamCloseOptProperty : public BeProperty {
public:
	virtual ~BeIstreamCloseOptProperty();
	BeIstreamCloseOptProperty();
	bool SetSupported();
	bool Set(uint8_t close);

	virtual BeProperty *Create()
	{
		return new BeIstreamCloseOptProperty;
	}
};

#endif
