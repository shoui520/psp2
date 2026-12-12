#ifndef BE_PASSTHROUGH_H
#define BE_PASSTHROUGH_H

#include "be_port.h"

void bePassThroughUnregister();

extern BePropertySet *g_bePassThroughInputProperties;

class BePassThroughInPort : public BeMport {
public:
	BePassThroughInPort();
	virtual ~BePassThroughInPort();

	virtual bool AddProperty(BeProperty *property)
	{
		if (g_bePassThroughInputProperties == 0 || !g_bePassThroughInputProperties->Accepts(property))
			return false;
		return m_properties->Add(property);
	}

	virtual bool Accepts(BePropertySet *properties)
	{
		if (g_bePassThroughInputProperties == 0)
			return false;
		return g_bePassThroughInputProperties->AcceptsAll(properties);
	}
};

extern BePropertySet *g_bePassThroughOutputProperties;

class BePassThroughOutPort : public BeMport {
public:
	BePassThroughOutPort();
	virtual ~BePassThroughOutPort();

	virtual bool AddProperty(BeProperty *property)
	{
		if (g_bePassThroughOutputProperties == 0 || !g_bePassThroughOutputProperties->Accepts(property))
			return false;
		return m_properties->Add(property);
	}

	virtual bool Accepts(BePropertySet *properties)
	{
		if (g_bePassThroughOutputProperties == 0)
			return false;
		return g_bePassThroughOutputProperties->AcceptsAll(properties);
	}
};

#endif
