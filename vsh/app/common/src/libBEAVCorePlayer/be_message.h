/*
 * BECore's messages: reference-counted objects the components pass each other through their
 * ports, each with a message id and a serial number taken from a counter shared by all messages.
 * The class and member names are ours: Sony's binary carries none.
 */
#ifndef BE_MESSAGE_H
#define BE_MESSAGE_H

#include <stdint.h>
#include <scetypes.h>
#include "be_object.h"

#define BE_MESSAGE_KIND		40000

class BeMessage : public BeNamedObject {
public:
	BeMessage();
	virtual ~BeMessage() {}

	static int GetVersion()
	{
		return 1;
	}

	static bool IsKindOf(int kind)
	{
		return kind == BE_MESSAGE_KIND;
	}

	virtual bool GetInterface(BeInterface *iface)
	{
		if (this == 0 || iface == 0)
			return false;
		iface->object = this;
		iface->kind = BE_MESSAGE_KIND;
		iface->getVersion = GetVersion;
		iface->isKindOf = IsKindOf;
		return true;
	}

	int GetId()
	{
		return m_id;
	}

	int GetSerial()
	{
		return m_serial;
	}

	BeMessage *AddRef();
	/* Drops a reference; the last one deletes the message. */
	void Release();

protected:
	int m_id;
	int m_serial;
	volatile uint32_t m_refCount;
};

#endif
