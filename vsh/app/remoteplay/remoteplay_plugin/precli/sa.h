/*
 * The system layer under the PREMO client: memory, threads, message queues, a packet ring,
 * sockets, audio output and the video surface.
 */
#ifndef REMOTEPLAY_PRECLI_SA_H
#define REMOTEPLAY_PRECLI_SA_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <net/socket.h>
#include <net/in.h>

#ifdef __cplusplus
extern "C" {
#endif

/* the port of a PS3's search and registration */
#define PREMO_PORT			0x244D

#define PREMO_ERROR_NO_MEMORY		((int)0x80101400)
#define PREMO_ERROR_NOT_SUPPORTED	((int)0x80101401)
#define PREMO_ERROR_INVALID		((int)0x80101402)
#define PREMO_ERROR_TIMEOUT		((int)0x80101403)
#define PREMO_ERROR_NET_TIMEOUT		((int)0x80101411)
#define PREMO_ERROR_NET_CONNECTION	((int)0x80101412)
#define PREMO_ERROR_NET_REFUSED		((int)0x80101413)
#define PREMO_ERROR_BASE64_SIZE		((int)0x80101440)
#define PREMO_ERROR_BASE64_CHAR		((int)0x80101441)
#define PREMO_ERROR_NP_SERVER		((int)0x80101480)
#define PREMO_ERROR_NP_NO_DATA		((int)0x80101481)
#define PREMO_ERROR_HTTP_STATUS		((int)0x801014C0)
#define PREMO_ERROR_HTTP_RESPONSE	((int)0x801014C1)
#define PREMO_ERROR_HTTP_CLOSED		((int)0x801014C2)
#define PREMO_ERROR_VERSION		((int)0x801014C3)
#define PREMO_ERROR_STREAM_CONNECT	((int)0x801014C4)
#define PREMO_ERROR_ABORTED		((int)0x801014C5)
#define PREMO_ERROR_NO_INTERFACE	((int)0x801014C6)
#define PREMO_ERROR_NOT_FOUND		((int)0x801014C7)
#define PREMO_ERROR_NOT_FOUND_INTERNET	((int)0x801014C8)
#define PREMO_ERROR_REGIST		((int)0x801014C9)
#define PREMO_ERROR_REGIST_FULL		((int)0x801014CA)
/* the PS3 ended the session */
#define PREMO_ERROR_TERMINATED		((int)0x801014CB)
#define PREMO_ERROR_PS3_SIGNIN		((int)0x801014E0)
#define PREMO_ERROR_PS3_IN_USE		((int)0x801014E1)
#define PREMO_ERROR_UPDATE_REQUIRED	((int)0x801014E2)
#define PREMO_ERROR_NOT_REGISTERED	((int)0x801014E3)

/* memory */
void SaMemFreeBlock(SceUID block);
void *SaMemAllocBlock(const char *name, SceSize *size, int physical, int arg, SceUID *block);
void SaMemTerm(void);
int SaMemInit(SceSize size);
void *SaMemAlloc(int64_t size);
void SaMemFree(void *ptr);

/* network */
typedef struct SaSocket {
	int id;
} SaSocket;

enum {
	SA_SOCKET_STREAM,
	SA_SOCKET_DATAGRAM,
	SA_SOCKET_ADHOC_WAKE
};

void SaNetTerm(void);
int SaNetInit(void);
int SaNetCheckCallback(void);
int SaSocketOpen(SaSocket *sock, int type);
int SaSocketClose(SaSocket *sock);
int SaSocketAbort(SaSocket *sock);
int SaSocketBind(SaSocket *sock, const SceNetSockaddrIn *addr, unsigned int size);
int SaSocketConnect(SaSocket *sock, const SceNetSockaddrIn *addr, unsigned int size);
int SaSocketSend(SaSocket *sock, const void *buf, unsigned int size, int *sent);
int SaSocketSendTo(SaSocket *sock, const void *buf, unsigned int size, int *sent,
		   const SceNetSockaddrIn *addr, unsigned int addrSize);
int SaSocketRecv(SaSocket *sock, void *buf, unsigned int size, int *received);
int SaSocketRecvFrom(SaSocket *sock, void *buf, unsigned int size, int *received,
		     SceNetSockaddrIn *addr, unsigned int *addrSize);
int SaSocketSetSendTimeout(SaSocket *sock, int seconds);
int SaSocketSetRecvTimeout(SaSocket *sock, int seconds);
int SaSocketSetRecvBufferSize(SaSocket *sock, int size);
int SaSocketSetNonBlock(SaSocket *sock, int on);
int SaSocketSetNoDelay(SaSocket *sock, int on);
int SaSocketSetBroadcast(SaSocket *sock, int on);
int SaNetGetMappedAddr(unsigned int *addr);
int SaNetGetInterfaces(int *num, unsigned int *addr, unsigned int *mask);
void SaNetGetMacAddr(uint8_t *mac);
void SaNetGetClientId(uint8_t *id);
int SaNetGetNickname(char *buf, SceSize size);
void SaNetDisconnect(void);
int SaNetConnect(int direct, const char *ssid, const char *key, const uint8_t *wakeMac);
void SaNetAbort(void);
int SaNetSetPowerSave(int on);
int SaNetIsMobile(char *mobile);

/* a PS3 the user's PlayStation Network account knows, as it uploaded its address */
#pragma pack(push, 2)
typedef struct SaRemoteAddr {
	uint8_t version[2];
	uint16_t port;
	uint32_t addr;
	uint32_t localAddr;
	uint16_t localPort;
} SaRemoteAddr;
#pragma pack(pop)

int SaNpGetRemoteAddr(SaRemoteAddr *remote);
int SaNpGetLoginId(char *loginId);

/* audio */
int SaAudioAcquire(void);
void SaAudioClose(void);
int SaAudioOpen(int channels, int bits, int samples, int rate, int *size);
void SaAudioRelease(void);
void *SaAudioGetBuffer(void);
int SaAudioOutput(void *buf);
int SaAudioWait(void);
void SaAudioSetMute(char mute);

/* threads and message queues */
typedef struct SaThread {
	SceUID id;
} SaThread;

typedef struct SaQueue {
	SceUID mutex;
	SceUID cond;
	int itemSize;
	int capacity;
	int count;
	char *buf;
	char *read;
	char *write;
} SaQueue;

int SaThreadStart(SaThread *thread, const char *name, int priority, void (*func)(void *arg),
		  void *arg);
void SaThreadExit(void);
int SaThreadJoin(SaThread *thread);
int SaThreadSleep(int msec);
void SaQueueTerm(SaQueue *queue);
int SaQueueInit(SaQueue *queue, const char *name, int itemSize, int capacity);
int SaQueuePush(SaQueue *queue, const void *item, int msec);
int SaQueuePop(SaQueue *queue, void *item, int msec);
int SaQueueGetCount(SaQueue *queue);

/* a ring of packets, each after its size and aligned for its reader */
typedef struct SaRing {
	unsigned int size;
	int count;
	char *buf;
	char *read;
	char *write;
	char *end;
	unsigned int offset;
	unsigned int mask;
} SaRing;

void SaRingTerm(SaRing *ring);
int SaRingInitAligned(SaRing *ring, unsigned int size, unsigned int offset, int align);
int SaRingInit(SaRing *ring, unsigned int size);
void *SaRingReserve(SaRing *ring, int size);
void SaRingCommit(SaRing *ring, int size);
void *SaRingPeek(SaRing *ring, int *size);
void SaRingPop(SaRing *ring);
int SaRingGetCount(SaRing *ring);

/* the pad's reports */
typedef void (*SaPadListener)(const void *data, void *arg);

void SaPadSetListener(SaPadListener listener, void *arg);

/* the video surface */
typedef struct SaWindowParam {
	int width;
	int height;
	int maxWidth;
	int maxHeight;
} SaWindowParam;

int SaWindowIsReady(void);
int SaWindowInit(const SaWindowParam *param);
void SaWindowTerm(void);
void SaWindowFlip(int smooth);
void SaWindowClear(void);
int SaWindowOpen(int width, int height);
void SaWindowClose(void);
void SaWindowSetMute(char mute);
int SaWindowLock(void **buf, int *size);
int SaWindowUnlock(void *buf);
void SaWindowCountDrawn(void);

#ifdef __cplusplus
}
#endif

#endif /* REMOTEPLAY_PRECLI_SA_H */
