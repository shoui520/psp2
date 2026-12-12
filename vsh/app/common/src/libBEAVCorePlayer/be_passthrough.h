#ifndef BE_PASSTHROUGH_H
#define BE_PASSTHROUGH_H

#include "be_port.h"
#include "be_component.h"
#include "be_component_info.h"
#include "be_mutex.h"

BeComponentCreator bePassThroughRegister();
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

class BePassThroughInfo : public BeComponentInfo {
public:
	BePassThroughInfo()
	{
		m_bitrate = 0;
		m_readSize = 0;
		m_kind = BE_KIND_USERDEF + 1;
	}

	SceInt64 m_bitrate;
	int m_readSize;
};

class BePassThrough : public BeComponent {
public:
	BePassThrough();
	static BeComponent *Create(int kind, BePropertySet *properties);
	virtual ~BePassThrough();
	virtual bool Open(BePropertySet *properties, BeEventListener *owner);
	virtual bool Close();
	virtual bool OnPayloadArrived(int count, BePortBase *port);
	virtual bool OnPayloadTaken(int count, BePortBase *port);
	virtual bool OnPortMessage(BePortBase *port);
	virtual BePortBase *CreatePort(BePropertySet *properties);
	virtual BePortBase *GetPort(BePropertySet *properties);
	virtual bool GetInfo(BeComponentInfo *info);
	virtual bool HandleMessage(BeMessage *message, BePortBase *port);
	virtual bool HandleCommand(BeMessage *message);

private:
	enum {
		RUNNING = 1,
		WORKING = 2,
		STREAM_END = 4,
		END_SENT = 0x10,
		REQUEST_STOP = 0x100,
		REQUEST_START = 0x200,
		REQUEST_FLUSH = 0x10000,
		COMMAND_PENDING = 0x80000000u
	};

	static int ThreadEntry(SceSize argSize, void *argBlock);
	void Run();
	bool OpenOutput();
	bool SendEnd(SceInt64 position);
	void SendData(SceInt64 position, const SceUInt8 *data, int length, int *consumed);

	SceUInt32 m_skipBytes;
	BePassThroughInPort *m_inPort;
	BePassThroughOutPort *m_outPort;
	SceUID m_thread;
	int m_elemKind;
	int m_elemId;
	int m_readSize;
	SceUInt32 m_flags;
	BeMutex *m_mutex;
	SceInt64 m_bitrate;
};

#endif
