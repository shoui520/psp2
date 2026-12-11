/*
 * The AAC decoder component's registration and its ports: see be_aacdec.h.
 */
#include <stdint.h>
#include <scetypes.h>
#include "be_aacdec.h"

BePropertySet *g_beAacdecInportCapabilities;
BePropertySet *g_beAacdecOutportCapabilities;

BeComponentCreator beAacdecRegister(void)
{
	return beAacdecComponentRegister();
}

void beAacdecUnregister(void)
{
	beAacdecComponentUnregister();
}

BeAacdecInPort::BeAacdecInPort()
{
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

BeAacdecInPort *beAacdecInPortCreate(BeAacdec *component)
{
	return new BeAacdecInPort;
}

BeAacdecOutPort::BeAacdecOutPort()
{
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

BeAacdecOutPort *beAacdecOutPortCreate(BeAacdec *component)
{
	return new BeAacdecOutPort;
}

BeAacdecInPort::~BeAacdecInPort()
{
	Close();
}

BeAacdecOutPort::~BeAacdecOutPort()
{
	Close();
}
