/*
 * The AAC decoder component (kind BE_KIND_AACDEC): access units come in through its input port
 * and its thread decodes each with SceAudiodec into a buffer the component after its output port
 * lends, then pushes the frame on. The decoder's context is SceAudiodec's own or, with
 * "aac-initwith-unmapmem", memory of a block the component opens for the codec engine.
 *
 * The thread and memory block names and the property names are Sony's; the class, member and
 * constant names are ours.
 */
#ifndef BE_AACDEC_H
#define BE_AACDEC_H

#include <stdint.h>
#include <scetypes.h>
#include <audiodec.h>
#include "be_object.h"
#include "be_kind.h"
#include "be_adec.h"
#include "be_component.h"
#include "be_message.h"
#include "be_mutex.h"
#include "be_port.h"
#include "be_property.h"

#define BE_AACDEC_COND_COUNT		5
#define BE_AACDEC_THREAD_PRIORITY	170
#define BE_AACDEC_THREAD_STACK_SIZE	0x4000
#define BE_AACDEC_CHANNELS		2
#define BE_AACDEC_SAMPLE_RATE		48000
#define BE_AACDEC_SAMPLE_SIZE		16
/* PCM bytes a channel of the largest frame takes: 2048 samples with SBR */
#define BE_AACDEC_FRAME_SHIFT		12
#define BE_AACDEC_SBR_RATE_FACTOR	2

/* The codec engine's block: the context with room for its header, in whole megabytes. */
#define BE_AACDEC_CONTEXT_ALIGN		0x100
#define BE_AACDEC_BLOCK_SIZE(contextSize)	(((contextSize) + 0x1020FF) & ~0xFFFFF)

/* m_flags */
#define BE_AACDEC_RUNNING		0x00000001
#define BE_AACDEC_PLAYING		0x00000002
#define BE_AACDEC_PAUSE_REQUEST		0x00000100
#define BE_AACDEC_PLAY_REQUEST		0x00000200
#define BE_AACDEC_FLUSH_REQUEST		0x00010000
#define BE_AACDEC_COMMAND		0x80000000	/* a request waits for the thread */

/* m_mutex's condition variables */
#define BE_AACDEC_COND_PLAYING		0
#define BE_AACDEC_COND_FLUSHING		2	/* the thread dropped what it held */
#define BE_AACDEC_COND_FLUSHED		3	/* the ports are empty: the thread may go on */
#define BE_AACDEC_COND_PAUSED		4

/* The capabilities of the component and of its ports. */
extern BePropertySet *g_beAacdecCapabilities;
extern BePropertySet *g_beAacdecInportCapabilities;
extern BePropertySet *g_beAacdecOutportCapabilities;

class BeAacdecInPort : public BeMport {
public:
	BeAacdecInPort();
	virtual ~BeAacdecInPort();

	virtual bool AddProperty(BeProperty *property)
	{
		if (g_beAacdecInportCapabilities == 0 || !g_beAacdecInportCapabilities->Accepts(property))
			return false;
		return m_properties->Add(property);
	}

	virtual bool Accepts(BePropertySet *properties)
	{
		if (g_beAacdecInportCapabilities == 0)
			return false;
		return g_beAacdecInportCapabilities->AcceptsAll(properties);
	}
};

class BeAacdecOutPort : public BeMport {
public:
	BeAacdecOutPort();
	virtual ~BeAacdecOutPort();

	virtual bool AddProperty(BeProperty *property)
	{
		if (g_beAacdecOutportCapabilities == 0 || !g_beAacdecOutportCapabilities->Accepts(property))
			return false;
		return m_properties->Add(property);
	}

	virtual bool Accepts(BePropertySet *properties)
	{
		if (g_beAacdecOutportCapabilities == 0)
			return false;
		return g_beAacdecOutportCapabilities->AcceptsAll(properties);
	}
};

class BeAacdec : public BeDecoderComponent<BE_KIND_AACDEC> {
public:
	BeAacdec();
	/* Deletes the decoder and gives back the codec engine's memory and its block. */
	bool DeleteDecoderExternal();
	virtual bool Close();
	virtual ~BeAacdec();
	/* Makes the decoder with its context in a block opened for the codec engine. */
	bool CreateDecoderExternal();
	virtual bool Open(BePropertySet *properties, BeEventListener *owner);
	virtual bool OnPayloadArrived(int count, BePortBase *port);
	virtual bool OnPayloadTaken(int count, BePortBase *port);
	virtual bool OnPortMessage(BePortBase *port);
	virtual BePortBase *CreatePort(BePropertySet *properties);
	virtual BePortBase *GetPort(BePropertySet *properties);
	virtual bool HandleMessage(BeMessage *message, BePortBase *port);
	virtual bool HandleCommand(BeMessage *message);
	void Run();

	BeAacdecInPort *m_inPort;
	BeAacdecOutPort *m_outPort;
	SceUID m_thread;
	SceUInt32 m_flags;
	BeMutex *m_mutex;
	SceAudiodecCtrl m_ctrl;
	SceAudiodecInfo m_info;
	SceUID m_memBlock;
	SceUID m_unmapBlock;
	SceUIntVAddr m_context;
};

/* The component's ports, made for component. */
BeAacdecInPort *beAacdecInPortCreate(BeAacdec *component);
BeAacdecOutPort *beAacdecOutPortCreate(BeAacdec *component);

/* Registers the component kind; its creator, or 0 when it is registered already or fails. */
BeComponentCreator beAacdecRegister(void);
void beAacdecUnregister(void);
BeComponentCreator beAacdecComponentRegister(void);
void beAacdecComponentUnregister(void);

#endif
