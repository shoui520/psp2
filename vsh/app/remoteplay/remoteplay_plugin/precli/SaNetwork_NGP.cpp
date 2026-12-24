/* The PREMO client's network: the network libraries, sockets and the wireless connection. */
#include <std/string.h>
#include <apputil.h>
#include <net/net.h>
#include <libnetctl.h>
#include <libnetctl/netctl_inet_ext.h>
#include <kernel/threadmgr.h>
#include <np/np_common.h>
#include <vsh/app/shell/src/netctl/netctl_internal.h>
#include "sa.h"

#define SA_NET_HEAP_SIZE	0x4000
#define SA_NET_USEC_PER_SEC	1000000
#define SA_NET_POLL_USEC	100000

/* s_initialized */
#define SA_NET_INIT_NET		0x02
#define SA_NET_INIT_NETCTL	0x04
#define SA_NET_INIT_CALLBACK	0x08
#define SA_NET_INIT_APPUTIL	0x10

/* s_events */
#define SA_NET_EVENT_SCANNED	0x01
#define SA_NET_EVENT_LINKED	0x02
#define SA_NET_EVENT_CONNECTED	0x04
#define SA_NET_EVENT_DISCONNECTED	0x08
#define SA_NET_EVENT_ABORT	0x10
#define SA_NET_EVENT_RETRY	0x20

/* what SceNetCtl_AC326DB7's callback reports */
enum {
	NETCTL_EVENT_DISCONNECTED = 1,
	NETCTL_EVENT_DISCONNECT_FINISHED,
	NETCTL_EVENT_SCANNED = 4,
	NETCTL_EVENT_LINKED,
	NETCTL_EVENT_CONNECTED
};

#define NETCTL_ERROR_BUSY	((int)0x80412187)
#define NETCTL_ERROR_NO_ACCESS_POINT	((int)0x8041219F)

/* interfaces of SceNetInternal_235DE96C */
enum {
	NET_INTERFACE_ETHERNET = 1,
	NET_INTERFACE_WLAN = 4
};

typedef struct SaNetInterface {
	uint8_t header[32];
	uint32_t addr;
	uint8_t config[44];
	uint8_t mac[6];
	uint8_t state[234];
} SaNetInterface;

/* what SceNetCtl_F30365D6 tells about the router */
typedef struct SaNetNatInfo {
	SceSize size;
	int stunStatus;
	int natType;
	int upnpStatus;
	uint32_t localAddr;
	uint32_t mappedAddr;
	uint32_t ports[4];
} SaNetNatInfo;

typedef struct SaNetWakePacket {
	uint8_t sync[6];
	uint8_t mac[16][6];
} SaNetWakePacket;

extern "C" {
int SceNetCtl_27932A1B(void *info, void *ie, SceSize *ieSize);
int SceNetCtl_54848654(const void *config, SceUID processId);
int SceNetCtl_6A56FC3A(const char **ssid, int num, const void *option);
int SceNetCtl_C33D7374(int code, SceNetCtlInfo *info);
int SceNetCtl_F30365D6(void *info);
int SceNetInternal_235DE96C(int type, void *interface, int num);
int SceNetInternal_7493FB0C(int mode, int flags);
int SceNetInternal_DE8DD55E(int *mode, int flags);
}


static int s_events;
static uint8_t s_initialized;
static int s_scanError;
static int s_callbackId;
static char s_netHeap[SA_NET_HEAP_SIZE];
static SaSocket s_connectSocket;

static void OnNetCtlEvent(int event, void *arg);

void SaNetTerm(void)
{
	if (s_initialized & SA_NET_INIT_APPUTIL)
		sceAppUtilShutdown();
	if (s_initialized & SA_NET_INIT_CALLBACK)
		SceNetCtl_229EAA64(s_callbackId);
	if (s_initialized & SA_NET_INIT_NETCTL)
		sceNetCtlTerm();
	if (s_initialized & SA_NET_INIT_NET)
		sceNetTerm();
	s_initialized = 0;
}

static inline int InitAppUtil(void)
{
	SceAppUtilInitParam initParam;
	SceAppUtilBootParam bootParam;

	sce_paf_memset(&initParam, 0, sizeof(initParam));
	sce_paf_memset(&bootParam, 0, sizeof(bootParam));
	return sceAppUtilInit(&initParam, &bootParam);
}

int SaNetInit(void)
{
	SceNetInitParam param;

	s_initialized = 0;
	s_connectSocket.id = 0;

	param.memory = s_netHeap;
	param.size = sizeof(s_netHeap);
	param.flags = 0;
	int ret = sceNetInit(&param);
	if (ret >= 0) {
		s_initialized |= SA_NET_INIT_NET;
		ret = sceNetCtlInit();
		if (ret >= 0) {
			s_initialized |= SA_NET_INIT_NETCTL;
			ret = SceNetCtl_AC326DB7(OnNetCtlEvent, NULL, &s_callbackId);
			if (ret >= 0) {
				s_initialized |= SA_NET_INIT_CALLBACK;
				ret = InitAppUtil();
				if (ret >= 0) {
					s_initialized |= SA_NET_INIT_APPUTIL;
					return ret;
				}
			}
		}
	}
	SaNetTerm();
	return ret;
}

int SaNetCheckCallback(void)
{
	return sceNetCtlCheckCallback();
}

int SaSocketOpen(SaSocket *sock, int type)
{
	int ret = 0;

	sock->id = sceNetSocket("SceRemotePlaySaSocket", SCE_NET_AF_INET,
				type == SA_SOCKET_STREAM ? SCE_NET_SOCK_STREAM : SCE_NET_SOCK_DGRAM, 0);
	if (sock->id < 0) {
		ret = sock->id;
	} else if (type == SA_SOCKET_ADHOC_WAKE) {
		int on = 1;

		ret = sceNetSetsockopt(sock->id, SCE_NET_SOL_SOCKET, SCE_NET_SO_BROADCAST, &on,
				       sizeof(on));
		if (ret >= 0)
			ret = sceNetSetsockopt(sock->id, SCE_NET_IPPROTO_IP,
					       SCE_NET_IP_MULTICAST_TTL, &on, sizeof(on));
		if (ret >= 0)
			ret = sceNetSetsockopt(sock->id, SCE_NET_SOL_SOCKET,
					       SCE_NET_SO_ONESBCAST, &on, sizeof(on));
		if (ret >= 0)
			ret = sceNetSetsockopt(sock->id, SCE_NET_SOL_SOCKET, 0x10000, &on,
					       sizeof(on));
		if (ret >= 0) {
			SaNetInterface wlan;

			SceNetInternal_235DE96C(NET_INTERFACE_WLAN, &wlan, 1);
			unsigned int addr = sceNetHtonl(wlan.addr);
			sceNetSetsockopt(sock->id, SCE_NET_IPPROTO_IP, SCE_NET_IP_MULTICAST_IF,
					 &addr, sizeof(addr));
		}
	}
	return ret;
}

int SaSocketClose(SaSocket *sock)
{
	if (sock->id > 0)
		sceNetSocketClose(sock->id);
	sock->id = 0;
	return 0;
}

int SaSocketAbort(SaSocket *sock)
{
	if (sock->id > 0)
		sceNetSocketAbort(sock->id, SCE_NET_SOCKET_ABORT_FLAG_RCV_PRESERVATION |
						    SCE_NET_SOCKET_ABORT_FLAG_SND_PRESERVATION);
	return 0;
}

int SaSocketBind(SaSocket *sock, const SceNetSockaddrIn *addr, unsigned int size)
{
	int ret = 0;
	const SceNetSockaddr *name = (const SceNetSockaddr *)addr;

	int err = sceNetBind(sock->id, name, size);
	if (err < 0)
		ret = err;
	return ret;
}

int SaSocketConnect(SaSocket *sock, const SceNetSockaddrIn *addr, unsigned int size)
{
	const SceNetSockaddr *name = (const SceNetSockaddr *)addr;

	int ret = sceNetConnect(sock->id, name, size);
	switch (ret) {
	case SCE_NET_ERROR_EAGAIN:
		ret = PREMO_ERROR_NET_TIMEOUT;
		break;
	case SCE_NET_ERROR_ECONNREFUSED:
		ret = PREMO_ERROR_NET_REFUSED;
		break;
	case SCE_NET_ERROR_EDISABLEDIF:
		ret = SCE_NET_ERROR_EDISABLEDIF;
		break;
	}
	return ret;
}

int SaSocketSend(SaSocket *sock, const void *buf, unsigned int size, int *sent)
{
	int ret = 0;

	int num = sceNetSend(sock->id, buf, size, 0);
	if (num < 0) {
		ret = num;
		num = 0;
	}
	if (sent != NULL)
		*sent = num;
	return ret;
}

int SaSocketSendTo(SaSocket *sock, const void *buf, unsigned int size, int *sent,
		   const SceNetSockaddrIn *addr, unsigned int addrSize)
{
	int ret = 0;

	int num = sceNetSendto(sock->id, buf, size, 0, (const SceNetSockaddr *)addr, addrSize);
	if (num < 0)
		ret = num;
	else if (sent != NULL)
		*sent = num;
	return ret;
}

int SaSocketRecv(SaSocket *sock, void *buf, unsigned int size, int *received)
{
	int ret = 0;

	int num = sceNetRecv(sock->id, buf, size, 0);
	if (num < 0) {
		if (num == SCE_NET_ERROR_EAGAIN)
			num = PREMO_ERROR_NET_TIMEOUT;
		ret = num;
		num = 0;
	}
	if (received != NULL)
		*received = num;
	return ret;
}

int SaSocketRecvFrom(SaSocket *sock, void *buf, unsigned int size, int *received,
		     SceNetSockaddrIn *addr, unsigned int *addrSize)
{
	int ret = 0;

	int num = sceNetRecvfrom(sock->id, buf, size, 0, (SceNetSockaddr *)addr, addrSize);
	if (num < 0) {
		if (num == SCE_NET_ERROR_EAGAIN)
			num = PREMO_ERROR_NET_TIMEOUT;
		ret = num;
		num = 0;
	}
	if (received != NULL)
		*received = num;
	return ret;
}

int SaSocketSetSendTimeout(SaSocket *sock, int seconds)
{
	int usec = seconds * SA_NET_USEC_PER_SEC;

	return sceNetSetsockopt(sock->id, SCE_NET_SOL_SOCKET, SCE_NET_SO_SNDTIMEO, &usec,
				sizeof(usec));
}

int SaSocketSetRecvTimeout(SaSocket *sock, int seconds)
{
	int usec = seconds * SA_NET_USEC_PER_SEC;

	return sceNetSetsockopt(sock->id, SCE_NET_SOL_SOCKET, SCE_NET_SO_RCVTIMEO, &usec,
				sizeof(usec));
}

int SaSocketSetRecvBufferSize(SaSocket *sock, int size)
{
	return sceNetSetsockopt(sock->id, SCE_NET_SOL_SOCKET, SCE_NET_SO_RCVBUF, &size,
				sizeof(size));
}

int SaSocketSetNonBlock(SaSocket *sock, int on)
{
	return sceNetSetsockopt(sock->id, SCE_NET_SOL_SOCKET, SCE_NET_SO_NBIO, &on, sizeof(on));
}

int SaSocketSetNoDelay(SaSocket *sock, int on)
{
	return sceNetSetsockopt(sock->id, SCE_NET_IPPROTO_TCP, SCE_NET_TCP_NODELAY, &on,
				sizeof(on));
}

int SaSocketSetBroadcast(SaSocket *sock, int on)
{
	return sceNetSetsockopt(sock->id, SCE_NET_SOL_SOCKET, SCE_NET_SO_BROADCAST, &on,
				sizeof(on));
}

/* this system's address as the router shows it, 0 if that is not known */
int SaNetGetMappedAddr(unsigned int *addr)
{
	SaNetNatInfo info;

	info.size = sizeof(info);
	int ret = SceNetCtl_F30365D6(&info);
	if (ret == 0 && info.stunStatus == SCE_NET_CTL_NATINFO_STUN_OK)
		*addr = info.mappedAddr;
	else
		*addr = 0;
	return ret;
}

int SaNetGetInterfaces(int *num, unsigned int *addr, unsigned int *mask)
{
	int ret = 0;
	int count = 0;
	SceNetInAddr value;
	SceNetCtlInfo info;

	if (*num > 0) {
		int err = SceNetCtl_C33D7374(SCE_NET_CTL_INFO_IP_ADDRESS, &info);
		if (err < 0) {
			ret = err;
		} else {
			sceNetInetPton(SCE_NET_AF_INET, info.ip_address, &value);
			*addr = value.s_addr;
			err = SceNetCtl_C33D7374(SCE_NET_CTL_INFO_NETMASK, &info);
			if (err < 0) {
				ret = err;
			} else {
				sceNetInetPton(SCE_NET_AF_INET, info.netmask, &value);
				*mask = value.s_addr;
				count = 1;
			}
		}
	}
	*num = count;
	return ret;
}

void SaNetGetMacAddr(uint8_t *mac)
{
	SaNetInterface interface;

	if (SceNetInternal_235DE96C(NET_INTERFACE_WLAN, &interface, 1) > 0 ||
	    SceNetInternal_235DE96C(NET_INTERFACE_ETHERNET, &interface, 1) > 0)
		sce_paf_memcpy(mac, interface.mac, sizeof(interface.mac));
}

void SaNetGetClientId(uint8_t *id)
{
	SaNetInterface interface;

	sce_paf_memset(id, 1, 16);
	if (SceNetInternal_235DE96C(NET_INTERFACE_WLAN, &interface, 1) > 0 ||
	    SceNetInternal_235DE96C(NET_INTERFACE_ETHERNET, &interface, 1) > 0)
		sce_paf_memcpy(id, interface.mac, sizeof(interface.mac));
}

int SaNetGetNickname(char *buf, SceSize size)
{
	int ret = sceAppUtilSystemParamGetString(SCE_SYSTEM_PARAM_ID_USER_NAME, (SceChar8 *)buf,
						 size);
	if (ret >= 0) {
		SceSize len = sce_paf_strlen(buf);

		if (len + sizeof(" (PS Vita)") < size)
			sce_paf_strncpy(buf + len, " (PS Vita)", size - len);
	}
	return ret;
}

void SaNetDisconnect(void)
{
	int connected = 0;

	s_events = (s_events & ~SA_NET_EVENT_DISCONNECTED) | SA_NET_EVENT_ABORT;
	SceNetCtl_E8E8DF18(&connected);
	if (connected != 0 && SceNetCtl_DD96DA85() == 0) {
		int i;

		for (i = 0; i < 50 && (s_events & SA_NET_EVENT_DISCONNECTED) == 0; i++) {
			sceKernelDelayThread(SA_NET_POLL_USEC);
			sceNetCtlCheckCallback();
		}
	}
	s_events = 0;
}

/* looks for an access point, up to three times */
static inline int ScanAccessPoint(const char *ssid)
{
	int retry = 3;
	int ret;
	int i;

	do {
		s_events &= ~SA_NET_EVENT_SCANNED;
		s_scanError = 0;
		SceNetCtl_AB1462C5(NETCTL_EVENT_SCANNED);
		ret = SceNetCtl_6A56FC3A(&ssid, 1, NULL);
		if (ret != 0 && ret != NETCTL_ERROR_BUSY)
			return ret;
		for (i = 0; i < 100; i++) {
			sceKernelDelayThread(SA_NET_POLL_USEC);
			if (s_events & SA_NET_EVENT_SCANNED)
				break;
			if (s_events & SA_NET_EVENT_ABORT)
				return PREMO_ERROR_NET_CONNECTION;
		}
		if (ret == 0 && (s_events & SA_NET_EVENT_SCANNED))
			retry = 0;
		else
			retry--;
	} while (retry > 0);
	return s_scanError;
}

/* connects to the PS3's access point, waking the PS3 behind it when its address is given */
static int ConnectAccessPoint(int direct, const char *ssid, const char *key,
			      const uint8_t *wakeMac)
{
	SaSocket sock;
	SceNetSockaddrIn addr;
	uint8_t accessPoint[96];
	SaNetWakePacket packet;
	NetCtlNetConfig config;
	int ret;
	int i;
	int wakeInterval = 10;

	if (wakeMac != NULL) {
		ret = SaSocketOpen(&sock, SA_SOCKET_ADHOC_WAKE);
		if (ret != 0)
			return ret;
		addr.sin_family = SCE_NET_AF_INET;
		addr.sin_addr.s_addr = SCE_NET_INADDR_BROADCAST;
		addr.sin_port = sceNetHtons(PREMO_PORT);
		for (i = 0; i < 6; i++)
			packet.sync[i] = 0xFF;
		for (i = 0; i < 16; i++)
			sce_paf_memcpy(packet.mac[i], wakeMac, 6);
	}

	do {
		ret = ScanAccessPoint(ssid);
		if (ret != 0)
			break;

		ret = SceNetCtl_27932A1B(accessPoint, NULL, NULL);
		if (ret < 0) {
			if (ret == NETCTL_ERROR_NO_ACCESS_POINT)
				ret = PREMO_ERROR_NET_CONNECTION;
			break;
		}

		sce_paf_memset(&config, 0, sizeof(config));
		sce_paf_strncpy(config.ssid, ssid, sizeof(config.ssid));
		config.wifiSecurity = SCE_NET_CTL_WIFI_SECURITY_WPAPSK_AES;
		sce_paf_strncpy(config.securityKey, key, sizeof(config.securityKey));
		config.ipConfig = 0;

		SaNetDisconnect();

		SceUID processId = sceKernelGetProcessId();
		ret = SceNetCtl_54848654(&config, processId);
		if (ret != 0)
			break;
		for (i = 0; i < 450; i++) {
			if (s_events & SA_NET_EVENT_CONNECTED)
				break;
			if (s_events & SA_NET_EVENT_ABORT)
				break;
			if ((s_events & SA_NET_EVENT_RETRY) && ssid != NULL)
				SceNetCtl_54848654(&config, processId);
			if ((s_events & SA_NET_EVENT_LINKED) && wakeMac != NULL &&
			    wakeInterval++ >= 10) {
				sceNetSendto(sock.id, &packet, sizeof(packet), 0,
					     (const SceNetSockaddr *)&addr, sizeof(addr));
				wakeInterval = 0;
			}
			sceKernelDelayThread(SA_NET_POLL_USEC);
		}
		ret = (s_events & SA_NET_EVENT_CONNECTED) ? 0 : PREMO_ERROR_NET_CONNECTION;
	} while (0);

	if (wakeMac != NULL)
		SaSocketClose(&sock);
	return ret;
}

int SaNetConnect(int direct, const char *ssid, const char *key, const uint8_t *wakeMac)
{
	int ret;

	s_events &= ~SA_NET_EVENT_ABORT;
	if (ssid != NULL)
		return ConnectAccessPoint(direct, ssid, key, wakeMac);

	s_events &= ~SA_NET_EVENT_CONNECTED;
	ret = SaSocketOpen(&s_connectSocket, SA_SOCKET_DATAGRAM);
	if (ret == 0) {
		ret = SceNetInternal_93F2FF08(s_connectSocket.id, 0);
		if (ret == 0)
			s_events |= SA_NET_EVENT_CONNECTED;
		else
			ret = PREMO_ERROR_NET_CONNECTION;
		SaSocketClose(&s_connectSocket);
	}
	return ret;
}

void SaNetAbort(void)
{
	SaSocketAbort(&s_connectSocket);
	s_events |= SA_NET_EVENT_ABORT;
}

int SaNetSetPowerSave(int on)
{
	int mode = 0;

	SceNetInternal_DE8DD55E(&mode, 0);
	if (on == 0)
		mode |= 8;
	return SceNetInternal_7493FB0C(mode, 0);
}

int SaNetIsMobile(char *mobile)
{
	SceNetCtlInfo info;

	int ret = SceNetCtl_C33D7374(SCE_NET_CTL_INFO_DEVICE, &info);
	if (ret == 0)
		*mobile = info.device == SCE_NET_CTL_DEVICE_PHONE;
	return ret;
}

static void OnNetCtlEvent(int event, void *arg)
{
	if (event == NETCTL_EVENT_SCANNED)
		s_events |= SA_NET_EVENT_SCANNED;
	else if (event == NETCTL_EVENT_LINKED)
		s_events |= SA_NET_EVENT_LINKED;
	else if (event == NETCTL_EVENT_CONNECTED)
		s_events |= SA_NET_EVENT_CONNECTED;
	else if (event == NETCTL_EVENT_DISCONNECTED)
		s_events |= SA_NET_EVENT_DISCONNECTED;
	else if (event == NETCTL_EVENT_DISCONNECT_FINISHED)
		s_events |= SA_NET_EVENT_RETRY;
	SceNetCtl_300E8877(event, &s_scanError);
}
