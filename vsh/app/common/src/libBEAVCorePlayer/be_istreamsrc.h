/*
 * The input stream source component (kind BE_KIND_ISTREAMSRC): the start of a player's graph.
 * It opens the stream its properties name ("istreamurl", "istreamperm", "istreamoption"), or
 * takes the one it is handed ("istreaminstance"), and answers the read, write and seek messages
 * that come through its two ports with the stream's bytes, each payload carrying the descriptor
 * of where its bytes sit in the stream. A stream that carries its access units already split
 * answers the AU manager's requests through the output port as well.
 *
 * The property names are Sony's; the class, member and constant names are ours.
 */
#ifndef BE_ISTREAMSRC_H
#define BE_ISTREAMSRC_H

#include <stdint.h>
#include <scetypes.h>
#include "be_object.h"
#include "be_kind.h"
#include "be_component.h"
#include "be_message.h"
#include "be_port.h"
#include "be_stream.h"
#include "be_auman.h"
#include "be_avsrc_property.h"

/* m_state */
#define BE_ISTREAMSRC_OPEN		0x00000001
#define BE_ISTREAMSRC_PLAYING		0x00000002
#define BE_ISTREAMSRC_PLAYER_RESUMED	0x00000004	/* the live player last resumed */
#define BE_ISTREAMSRC_FLUSHING		0x00010000

/* What the host hands over as "istreamoption": the stream's options follow its own settings. */
typedef struct BeIstreamOption {
	SceUInt32 hostSettings[6];
	const BeStreamOption *streamOption;
} BeIstreamOption;

extern BePropertySet *g_beIstreamsrcCapabilities;
extern BePropertySet *g_beIstreamsrcPortCapabilities;

/* Both ports: the input port takes what is written to the stream, the output port its bytes. */
class BeIstreamsrcPort : public BeMport {
public:
	BeIstreamsrcPort();
	virtual ~BeIstreamsrcPort();

	virtual bool AddProperty(BeProperty *property)
	{
		if (g_beIstreamsrcPortCapabilities == 0 ||
		    !g_beIstreamsrcPortCapabilities->Accepts(property))
			return false;
		return m_properties->Add(property);
	}

	virtual bool Accepts(BePropertySet *properties)
	{
		if (g_beIstreamsrcPortCapabilities == 0)
			return false;
		return g_beIstreamsrcPortCapabilities->AcceptsAll(properties);
	}
};

class BeIstreamsrc : public BeAvComponent {
public:
	BeIstreamsrc();
	virtual bool Close();
	virtual ~BeIstreamsrc();
	virtual bool Open(BePropertySet *properties, BeEventListener *owner);
	/* Takes stream, opened already, closing it with the component when closeStream is set. */
	virtual bool OpenStream(BeStream *stream, bool closeStream, void *option, SceSize optionSize,
		BeEventListener *owner);
	virtual bool OnPayloadArrived(int count, BePortBase *port);
	virtual bool OnPayloadTaken(int count, BePortBase *port);
	virtual bool OnPortMessage(BePortBase *port);
	virtual BePortBase *CreatePort(BePropertySet *properties);
	virtual BePortBase *GetPort(BePropertySet *properties);
	/* Nothing in the library calls it. */
	bool CanCreateOutputs();
	bool EndAuStream(BeAuManStreamEndMessage *message);
	bool PutBackAu(BeAuManAuNoticeMessage *message);
	/* Makes the scratch buffer hold at least size bytes. */
	bool ReserveBuffer(SceUInt32 size);
	bool GetAu(BeAuManAuRequestMessage *message, BePortBase *port);
	bool Seek(BeStreamSeekMessage *message);
	bool WriteAt(BeStreamWriteAtMessage *message, BePortBase *port);
	bool ReadAt(BeStreamReadAtMessage *message, BePortBase *port);
	bool Write(BeStreamWriteMessage *message, BePortBase *port);
	bool Read(BeStreamReadMessage *message, BePortBase *port);
	virtual bool HandleMessage(BeMessage *message, BePortBase *port);
	virtual bool HandleCommand(BeMessage *message);

	void Lock()
	{
		while (beOsAtomicCompareAndSwap32(&m_lock, 0, 1) == 1)
			beOsSleepUs(10);
	}

	void Unlock()
	{
		beOsAtomicCompareAndSwap32(&m_lock, 1, 0);
	}

	/* The stream, as the random-access stream it is when m_randomAccess is set. */
	BeRandomAccessStream *GetRandomAccessStream()
	{
		return static_cast<BeRandomAccessStream *>(m_stream);
	}

	BeIstreamsrcPort *m_inPort;
	BeIstreamsrcPort *m_outPort;
	BeStream *m_stream;
	SceInt64 m_size;		/* the stream's size, -1 while it is unknown */
	bool m_randomAccess;
	bool m_ownsStream;
	SceUInt32 m_state;
	void *m_buffer;			/* the scratch buffer reads go to when the message brings none */
	SceUInt32 m_bufferSize;
	volatile uint32_t m_lock;
};

/* Registers the component kind; its creator, or 0 when it fails. */
BeComponentCreator beIstreamsrcRegister(void);
void beIstreamsrcUnregister(void);

#endif
