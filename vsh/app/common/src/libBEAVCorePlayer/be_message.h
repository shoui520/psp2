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

/*
 * Commands (ids up to BE_MESSAGE_COMMAND_MAX) a component takes once per serial and passes on
 * through its output ports. The names are ours, from what the AU manager does with them.
 */
#define BE_COMMAND_PLAY		1
#define BE_COMMAND_PAUSE	2
#define BE_COMMAND_PREPARE	3
#define BE_COMMAND_DISCARD	4
#define BE_COMMAND_FLUSH	5
#define BE_COMMAND_SEEK		6

/* Messages between components; the names are ours. */
#define BE_MESSAGE_STREAM_READ		1001	/* the stream's next bytes */
#define BE_MESSAGE_STREAM_WRITE		1002	/* the input port's payload, written on */
#define BE_MESSAGE_STREAM_READ_AT	1003	/* the stream's bytes at an offset */
#define BE_MESSAGE_STREAM_WRITE_AT	1004	/* the input port's payload, written at an offset */
#define BE_MESSAGE_STREAM_SEEK		1005	/* move the stream's read position */
#define BE_MESSAGE_AU_TICKET		1006	/* take a ticket for the next AU */
#define BE_MESSAGE_REPORT_PORTS		1102	/* report the output ports nothing is connected to yet */
#define BE_MESSAGE_BUFFER_QUERY		3000	/* how much the receiving port's stream holds */
#define BE_MESSAGE_FEED			3001	/* start or stop feeding the sender */
#define BE_MESSAGE_END_OF_STREAM	15000

/* The serial the next message takes. */
extern int g_beMessageSerial;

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

	SceUInt32 GetId()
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
	/* Makes the message a new one of id: one reference and the next serial. */
	void Renew(int id)
	{
		beOsAtomicExchange32(&m_refCount, 1);
		m_serial = g_beMessageSerial++;
		if (g_beMessageSerial == -1)
			g_beMessageSerial = 0;
		m_id = id;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	int m_id;
	int m_serial;
	volatile uint32_t m_refCount;
};

/* A command, or any message that carries nothing but its id. */
class BeCommandMessage : public BeMessage {
public:
	BeCommandMessage(int id)
	{
		Renew(id);
	}

	SceUInt64 m_argument;	/* left unset by every sender of a plain command */
};

/*
 * A message that carries nothing but its id, one class for each id: the commands the engines
 * send their source and the messages that pause and resume the ports.
 */
template <int ID>
class BeIdMessage : public BeMessage {
public:
	BeIdMessage()
	{
		Renew(ID);
	}
};

/* Sent on through the output ports when the input reached its end. */
class BeEndOfStreamMessage : public BeMessage {
public:
	BeEndOfStreamMessage()
	{
		Renew(BE_MESSAGE_END_OF_STREAM);
		m_position = 0;
	}

	SceUInt64 m_position;
};

/* Tells the receiving port's component whether to keep sending payloads. */
class BeFeedMessage : public BeMessage {
public:
	BeFeedMessage(bool feed)
	{
		Renew(BE_MESSAGE_FEED);
		m_feed = feed;
	}

	SceUInt8 m_feed;		/* nonzero: feed */
};

/* What BE_COMMAND_SEEK carries. */
class BeSeekRequest {
public:
	BeSeekRequest()
	{
		fields = 0;
		mode = 100;
		timeMs = -1;
		offsetMs = 0;
	}

	virtual ~BeSeekRequest() {}

	SceUInt32 fields;		/* which of the next three the command carries */
	int mode;
	int timeMs;
	int offsetMs;			/* from the played time */
};

class BeSeekMessage : public BeMessage {
public:
	BeSeekMessage()
	{
		Renew(BE_COMMAND_SEEK);
	}

	BeSeekRequest m_seek;
};

/* What BE_MESSAGE_STREAM_READ asks for: at most size bytes, into buffer when it is given. */
class BeStreamReadRequest {
public:
	BeStreamReadRequest()
	{
		size = 0;
		buffer = 0;
	}

	virtual ~BeStreamReadRequest() {}

	SceUInt32 size;
	void *buffer;
};

class BeStreamReadMessage : public BeMessage {
public:
	BeStreamReadMessage()
	{
		Renew(BE_MESSAGE_STREAM_READ);
	}

	BeStreamReadRequest m_request;
};

/* What BE_MESSAGE_STREAM_READ_AT asks for: the same from a stream offset. */
class BeStreamReadAtRequest {
public:
	BeStreamReadAtRequest()
	{
		offset = 0;
		size = 0;
		buffer = 0;
	}

	virtual ~BeStreamReadAtRequest() {}

	SceInt64 offset;
	SceUInt32 size;
	void *buffer;
};

class BeStreamReadAtMessage : public BeMessage {
public:
	BeStreamReadAtMessage()
	{
		Renew(BE_MESSAGE_STREAM_READ_AT);
	}

	BeStreamReadAtRequest m_request;
};

/* What BE_MESSAGE_STREAM_WRITE carries: the size of the payload waiting in the input port. */
class BeStreamWriteRequest {
public:
	virtual ~BeStreamWriteRequest() {}

	SceUInt32 size;
};

class BeStreamWriteMessage : public BeMessage {
public:
	BeStreamWriteRequest m_request;
};

/* What BE_MESSAGE_STREAM_WRITE_AT carries: the same, and where in the stream it goes. */
class BeStreamWriteAtRequest {
public:
	virtual ~BeStreamWriteAtRequest() {}

	SceInt64 offset;
	SceUInt32 size;
};

class BeStreamWriteAtMessage : public BeMessage {
public:
	BeStreamWriteAtRequest m_request;
};

/* BeStreamSeekRequest's origins. */
#define BE_STREAM_SEEK_SET	0
#define BE_STREAM_SEEK_CUR	1
#define BE_STREAM_SEEK_END	2	/* offset counts back from the end */

/* What BE_MESSAGE_STREAM_SEEK carries: where the stream is read next. */
class BeStreamSeekRequest {
public:
	BeStreamSeekRequest()
	{
		offset = 0;
		origin = BE_STREAM_SEEK_SET;
	}

	virtual ~BeStreamSeekRequest() {}

	SceInt64 offset;
	int origin;
};

class BeStreamSeekMessage : public BeMessage {
public:
	BeStreamSeekMessage()
	{
		Renew(BE_MESSAGE_STREAM_SEEK);
	}

	BeStreamSeekRequest m_request;
};

#define BE_SEEK_HAS_MODE	0x1
#define BE_SEEK_HAS_TIME	0x2
/* offsetMs: the seek goes that far from the played time; the decoders take it like the others */
#define BE_SEEK_HAS_OTHER	0x4
/* a mark the synchroniser keeps (BE_AVSYNC_SEEK_MARK) */
#define BE_SEEK_MARK		0x8

#endif
