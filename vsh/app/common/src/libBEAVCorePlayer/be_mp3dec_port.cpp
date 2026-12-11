/*
 * The MP3 decoder component's registration and its ports: see be_mp3dec.h.
 */
#include <stdint.h>
#include <scetypes.h>
#include "be_mp3dec.h"

BePropertySet *g_beMp3decInportCapabilities;
BePropertySet *g_beMp3decOutportCapabilities;

BeComponentCreator beMp3decRegister(void)
{
	return beMp3decComponentRegister();
}

void beMp3decUnregister(void)
{
	beMp3decComponentUnregister();
}

BeMp3decInPort::BeMp3decInPort()
{
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

BeMp3decInPort *beMp3decInPortCreate(BeMp3dec *component)
{
	return new BeMp3decInPort;
}

BeMp3decOutPort::BeMp3decOutPort()
{
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

BeMp3decOutPort *beMp3decOutPortCreate(BeMp3dec *component)
{
	return new BeMp3decOutPort;
}

BeMp3decInPort::~BeMp3decInPort()
{
	Close();
}

BeMp3decOutPort::~BeMp3decOutPort()
{
	Close();
}
