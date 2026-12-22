/*
 * The WebKit process's IPC with the web UI process (SceWebUIProcess): one packet format, sent
 * through a kernel message pipe each side makes under its own name. The other side is
 * vsh/app/common/src/webview/web_ipc.h. BG is Sony's name for this process's side (its log says
 * BG::WebViewCallback); the names here are ours unless noted.
 */
#ifndef SCEWEBKITPROCESS_WEB_IPC_H
#define SCEWEBKITPROCESS_WEB_IPC_H

#include <stddef.h>
#include <string.h>
#include <string>
#include <scetypes.h>
#include <kernel.h>

/* a message sent without a channel, or before its other side has opened */
#define WEB_IPC_ERROR_INVALID	((int)0x80010016)

namespace BG {

/* a packet's kind: sent, a request the receiver answers, and its answer */
enum {
	WEB_IPC_KIND_SEND = 0,
	WEB_IPC_KIND_REQUEST = 1,
	WEB_IPC_KIND_POST = 2
};

/* the size of a packet's texts and of its data */
enum {
	WEB_IPC_TEXT_SIZE = 2048,
	WEB_IPC_DATA_SIZE = 2048
};

/* the packet a message is written into: the page it is for, its type and the type's fields */
struct WebIpcPacket {
	WebIpcPacket()
		: m_kind(WEB_IPC_KIND_SEND), m_viewId(-1), m_type(0), m_reservedBeforeDataSize(0),
		  m_dataSize(0)
	{
		memset(m_text, 0, sizeof(m_text));
		memset(m_float, 0, sizeof(m_float));
		memset(m_int, 0, sizeof(m_int));
		memset(m_bool, 0, sizeof(m_bool));
		memset(m_data, 0, sizeof(m_data));
	}

	SceUInt8 m_kind;		/* WEB_IPC_KIND_*, set by the channel */
	int m_viewId;
	unsigned int m_type;		/* WEB_IPC_* (web_ipc_message.h) */
	char m_text[3][WEB_IPC_TEXT_SIZE];
	float m_float[4];
	int m_int[4];
	int m_reserved;			/* never written */
	SceUInt64 m_reservedBeforeDataSize;	/* only cleared */
	bool m_bool[2];
	int m_dataSize;
	char m_data[WEB_IPC_DATA_SIZE];
};

/* what a channel tells its owner: connected, disconnected and the packets it receives */
class WebIpcListener {
public:
	virtual ~WebIpcListener()
	{
	}

	virtual void OnConnect() = 0;
	virtual void OnDisconnect() = 0;
	/* a sent packet, and a request to answer */
	virtual void OnPacket(WebIpcPacket *packet) = 0;
	virtual void OnRequest(WebIpcPacket *packet) = 0;
};

/*
 * A channel to another process: the message pipe it receives on, made under its name and read by
 * its thread, and the other process's pipe, opened by name, that it sends on. Connect,
 * Send, startReceiver, createReceiver, ThreadProc, connected and disconnected are Sony's names,
 * from the log.
 */
class WebIpcChannel {
public:
	WebIpcChannel(const char *name, bool smallStack, WebIpcListener *listener);
	~WebIpcChannel();

	/* the other process's pipe opened, and closed */
	int Connect(const char *name);
	int Close();
	/* a packet sent; one sent whose answer replaces it; an answer */
	int Send(WebIpcPacket *packet);
	int Request(WebIpcPacket *packet);
	int Post(WebIpcPacket *packet);

	int createReceiver();
	int startReceiver();
	void ThreadProc();
	void connected();
	void disconnected();

	SceUID m_thread;
	SceUID m_sendPipe;
	SceUID m_receivePipe;
	std::string m_name;
	WebIpcListener *m_listener;
	bool m_smallStack;
	WebIpcPacket m_packet;		/* the last answer */
	SceUID m_syncEvent;		/* set when it is there */
};

}

#endif
