/*
 * The ring buffer component (kind BE_KIND_RINGBUF): it sits between a stream source and its
 * reader. A thread reads the source ahead in chunks into a ring, in memory or in the temporary
 * file "ringbuf-temppurl" names, and the reader's read and seek messages are answered from the
 * ring while the offset they ask for is inside it. The ring keeps a share of itself
 * ("ringbuf-center", in percent) behind the read position, so short seeks back stay inside it.
 *
 * The class, member, function and constant names are ours: Sony's binary carries none.
 */
#ifndef BE_RINGBUF_H
#define BE_RINGBUF_H

#include <stdint.h>
#include <scetypes.h>
#include "be_object.h"
#include "be_kind.h"
#include "be_component.h"
#include "be_component_info.h"
#include "be_event.h"
#include "be_message.h"
#include "be_port.h"

/* m_state */
#define BE_RINGBUF_RUNNING	0x00000001
#define BE_RINGBUF_PLAYING	0x00000002
#define BE_RINGBUF_FLUSHING	0x00010000
/* not at normal speed: reads at an offset go straight to the source */
#define BE_RINGBUF_BYPASS	0x00020000

#define BE_RINGBUF_READ_CHUNK_SIZE	0x1000
#define BE_RINGBUF_SIZE			0x400000
#define BE_RINGBUF_CENTER		50
#define BE_RINGBUF_THREAD_PRIORITY	175
#define BE_RINGBUF_THREAD_STACK_SIZE	0x4000
/* the speed a seek command carries for normal playback */
#define BE_RINGBUF_SPEED_NORMAL		100
/* how often the received bit rate is measured, in microseconds */
#define BE_RINGBUF_BITRATE_PERIOD	500000

/* The data of BE_EVENT_FILEIO_ERROR: the file and how much of the last write reached it. */
class BeFileIoError {
public:
	BeFileIoError()
	{
		url = 0;
		size = 0;
	}

	virtual ~BeFileIoError() {}

	const char *url;
	int size;
};

class BeFileIoErrorEvent : public BeEvent {
public:
	BeFileIoErrorEvent()
	{
		m_id = BE_EVENT_FILEIO_ERROR;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	BeFileIoError m_data;
};

class BeRingbuf : public BeAvComponent {
public:
	BeRingbuf();
	/* Ends the thread and frees the ring. */
	void Stop();
	virtual bool Close();
	virtual ~BeRingbuf();
	/* Makes the ring the properties ask for and starts the thread. */
	bool Start();
	virtual bool Open(BePropertySet *properties, BeEventListener *owner);
	virtual bool OnPayloadArrived(int count, BePortBase *port);
	virtual bool OnPayloadTaken(int count, BePortBase *port);
	virtual bool OnPortMessage(BePortBase *port);
	virtual BePortBase *CreatePort(BePropertySet *properties);
	virtual BePortBase *GetPort(BePropertySet *properties);
	/* The bytes the ring holds. */
	int GetLevel();
	/* The most bytes the ring holds. */
	int GetCapacity();
	virtual bool GetInfo(BeComponentInfo *info);
	/* Drops count bytes from the ring's start, all of them when it holds no more; the bytes dropped. */
	int Skip(int count);
	bool HandleSeek(BeStreamSeekMessage *message);
	bool HandleReadAt(BeStreamReadAtMessage *message, BePortBase *port);
	bool HandleRead(BeStreamReadMessage *message, BePortBase *port);
	virtual bool HandleMessage(BeMessage *message, BePortBase *port);
	virtual bool HandleCommand(BeMessage *message);
	/* The bytes the ring still takes. */
	int GetFree();
	bool Write(const void *data, int size);
	void Run();
	/* Copies up to size bytes from offset bytes into the ring; the bytes copied. */
	int Peek(void *buffer, int size, int offset);
	/* Copies up to size bytes from the read position and moves it; the bytes copied. */
	virtual SceInt64 Read(void *buffer, SceUInt32 size);

	/* Reports a write to the temporary file that took only written bytes. */
	void ReportWriteError(int written)
	{
		BeProperty *tempPurl = m_properties->Find("ringbuf-temppurl");
		const char *url = 0;

		if (tempPurl != 0)
			url = tempPurl->GetValue(0)->value.string;

		BeFileIoErrorEvent event;

		event.m_data.url = url;
		event.m_data.size = written;
		beComponentSendEvent(this, &event);
	}

	BePortBase *m_inPort;
	BePortBase *m_outPort;
	int m_mutex;
	SceUID m_thread;
	SceUInt32 m_readChunkSize;
	SceUInt32 m_state;
	char *m_buffer;
	SceUInt32 m_readIndex;
	SceUInt32 m_writeIndex;
	SceUInt32 m_size;
	SceUInt32 m_center;
	SceInt64 m_streamSize;		/* -1 until a payload tells */
	SceInt64 m_windowOffset;	/* the stream offset of the ring's first byte */
	SceInt64 m_position;		/* the stream offset read next */
	SceUInt64 m_bitrate;
	SceUInt64 m_averageBitrate;
	int m_flushWait;		/* "ringbuf-flushwait", -1 without it */
	SceUID m_file;
};

/* The capabilities of the component. */
extern BePropertySet *g_beRingbufCapabilities;

/* Registers the component kind; its creator, or 0 when it fails. */
BeComponentCreator beRingbufComponentRegister(void);
void beRingbufComponentUnregister(void);

#endif
