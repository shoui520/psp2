/*
 * The AVC decoder component's registration and its ports: see be_avcdec.h.
 */
#include <stdint.h>
#include <scetypes.h>
#include "be_avcdec.h"

BePropertySet *g_beAvcdecInportCapabilities;
BePropertySet *g_beAvcdecOutportCapabilities;

BeComponentCreator beAvcdecRegister(void)
{
	return beAvcdecComponentRegister();
}

void beAvcdecUnregister(void)
{
	beAvcdecComponentUnregister();
}

BeAvcdecInPort::BeAvcdecInPort()
{
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

BeAvcdecInPort *beAvcdecInPortCreate(BeAvcdec *component)
{
	return new BeAvcdecInPort;
}

BeAvcdecOutPort::BeAvcdecOutPort()
{
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

BeAvcdecOutPort *beAvcdecOutPortCreate(BeAvcdec *component)
{
	return new BeAvcdecOutPort;
}

BeAvcdecInPort::~BeAvcdecInPort()
{
	Close();
}

BeAvcdecOutPort::~BeAvcdecOutPort()
{
	Close();
}
