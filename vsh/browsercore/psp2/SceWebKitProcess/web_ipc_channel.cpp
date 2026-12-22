/*
 * The channel to the web UI process: the message pipe the pages' packets are received on, read by
 * the channel's thread, and the web UI process's pipe they are sent on. The log carries Sony's
 * line numbers, which the #line directives keep; Sony's file name is not known.
 */

#include <stdio.h>
#include "web_ipc.h"

#define WEB_IPC_LOG()								\
	printf("[WebView][pid:%08x %s:line:%d]\n", sceKernelGetProcessId(),	\
	       __FUNCTION__, __LINE__)
#define WEB_IPC_LOG_ERROR(error)						\
	printf("\n[WebView][pid:%08x %s:line:%d] error=%08x\n",			\
	       sceKernelGetProcessId(), __FUNCTION__, __LINE__, (error))

namespace BG {

/* how long a packet waits for room in the other process's pipe, and a thread for its end */
#define WEB_IPC_SEND_TIMEOUT		2000000
#define WEB_IPC_THREAD_END_TIMEOUT	100000

/* the events the receiving thread waits for: the other process's open, then its packets */
#define WEB_IPC_WAIT_CONNECT	(SCE_KERNEL_EVENT_OPEN | SCE_KERNEL_EVENT_DELETE)
#define WEB_IPC_WAIT_RECEIVE	(SCE_KERNEL_EVENT_DATA_EXIST | SCE_KERNEL_EVENT_CLOSE | \
				 SCE_KERNEL_EVENT_ERROR | SCE_KERNEL_EVENT_DELETE)

/* a request's answer is in m_packet */
#define WEB_IPC_SYNC_EVENT_ANSWER	0x80000000U

/* the packet into the other process's pipe */
static inline int SendPacket(SceUID pipe, WebIpcPacket *packet)
{
	int ret = WEB_IPC_ERROR_INVALID;

	if (pipe > 0) {
		SceUInt32 timeout = WEB_IPC_SEND_TIMEOUT;

		ret = sceKernelSendMsgPipe(pipe, packet, sizeof(*packet),
					   SCE_KERNEL_MSG_PIPE_MODE_FULL, NULL, &timeout);
	}
	return ret;
}

int WebIpcChannel::Close()
{
	int ret = WEB_IPC_ERROR_INVALID;

	if (m_sendPipe > 0)
		ret = sceKernelCloseMsgPipe(m_sendPipe);
	m_sendPipe = -1;
	return ret;
}

WebIpcChannel::~WebIpcChannel()
{
	if (m_sendPipe > 0) {
		sceKernelCloseMsgPipe(m_sendPipe);
		m_sendPipe = -1;
	}
	if (m_thread > 0) {
		int ret;
		SceInt32 status = 0;
		SceUInt32 timeout = WEB_IPC_THREAD_END_TIMEOUT;

		for (int i = 0; i < 3; i++) {
			if (m_receivePipe > 0)
				sceKernelCancelEvent(m_receivePipe, NULL);
			ret = sceKernelWaitThreadEnd(m_thread, &status, &timeout);
			if (ret == 0)
				break;
			/* never: the loop ends before its fourth try */
			if (ret == SCE_KERNEL_ERROR_WAIT_TIMEOUT && i == 3)
				sceKernelDeleteThread(m_thread);
		}
		m_thread = -1;
	}
	if (m_receivePipe > 0)
		sceKernelDeleteMsgPipe(m_receivePipe);
	m_receivePipe = -1;
	if (m_syncEvent > 0) {
		sceKernelDeleteSimpleEvent(m_syncEvent);
		m_syncEvent = -1;
	}
}

int WebIpcChannel::Connect(const char *name)
{
	int ret = WEB_IPC_ERROR_INVALID;

#line 89
	WEB_IPC_LOG();
	if (name == NULL)
		return ret;
	if (m_sendPipe > 0)
		return 0;
	for (int i = 0; i < 5; i++) {
		ret = sceKernelOpenMsgPipe(name);
		if (ret > 0) {
			m_sendPipe = ret;
			return 0;
		}
#line 109
		WEB_IPC_LOG_ERROR(ret);
		sceKernelDelayThread(10000);
	}
	return ret;
}

int WebIpcChannel::Send(WebIpcPacket *packet)
{
	int ret = WEB_IPC_ERROR_INVALID;

	if (m_sendPipe > 0) {
		packet->m_kind = WEB_IPC_KIND_SEND;
		ret = SendPacket(m_sendPipe, packet);
	}
	if (ret != 0)
#line 148
		WEB_IPC_LOG_ERROR(ret);
	return ret;
}

int WebIpcChannel::Request(WebIpcPacket *packet)
{
	int ret = WEB_IPC_ERROR_INVALID;

	if (m_syncEvent > 0) {
		packet->m_kind = WEB_IPC_KIND_REQUEST;
		memset(&m_packet, 0, sizeof(m_packet));
		ret = SendPacket(m_sendPipe, packet);
		if (ret == 0) {
			sceKernelWaitEvent(m_syncEvent, WEB_IPC_SYNC_EVENT_ANSWER, NULL, NULL, NULL);
			*packet = m_packet;
		}
	}
	return ret;
}

int WebIpcChannel::Post(WebIpcPacket *packet)
{
	packet->m_kind = WEB_IPC_KIND_POST;
	return SendPacket(m_sendPipe, packet);
}

static SceInt32 WebIpcThread(SceSize argSize, void *pArgBlock);

int WebIpcChannel::startReceiver()
{
	WebIpcChannel *self;
	int ret;
	std::string name("SceWebIpcThread" + m_name);

	m_thread = sceKernelCreateThread(name.c_str(), WebIpcThread, 191,
					 m_smallStack ? 0x8000 : 0x10000, 0, 0, NULL);
	if (m_thread <= 0) {
#line 347
		WEB_IPC_LOG_ERROR(m_thread);
		ret = m_thread;
	} else {
		self = this;
		ret = sceKernelStartThread(m_thread, sizeof(self), &self);
	}
	return ret;
}

/* the pipe this channel receives on, under its name */
int WebIpcChannel::createReceiver()
{
	SceUID pipe = sceKernelCreateMsgPipe(m_name.c_str(), SCE_KERNEL_MSG_PIPE_TYPE_USER_MAIN,
					     SCE_KERNEL_EVENT_ATTR_AUTO_RESET | SCE_KERNEL_ATTR_OPENABLE |
					     SCE_KERNEL_MSG_PIPE_ATTR_TH_FIFO,
					     sizeof(WebIpcPacket), NULL);

	if (pipe <= 0) {
#line 408
		WEB_IPC_LOG_ERROR(pipe);
		printf("[WebView]failed to create msgpipe: %s\n", m_name.c_str());
		return pipe;
	}
	printf("[WebView]msgpipe created: %s\n", m_name.c_str());
	m_receivePipe = pipe;
	return 0;
}

inline void WebIpcChannel::connected()
{
#line 446
	WEB_IPC_LOG();
	if (m_listener != NULL)
		m_listener->OnConnect();
}

inline void WebIpcChannel::disconnected()
{
#line 455
	WEB_IPC_LOG();
	if (m_listener != NULL)
		m_listener->OnDisconnect();
}

WebIpcChannel::WebIpcChannel(const char *name, bool smallStack, WebIpcListener *listener)
	: m_thread(-1), m_sendPipe(-1), m_receivePipe(-1), m_name(name), m_smallStack(smallStack),
	  m_syncEvent(-1)
{
	SceUID event;

	if (listener != NULL)
		m_listener = listener;
	memset(&m_packet, 0, sizeof(m_packet));
	event = sceKernelCreateSimpleEvent("SceWebIpcSyncEvent", SCE_KERNEL_EVENT_ATTR_AUTO_RESET,
					   0, NULL);
	if (event > 0)
		m_syncEvent = event;
	if (createReceiver() == 0)
		startReceiver();
}

void WebIpcChannel::ThreadProc()
{
	int ret;

	if (m_receivePipe <= 0)
		return;
	do {
connect:
		SceUInt32 result;
		result = 0;

		ret = sceKernelWaitEvent(m_receivePipe, WEB_IPC_WAIT_CONNECT, &result, NULL, NULL);
		if (ret == 0 && (result & SCE_KERNEL_EVENT_OPEN) != 0) {
			connected();
		} else {
			if (ret != 0)
#line 207
				WEB_IPC_LOG_ERROR(ret);
			WEB_IPC_LOG_ERROR(result);
			return;
		}
		for (;;) {
			SceUInt64 userData = 0;

			result = 0;
			ret = sceKernelWaitEvent(m_receivePipe, WEB_IPC_WAIT_RECEIVE, &result, &userData,
						 NULL);
			if (ret == 0) {
				if (result & SCE_KERNEL_EVENT_DATA_EXIST) {
					WebIpcPacket packet;
					SceSize received = 0;

					ret = sceKernelTryReceiveMsgPipe(m_receivePipe, &packet, sizeof(packet),
									 SCE_KERNEL_MSG_PIPE_MODE_FULL, &received);
					if (ret == 0) {
						if (received == sizeof(packet)) {
							switch (packet.m_kind) {
							case WEB_IPC_KIND_SEND:
								if (m_listener != NULL)
									m_listener->OnPacket(&packet);
								break;
							case WEB_IPC_KIND_REQUEST:
								if (m_listener != NULL)
									m_listener->OnRequest(&packet);
								else
									Post(&packet);
								break;
							case WEB_IPC_KIND_POST:
								m_packet = packet;
								sceKernelSetEvent(m_syncEvent, WEB_IPC_SYNC_EVENT_ANSWER, 0);
								break;
							}
						}
					} else {
#line 274
						WEB_IPC_LOG_ERROR(ret);
					}
				}
				if (result & SCE_KERNEL_EVENT_CLOSE) {
#line 279
					WEB_IPC_LOG_ERROR(result);
					disconnected();
					break;
				}
				if (result & SCE_KERNEL_EVENT_ERROR) {
					int error = (int)userData;

#line 286
					WEB_IPC_LOG_ERROR(result);
					WEB_IPC_LOG_ERROR(error);
					if (error == SCE_KERNEL_ERROR_WAIT_CANCEL) {
						disconnected();
						break;
					}
				} else if (result & SCE_KERNEL_EVENT_DELETE) {
#line 297
					WEB_IPC_LOG_ERROR(result);
					disconnected();
					if (m_receivePipe > 0)
						sceKernelDeleteMsgPipe(m_receivePipe);
					m_receivePipe = -1;
					createReceiver();
					break;
				} else if (result & ~WEB_IPC_WAIT_RECEIVE) {
#line 305
					WEB_IPC_LOG_ERROR(result);
				}
			} else {
#line 310
				WEB_IPC_LOG_ERROR(ret);
				disconnected();
				if (ret == SCE_KERNEL_ERROR_WAIT_CANCEL)
					goto connect;
				break;
			}
			if (ret != 0)
				return;
		}
	} while (ret == 0);
}

static SceInt32 WebIpcThread(SceSize argSize, void *pArgBlock)
{
	if (pArgBlock != NULL)
		(*(WebIpcChannel **)pArgBlock)->ThreadProc();
	return sceKernelExitDeleteThread(0);
}

}
