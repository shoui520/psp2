#include "be_passthrough.h"
#include "be_component.h"
#include "be_property.h"
#include "be_kind.h"

BePropertySet *g_bePassThroughProperties;
BePropertySet *g_bePassThroughInputProperties;
BePropertySet *g_bePassThroughOutputProperties;

void bePassThroughUnregister()
{
	beComponentUnregister(BE_KIND_USERDEF + 1);
	if (g_bePassThroughProperties) {
		delete g_bePassThroughProperties;
		g_bePassThroughProperties = 0;
	}
	if (g_bePassThroughInputProperties) {
		delete g_bePassThroughInputProperties;
		g_bePassThroughInputProperties = 0;
	}
	if (g_bePassThroughOutputProperties) {
		delete g_bePassThroughOutputProperties;
		g_bePassThroughOutputProperties = 0;
	}
}

BePassThroughInPort::BePassThroughInPort()
{
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

BePassThroughInPort::~BePassThroughInPort()
{
	Close();
}

BePassThroughOutPort::BePassThroughOutPort()
{
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

BePassThroughOutPort::~BePassThroughOutPort()
{
	Close();
}
