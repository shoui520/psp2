/*
 * NGP/kermit/src/lib/net/libnet.c
 *
 * Self-contained SceNet static library helpers (sceNetPrxStart/Stop,
 * sceNetHtonl, sceNetInetNtop, sceNetEventCallbackCreate/Destroy/Wait,
 * and SceNetPsForSyscalls control/socket dispatch) mirroring
 * factTest_3.50_sdk400_base.elf (0x810ae500..0x810b6d00).
 */

#include "libpd.h"

#define NET_ERR_NOT_INIT      ((int)0x804101C8u)
#define NET_ERR_EINVAL        ((int)0x80410116u)
#define NET_ERR_EBUSY         ((int)0x80410110u)
#define NET_ERR_ENOMEM        ((int)0x804101C9u)

#define NET_CTL_GET_EVENTS    0x10000002
#define NET_CTL_REG_CB        0x20000003
#define NET_CTL_ACK_EVENTS    0x20000005
#define NET_CTL_UNREG_CB      0x20000007

#define NET_MAX_EVENT_CBS     16

typedef struct NetEventCbSlot {
	int                 inUse;
	SceUID              cbUid;
	SceUID              threadId;
	int                 ifId;
	int                 ctlIfIndex;
	SceNetEventCallback func;
	void               *arg;
	int                 dispatching;
	int                 eventType;
} NetEventCbSlot;

typedef struct NetEventCtlMsg {
	SceUID    cbUid;
	SceInt32  flags;
	SceUInt32 reserved[2];
	SceUInt64 events;
	SceInt32  eventType;
	SceInt32  pad;
} NetEventCtlMsg;

static int            s_netPrxStarted = 0;
static NetEventCbSlot s_eventCbs[NET_MAX_EVENT_CBS];

int sceNetControlInternal(int ifIndex, int code, void *ptr, int len)
{
	int ret;

	if (!s_netPrxStarted)
		return NET_ERR_NOT_INIT;

	ret = sceNetSyscallControl(ifIndex, code, ptr, len);
	if (ret < 0) {
		int err = -ret;
		if ((((SceUInt32)err >> 16) & 0xFFFu) != 0u)
			return ret;
		return (int)((SceUInt32)err | 0x80410100u);
	}
	return ret;
}


int sceNetPrxStart(void)
{
	if (s_netPrxStarted)
		return 0;
	memset(s_eventCbs, 0, sizeof(s_eventCbs));
	s_netPrxStarted = 1;
	return 0;
}

int sceNetPrxStop(void)
{
	if (!s_netPrxStarted)
		return 0;
	s_netPrxStarted = 0;
	return 0;
}

SceUInt32 sceNetHtonl(SceUInt32 hostlong)
{
	return ((hostlong & 0x000000FFu) << 24) |
	       ((hostlong & 0x0000FF00u) << 8)  |
	       ((hostlong & 0x00FF0000u) >> 8)  |
	       ((hostlong & 0xFF000000u) >> 24);
}

const char *sceNetInetNtop(int af, const void *src, char *dst, SceSize size)
{
	if (src == SCE_NULL || dst == SCE_NULL || size == 0u)
		return SCE_NULL;

	if (af == 2) { /* AF_INET */
		const SceUInt8 *b = (const SceUInt8 *)src;
		char tmp[16];
		int n = snprintf(tmp, sizeof(tmp), "%u.%u.%u.%u", b[0], b[1], b[2], b[3]);
		if (n < 0 || (SceSize)n >= size)
			return SCE_NULL;
		memcpy(dst, tmp, (SceSize)n + 1u);
		return dst;
	}
	return SCE_NULL;
}

static int net_event_kernel_cb(int notifyId, int notifyCount, int notifyArg, void *common)
{
	NetEventCbSlot *slot = (NetEventCbSlot *)common;
	NetEventCtlMsg msg;

	(void)notifyId;
	(void)notifyCount;
	(void)notifyArg;

	if (slot == SCE_NULL || !slot->dispatching)
		return (int)0x80410159u;

	memset(&msg, 0, sizeof(msg));
	msg.cbUid = slot->cbUid;
	msg.flags = 0;
	sceNetControlInternal(slot->ctlIfIndex, NET_CTL_GET_EVENTS, &msg, sizeof(msg));
	if (msg.events == 0ull)
		return (int)0x80410159u;

	slot->eventType = msg.eventType;
	if (slot->func != SCE_NULL)
		slot->func(slot->ifId, msg.eventType, msg.events, slot->arg);

	memset(&msg, 0, sizeof(msg));
	msg.cbUid = slot->cbUid;
	msg.events = 0;
	return sceNetControlInternal(slot->ctlIfIndex, NET_CTL_ACK_EVENTS, &msg, sizeof(msg));
}

int sceNetEventCallbackCreate(int id, SceNetEventCallback cb, void *arg, int flags)
{
	SceUID tid;
	NetEventCbSlot *slot = SCE_NULL;
	NetEventCtlMsg regMsg;
	char cbName[32];
	int i, ret;

	if (!s_netPrxStarted)
		s_netPrxStarted = 1;
	if (flags != 0 || cb == SCE_NULL)
		return NET_ERR_EINVAL;

	tid = sceKernelGetThreadId();
	for (i = 0; i < NET_MAX_EVENT_CBS; i++) {
		if (s_eventCbs[i].inUse && s_eventCbs[i].ifId == id && s_eventCbs[i].threadId == tid)
			return NET_ERR_EBUSY;
		if (!s_eventCbs[i].inUse && slot == SCE_NULL)
			slot = &s_eventCbs[i];
	}
	if (slot == SCE_NULL)
		return NET_ERR_ENOMEM;

	snprintf(cbName, sizeof(cbName), "SceNetEventCallback%08x", (unsigned int)tid);
	ret = sceKernelCreateCallback(cbName, 0, net_event_kernel_cb, slot);
	if (ret < 0)
		return ret;

	slot->inUse = 1;
	slot->cbUid = ret;
	slot->threadId = tid;
	slot->ifId = id;
	slot->ctlIfIndex = id;
	slot->func = cb;
	slot->arg = arg;
	slot->dispatching = 0;
	slot->eventType = 0;

	memset(&regMsg, 0, sizeof(regMsg));
	regMsg.cbUid = slot->cbUid;
	regMsg.flags = 0;
	ret = sceNetControlInternal(id, NET_CTL_REG_CB, &regMsg, 8);
	if (ret < 0) {
		sceKernelDeleteCallback(slot->cbUid);
		slot->inUse = 0;
		return ret;
	}
	return 0;
}

int sceNetEventCallbackDestroy(int id, int flags)
{
	SceUID tid;
	int i;

	if (flags != 0)
		return NET_ERR_EINVAL;

	tid = sceKernelGetThreadId();
	for (i = 0; i < NET_MAX_EVENT_CBS; i++) {
		if (s_eventCbs[i].inUse && s_eventCbs[i].ifId == id && s_eventCbs[i].threadId == tid) {
			NetEventCtlMsg msg;
			int ret;
			memset(&msg, 0, sizeof(msg));
			msg.cbUid = s_eventCbs[i].cbUid;
			ret = sceNetControlInternal(s_eventCbs[i].ctlIfIndex, NET_CTL_UNREG_CB, &msg, 8);
			sceKernelDeleteCallback(s_eventCbs[i].cbUid);
			s_eventCbs[i].inUse = 0;
			return (ret < 0) ? ret : 0;
		}
	}
	return NET_ERR_EINVAL;
}

int sceNetEventCallbackWait(SceUInt32 timeoutUs, int a1, int a2)
{
	SceUID tid;
	int i, found = 0, handled = 0, ret = 0;

	(void)a1;
	if (a2 != 0)
		return NET_ERR_EINVAL;

	tid = sceKernelGetThreadId();
	for (i = 0; i < NET_MAX_EVENT_CBS; i++) {
		if (s_eventCbs[i].inUse && s_eventCbs[i].threadId == tid) {
			found = 1;
			s_eventCbs[i].dispatching = 1;
			ret = net_event_kernel_cb(0, 0, 0, &s_eventCbs[i]);
			s_eventCbs[i].dispatching = 0;
			if (ret >= 0)
				handled = 1;
		}
	}

	if (found && !handled && timeoutUs != 0u) {
		for (i = 0; i < NET_MAX_EVENT_CBS; i++) {
			if (s_eventCbs[i].inUse && s_eventCbs[i].threadId == tid)
				s_eventCbs[i].dispatching = 1;
		}
		ret = sceKernelDelayThreadCB(timeoutUs);
		for (i = 0; i < NET_MAX_EVENT_CBS; i++) {
			if (s_eventCbs[i].inUse && s_eventCbs[i].threadId == tid)
				s_eventCbs[i].dispatching = 0;
		}
	}
	return ret;
}

/* Complete SceNet usermode wrappers over SceNetPsForSyscalls */
static int net_map_syscall_ret(int ret)
{
	if (ret < 0) {
		int err = -ret;
		if ((((SceUInt32)err >> 16) & 0xFFFu) != 0u)
			return ret;
		return (int)((SceUInt32)err | 0x80410100u);
	}
	return ret;
}

int sceNetSocket(const char *name, int domain, int type, int protocol)
{
	return net_map_syscall_ret(sceNetSyscallSocket(name, domain, type, protocol));
}

int sceNetSocketClose(int s)
{
	return net_map_syscall_ret(sceNetSyscallClose(s));
}

int sceNetBind(int s, const void *addr, SceUInt32 addrlen)
{
	return net_map_syscall_ret(sceNetSyscallBind(s, addr, addrlen));
}

int sceNetConnect(int s, const void *addr, SceUInt32 addrlen)
{
	return net_map_syscall_ret(sceNetSyscallConnect(s, addr, addrlen));
}

int sceNetListen(int s, int backlog)
{
	return net_map_syscall_ret(sceNetSyscallListen(s, backlog));
}

int sceNetAccept(int s, void *addr, SceUInt32 *addrlen)
{
	return net_map_syscall_ret(sceNetSyscallAccept(s, addr, addrlen));
}

int sceNetSendto(int s, const void *msg, SceUInt32 len, int flags, const void *to, SceUInt32 tolen)
{
	return net_map_syscall_ret(sceNetSyscallSendto(s, msg, len, flags, to, tolen));
}

int sceNetRecvfrom(int s, void *buf, SceUInt32 len, int flags, void *from, SceUInt32 *fromlen)
{
	return net_map_syscall_ret(sceNetSyscallRecvfrom(s, buf, len, flags, from, fromlen));
}

int sceNetSendmsg(int s, const void *msg, int flags)
{
	return net_map_syscall_ret(sceNetSyscallSendmsg(s, msg, flags));
}

int sceNetRecvmsg(int s, void *msg, int flags)
{
	return net_map_syscall_ret(sceNetSyscallRecvmsg(s, msg, flags));
}

int sceNetShutdown(int s, int how)
{
	return net_map_syscall_ret(sceNetSyscallShutdown(s, how));
}

int sceNetSetsockopt(int s, int level, int optname, const void *optval, SceUInt32 optlen)
{
	return net_map_syscall_ret(sceNetSyscallSetsockopt(s, level, optname, optval, optlen));
}

int sceNetGetsockopt(int s, int level, int optname, void *optval, SceUInt32 *optlen)
{
	return net_map_syscall_ret(sceNetSyscallGetsockopt(s, level, optname, optval, optlen));
}

int sceNetGetsockname(int s, void *name, SceUInt32 *namelen)
{
	return net_map_syscall_ret(sceNetSyscallGetsockname(s, name, namelen));
}

int sceNetGetpeername(int s, void *name, SceUInt32 *namelen)
{
	return net_map_syscall_ret(sceNetSyscallGetpeername(s, name, namelen));
}

int sceNetSocketAbort(int s, int flags)
{
	return net_map_syscall_ret(sceNetSyscallSocketAbort(s, flags));
}

int sceNetEpollCreate(const char *name, int flags)
{
	return net_map_syscall_ret(sceNetSyscallEpollCreate(name, flags));
}

int sceNetEpollControl(int eid, int op, int id, void *ev)
{
	return net_map_syscall_ret(sceNetSyscallEpollCtl(eid, op, id, ev));
}

int sceNetEpollWait(int eid, void *evs, int maxevents, int timeout)
{
	return net_map_syscall_ret(sceNetSyscallEpollWait(eid, evs, maxevents, timeout));
}

int sceNetEpollDestroy(int eid)
{
	return net_map_syscall_ret(sceNetSyscallEpollClose(eid));
}

int sceNetEpollAbort(int eid, int flags)
{
	return net_map_syscall_ret(sceNetSyscallEpollAbort(eid, flags));
}

int sceNetGetIfList(void *list, int n)
{
	return net_map_syscall_ret(sceNetSyscallGetIfList(list, n));
}

int sceNetShowIfconfig(int ifIdx, void *outInfo, int n)
{
	SceNetIfInfo list[10];
	int ret;

	if (!s_netPrxStarted)
		return NET_ERR_NOT_INIT;
	if (ifIdx < 0)
		return NET_ERR_EINVAL;
	if (outInfo == SCE_NULL || n != 1)
		return NET_ERR_EINVAL;

	memset(list, 0, sizeof(list));
	ret = net_map_syscall_ret(sceNetSyscallGetIfList(list, 10));
	if (ret < 0)
		return ret;
	if (ifIdx >= ret || ifIdx >= 10)
		return NET_ERR_EINVAL;

	memcpy(outInfo, &list[ifIdx], sizeof(SceNetIfInfo));
	return 1;
}

int sceNetGetSockInfo(int s, void *info, int n, int flags)
{
	return net_map_syscall_ret(sceNetSyscallGetSockinfo(s, info, n, flags));
}

int sceNetIoctl(int s, SceUInt32 com, void *data)
{
	return net_map_syscall_ret(sceNetSyscallIoctl(s, com, data));
}

int sceNetSysctl(int *name, SceUInt32 namelen, void *oldp, SceUInt32 *oldlenp,
                 const void *newp, SceUInt32 newlen)
{
	return net_map_syscall_ret(sceNetSyscallSysctl(name, namelen, oldp, oldlenp, newp, newlen));
}

int sceNetDescriptorCreate(const char *name, int flags)
{
	return net_map_syscall_ret(sceNetSyscallDescriptorCreate(name, flags));
}

int sceNetDescriptorCtl(int id, int op, void *arg)
{
	return net_map_syscall_ret(sceNetSyscallDescriptorCtl(id, op, arg));
}

int sceNetDescriptorClose(int id)
{
	return net_map_syscall_ret(sceNetSyscallDescriptorClose(id));
}

int sceNetIcmConnect(int s, const void *addr, SceUInt32 addrlen)
{
	return net_map_syscall_ret(sceNetSyscallIcmConnect(s, addr, addrlen));
}

int sceNetDumpCreate(const char *name, int len, int flags)
{
	return net_map_syscall_ret(sceNetSyscallDumpCreate(name, len, flags));
}

int sceNetDumpRead(int id, void *buf, int len, void *pflags)
{
	return net_map_syscall_ret(sceNetSyscallDumpRead(id, buf, len, pflags));
}

int sceNetDumpDestroy(int id)
{
	return net_map_syscall_ret(sceNetSyscallDumpClose(id));
}

int sceNetDumpAbort(int id, int flags)
{
	return net_map_syscall_ret(sceNetSyscallDumpAbort(id, flags));
}
