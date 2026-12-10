/*
 * BECore's reference-counted messages.
 */
#include "be_os.h"
#include "be_message.h"

/* the serial number the next message gets; it wraps before reaching -1 (the name is ours) */
int g_beMessageSerial;

BeMessage::BeMessage()
{
	m_id = 0;
	beOsAtomicExchange32(&m_refCount, 1);
	m_serial = g_beMessageSerial++;
	if (g_beMessageSerial == -1)
		g_beMessageSerial = 0;
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}

BeMessage *BeMessage::AddRef()
{
	beOsAtomicIncrement32(&m_refCount);
	return this;
}

void BeMessage::Release()
{
	if (this == 0)
		return;
	beOsAtomicDecrement32(&m_refCount);
	if (beOsAtomicCompareAndSwap32(&m_refCount, 0, 0) == 0)
		delete this;
}
