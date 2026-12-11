/*
 * The MP3 decoder component (kind BE_KIND_MP3DEC): access units come in through its input port
 * and its thread decodes each with SceAudiodec into a buffer the component after its output port
 * lends, then pushes the frame on. The decoder's context is SceAudiodec's own or, with
 * "mp3-initwith-unmapmem", memory of a block the component opens for the codec engine.
 *
 * The thread and memory block names and the property names are Sony's; the class, member and
 * constant names are ours.
 */
#ifndef BE_MP3DEC_H
#define BE_MP3DEC_H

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

#define BE_MP3DEC_COND_COUNT		5
#define BE_MP3DEC_THREAD_PRIORITY	170
#define BE_MP3DEC_THREAD_STACK_SIZE	0x4000
#define BE_MP3DEC_CHANNELS		2
#define BE_MP3DEC_SAMPLE_RATE		48000
#define BE_MP3DEC_SAMPLE_SIZE		16
/* PCM bytes a channel of the largest frame takes: 1152 samples */
#define BE_MP3DEC_FRAME_SIZE		2304
/* the layer field of a Layer III header */
#define BE_MP3DEC_LAYER3		1

/* The codec engine's block: the context with room for its header, in whole megabytes. */
#define BE_MP3DEC_CONTEXT_ALIGN		0x100
#define BE_MP3DEC_BLOCK_SIZE(contextSize)	(((contextSize) + 0x1020FF) & ~0xFFFFF)

/* m_flags */
#define BE_MP3DEC_RUNNING		0x00000001
#define BE_MP3DEC_PLAYING		0x00000002
#define BE_MP3DEC_PAUSE_REQUEST		0x00000100
#define BE_MP3DEC_PLAY_REQUEST		0x00000200
#define BE_MP3DEC_FLUSH_REQUEST		0x00010000
#define BE_MP3DEC_COMMAND		0x80000000	/* a request waits for the thread */

/* m_mutex's condition variables */
#define BE_MP3DEC_COND_PLAYING		0
#define BE_MP3DEC_COND_FLUSHING		2	/* the thread dropped what it held */
#define BE_MP3DEC_COND_FLUSHED		3	/* the ports are empty: the thread may go on */
#define BE_MP3DEC_COND_PAUSED		4

/* The capabilities of the component and of its ports. */
extern BePropertySet *g_beMp3decCapabilities;
extern BePropertySet *g_beMp3decInportCapabilities;
extern BePropertySet *g_beMp3decOutportCapabilities;

class BeMp3decInPort : public BeMport {
public:
	BeMp3decInPort();
	virtual ~BeMp3decInPort();

	virtual bool AddProperty(BeProperty *property)
	{
		if (g_beMp3decInportCapabilities == 0 || !g_beMp3decInportCapabilities->Accepts(property))
			return false;
		return m_properties->Add(property);
	}

	virtual bool Accepts(BePropertySet *properties)
	{
		if (g_beMp3decInportCapabilities == 0)
			return false;
		return g_beMp3decInportCapabilities->AcceptsAll(properties);
	}
};

class BeMp3decOutPort : public BeMport {
public:
	BeMp3decOutPort();
	virtual ~BeMp3decOutPort();

	virtual bool AddProperty(BeProperty *property)
	{
		if (g_beMp3decOutportCapabilities == 0 || !g_beMp3decOutportCapabilities->Accepts(property))
			return false;
		return m_properties->Add(property);
	}

	virtual bool Accepts(BePropertySet *properties)
	{
		if (g_beMp3decOutportCapabilities == 0)
			return false;
		return g_beMp3decOutportCapabilities->AcceptsAll(properties);
	}
};

class BeMp3dec : public BeDecoderComponent<BE_KIND_MP3DEC> {
public:
	BeMp3dec();
	/* Deletes the decoder and gives back the codec engine's memory and its block. */
	bool DeleteDecoderExternal();
	virtual bool Close();
	virtual ~BeMp3dec();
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

	BeMp3decInPort *m_inPort;
	BeMp3decOutPort *m_outPort;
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
BeMp3decInPort *beMp3decInPortCreate(BeMp3dec *component);
BeMp3decOutPort *beMp3decOutPortCreate(BeMp3dec *component);

/* Registers the component kind; its creator, or 0 when it is registered already or fails. */
BeComponentCreator beMp3decRegister(void);
void beMp3decUnregister(void);
BeComponentCreator beMp3decComponentRegister(void);
void beMp3decComponentUnregister(void);

#endif
