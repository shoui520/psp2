/*
 * SceNpMatching2: signaling's echo thread (file name ours). It waits for the network, runs the
 * STUN checks, and answers the peers' echo packets and our pings' ICMP replies on its sockets.
 */

#include <skeleton.h>
#include "signaling.h"

/* the key the STUN server signs its answers with */
static const SceUInt8 s_stunHmacKey[20] = {
	0xA0, 0x07, 0x0E, 0x61, 0xAD, 0x3F, 0xCA, 0x50,
	0x6D, 0xB5, 0xAD, 0x3D, 0x57, 0x13, 0x32, 0xCE,
	0xA7, 0x32, 0x0D, 0x9E
};

STUB_FUNC(void, npMatching2SigHandleEchoMsg, (struct NpMatching2SigGlobal *g,
	struct NpMatching2SigMsg msg))
STUB_FUNC(int, npMatching2SigRecvEchoPacket, (struct NpMatching2SigGlobal *g, int sock))

int npMatching2SigEchoThread(SceSize args, void *argp)
{
	struct NpMatching2SigGlobal *g = *(struct NpMatching2SigGlobal **)argp;
	int restart;

	(void)args;
	do {
		int reopen;
		do {
			/* each pass opens the sockets and serves them until told to stop or reopen */
			restart = 0;
			reopen = 0;

			SceNetCtlNatInfo natInfo;
			int netReady = 0;
			for (;;) {
				int netState = 0;
				if (g->echoStopFlag != 0 || SceNetCtl_E8E8DF18(&netState) < 0)
					break;
				sceClibMemset(&natInfo, 0, sizeof(natInfo));
				natInfo.size = sizeof(natInfo);
				if (sceNetCtlGetNatInfo(&natInfo) < 0)
					break;
				if (netState == 4 && natInfo.stun_status != 0) {
					netReady = 1;
					break;
				}
				sceKernelDelayThread(100000);
			}
			if (netReady == 0)
				break;

			int stunSock = sceNetSocket("SceNpMatching2SignalingStun", SCE_NET_AF_INET,
				SCE_NET_SOCK_DGRAM, 0);
			if (stunSock < 0)
				break;
			int optval = 1;
			if (sceNetSetsockopt(stunSock, SCE_NET_SOL_SOCKET, 4865, &optval,
					sizeof(optval)) < 0)
				break;

			SceNetSockaddrIn addr;
			sceClibMemset(&addr, 0, sizeof(addr));
			addr.sin_family = SCE_NET_AF_INET;
			if ((g->stunFlags & 1u) != 0)
				addr.sin_port = 0;
			else
				addr.sin_port = sceNetHtons(npMatching2SigGetPort());
			addr.sin_addr.s_addr = 0;

			SceNetSocklen_t namelen = sizeof(addr);
			if (sceNetBind(stunSock, (const SceNetSockaddr *)&addr, sizeof(addr)) < 0) {
				sceNetSocketClose(stunSock);
				break;
			}
			if (sceNetGetsockname(stunSock, (SceNetSockaddr *)&addr, &namelen) < 0) {
				sceNetSocketClose(stunSock);
				break;
			}

			g->stunSock = stunSock;
			g->localPort = addr.sin_port;
			g->natStatus = (SceUInt16)natInfo.nat_type;

			NetStunAuthOpt stunOpt;
			char stunHost[33];
			SceNpId npId;
			sceClibMemset(&stunOpt, 0, sizeof(stunOpt));
			sceClibMemset(stunHost, 0, sizeof(stunHost));
			sceClibMemset(&npId, 0, sizeof(npId));
			if (sceNpManagerGetNpId(&npId) >= 0) {
				stunHost[0] = (char)npId.opt[2];
				stunHost[1] = (char)npId.opt[3];
			} else {
				stunHost[0] = 'u';
				stunHost[1] = 's';
			}
			sceClibStrlcat(stunHost, ".", sizeof(stunHost));
			sceClibStrlcat(stunHost, g->npEnv, sizeof(stunHost));
			sceClibStrlcat(stunHost, ".", sizeof(stunHost));
			sceClibStrncat(stunHost, "stun.playstation.net", sizeof(stunHost));

			stunOpt.useXorMapped = 1;
			stunOpt.username = sceNetHtonl(1u);
			sceClibMemcpy_safe(stunOpt.hmacKey, s_stunHmacKey, sizeof(stunOpt.hmacKey));

			if (netStunCreateCtx(g->threadPriority, g->cpuAffinityMask, stunHost,
					NP_SIG_STUN_PORT, &stunOpt, npMatching2SigStunCallback,
					&g->stunMappedCtxId) < 0)
				break;

			stunOpt.upnpMode = ((g->stunFlags & 1u) != 0) ? 1u : 3u;
			if (netStunCreateCtx(g->threadPriority, g->cpuAffinityMask, stunHost,
					NP_SIG_STUN_PORT, &stunOpt, npMatching2SigStunCallback,
					&g->stunNatCtxId) < 0)
				break;

			struct NpMatching2SigMsg msg;
			SceSize sent;
			msg.type = NP_SIG_MSG_START_NAT_CHECK;
			sceKernelSendMsgPipe(g->eventPipeId, &msg, sizeof(msg), 1, &sent, NULL);

			int echoSock = sceNetSocket("SceNpMatching2SignalingEcho", SCE_NET_AF_INET, 6,
				0);
			if (echoSock < 0)
				break;
			g->echoSock = echoSock;
			if (SceNetInternal_333F9CB3(echoSock, 0x800250CFu, &g->localPort) < 0)
				break;
			if (sceNetSetsockopt(g->echoSock, SCE_NET_SOL_SOCKET, 0x100000, &optval,
					sizeof(optval)) < 0)
				break;
			optval = 1;
			if (sceNetSetsockopt(g->echoSock, SCE_NET_SOL_SOCKET, 4865, &optval,
					sizeof(optval)) < 0)
				break;
			if ((npMatching2SigGetOption() & NP_MATCHING2_SIG_OPTION_MASK) != 0)
				sceNetSetsockopt(g->echoSock, SCE_NET_SOL_SOCKET, SCE_NET_SO_BROADCAST,
					&optval, sizeof(optval));
			sceClibMemset(&addr, 0, sizeof(addr));
			addr.sin_addr.s_addr = 0;
			addr.sin_family = SCE_NET_AF_INET;
			addr.sin_port = g->localPort;
			addr.sin_vport = sceNetHtons(NP_SIG_ECHO_VPORT_PS3);
			if (sceNetBind(g->echoSock, (const SceNetSockaddr *)&addr, sizeof(addr)) < 0)
				break;

			int npSock = sceNetSocket("SceNpMatching2SignalingEchoNpport",
				SCE_NET_AF_INET, 6, 0);
			if (npSock < 0)
				break;
			g->echoNpportSock = npSock;
			optval = 1;
			if (sceNetSetsockopt(g->echoNpportSock, SCE_NET_SOL_SOCKET, 0x100000, &optval,
					sizeof(optval)) < 0)
				break;
			optval = 1;
			if (sceNetSetsockopt(g->echoNpportSock, SCE_NET_SOL_SOCKET, 4865, &optval,
					sizeof(optval)) < 0)
				break;
			if ((npMatching2SigGetOption() & NP_MATCHING2_SIG_OPTION_MASK) != 0)
				sceNetSetsockopt(g->echoNpportSock, SCE_NET_SOL_SOCKET,
					SCE_NET_SO_BROADCAST, &optval, sizeof(optval));
			sceClibMemset(&addr, 0, sizeof(addr));
			addr.sin_addr.s_addr = 0;
			addr.sin_family = SCE_NET_AF_INET;
			addr.sin_port = sceNetHtons(NP_SIG_NP_PORT);
			addr.sin_vport = sceNetHtons(NP_SIG_ECHO_VPORT_PS3);
			if (sceNetBind(g->echoNpportSock, (const SceNetSockaddr *)&addr,
					sizeof(addr)) < 0)
				break;

			int icmpSock = sceNetSocket("SceNpMatching2SignalingIcmp", SCE_NET_AF_INET,
				SCE_NET_SOCK_RAW, SCE_NET_IPPROTO_ICMP);
			if (icmpSock < 0)
				break;
			g->icmpSock = icmpSock;

			int serving = 1;
			while (serving != 0) {
				if (g->echoStopFlag != 0) {
					restart = 0;
					break;
				}
				if (g->echoRestartFlag != 0) {
					restart = 1;
					g->echoRestartFlag = 0;
					break;
				}
				if ((g->stunFlags & 2u) != 0) {
					/* the STUN checks want a fresh port: close everything, open again */
					g->stunFlags &= ~2u;
					sceNetSocketClose(g->echoSock);
					g->echoSock = -1;
					sceNetSocketClose(g->echoNpportSock);
					g->echoNpportSock = -1;
					sceNetSocketClose(g->icmpSock);
					g->icmpSock = -1;
					netStunDestroyCtx(g->stunMappedCtxId);
					g->stunMappedCtxId = 0;
					netStunDestroyCtx(g->stunNatCtxId);
					g->stunNatCtxId = 0;
					sceNetSocketClose(g->stunSock);
					g->stunSock = -1;
					g->stunFlags |= 1u;
					reopen = 1;
					break;
				}

				int eid = sceNetEpollCreate("SceNpMatching2SignalingEcho", 0);
				if (eid < 0) {
					restart = 0;
					break;
				}

				SceNetEpollEvent ev;
				sceClibMemset(&ev, 0, sizeof(ev));
				restart = 1;
				ev.events = SCE_NET_EPOLLIN;
				ev.data.fd = g->echoSock;
				if (sceNetEpollControl(eid, SCE_NET_EPOLL_CTL_ADD, ev.data.fd, &ev) < 0)
					break;
				ev.data.fd = g->echoNpportSock;
				if (sceNetEpollControl(eid, SCE_NET_EPOLL_CTL_ADD, ev.data.fd, &ev) < 0)
					break;
				ev.data.fd = g->icmpSock;
				if (sceNetEpollControl(eid, SCE_NET_EPOLL_CTL_ADD, ev.data.fd, &ev) < 0)
					break;

				int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
				NpSigConn *conn;
				for (conn = g->echoConnList; conn != NULL; conn = conn->echoNext) {
					ev.data.fd = conn->echoSock;
					if (sceNetEpollControl(eid, SCE_NET_EPOLL_CTL_ADD, ev.data.fd,
							&ev) < 0) {
						if (locked == 0)
							sceKernelUnlockLwMutex(&g->lock, 1);
						break;
					}
				}
				if (conn != NULL)
					break;
				if (locked == 0)
					sceKernelUnlockLwMutex(&g->lock, 1);

				for (int timeout = 200000; ; timeout = 0) {
					int n = sceNetEpollWait(eid, &ev, 1, timeout);
					if (n == 0) {
						sceNetEpollDestroy(eid);
						break;
					}
					if (n < 0) {
						restart = 0;
						serving = 0;
						break;
					}
					int r;
					if (ev.data.fd == g->echoSock) {
						r = npMatching2SigRecvEchoPacket(g, g->echoSock);
					} else if (ev.data.fd == g->echoNpportSock) {
						r = npMatching2SigRecvEchoPacket(g, g->echoNpportSock);
					} else if (ev.data.fd == g->icmpSock) {
						/* an ICMP echo reply to one of our pings: its round trip
						 * goes to the event queue */
						SceUInt32 buf[520];
						r = sceNetRecv(g->icmpSock, buf, 0x800, 0);
						if (r >= 0) {
							SceUInt8 ipHeader[20];
							sceClibMemcpy_safe(ipHeader, buf, sizeof(ipHeader));
							int headerWords = ipHeader[0] & 0xF;
							if (r >= headerWords * 4 + 16) {
								SceUInt16 icmpHeader[4];
								sceClibMemcpy_safe(icmpHeader, &buf[headerWords],
									sizeof(icmpHeader));
								if ((SceUInt8)icmpHeader[0] == 0) {
									SceUInt64 now =
										sceKernelGetProcessTimeWide();
									SceUInt32 id = sceNetHtons(icmpHeader[2]) |
										NP_MATCHING2_SIG_PING_ID_FLAG;
									SceUInt32 sentHigh;
									SceUInt32 sentLow;
									sceClibMemcpy_safe(&sentHigh,
										&buf[headerWords + 2], 4);
									sceClibMemcpy_safe(&sentLow,
										&buf[headerWords + 3], 4);
									SceUInt64 sentTime =
										((SceUInt64)sceNetNtohl(sentHigh)
											<< 32) |
										sceNetNtohl(sentLow);
									struct NpMatching2SigMsg reply;
									SceSize replySent;
									reply.type = NP_MATCHING2_SIG_MSG_PING_REPLY;
									reply.subject = id;
									reply.data[0] = (SceUInt32)(now - sentTime);
									r = sceKernelSendMsgPipe(g->eventPipeId,
										&reply, sizeof(reply), 1,
										&replySent, NULL);
								}
							}
						}
					} else {
						/* a connection's own echo socket: only a dead socket ends
						 * the thread */
						int lck = sceKernelLockLwMutex(&g->lock, 1, NULL);
						for (conn = g->echoConnList; conn != NULL;
								conn = conn->echoNext) {
							if (ev.data.fd == conn->echoSock &&
							    npMatching2SigRecvEchoPacket(g, conn->echoSock) ==
								    SCE_ERROR_ERRNO_EINTR) {
								if (lck == 0)
									sceKernelUnlockLwMutex(&g->lock, 1);
								break;
							}
						}
						if (conn != NULL) {
							restart = 0;
							serving = 0;
							break;
						}
						if (lck == 0)
							sceKernelUnlockLwMutex(&g->lock, 1);
						continue;
					}
					if (r == SCE_ERROR_ERRNO_EINTR) {
						restart = 0;
						serving = 0;
						break;
					}
					if (r < 0) {
						restart = 1;
						serving = 0;
						break;
					}
				}
			}
		} while (reopen != 0);

		if (g->echoSock >= 0) {
			sceNetSocketClose(g->echoSock);
			g->echoSock = -1;
		}
		if (g->echoNpportSock >= 0) {
			sceNetSocketClose(g->echoNpportSock);
			g->echoNpportSock = -1;
		}
		if (g->icmpSock >= 0) {
			sceNetSocketClose(g->icmpSock);
			g->icmpSock = -1;
		}
		if (g->stunMappedCtxId != 0) {
			netStunDestroyCtx(g->stunMappedCtxId);
			g->stunMappedCtxId = 0;
		}
		if (g->stunNatCtxId != 0) {
			netStunDestroyCtx(g->stunNatCtxId);
			g->stunNatCtxId = 0;
		}
		if (g->stunSock >= 0) {
			sceNetSocketClose(g->stunSock);
			g->stunSock = -1;
		}
		g->localPort = sceNetHtons(NP_SIG_NP_PORT);
		int ioctlSock = sceNetSocket("SceNpMatching2SignalingIoctl", SCE_NET_AF_INET, 6, 0);
		if (ioctlSock >= 0) {
			SceNetInternal_333F9CB3(ioctlSock, 0x800250CFu, &g->localPort);
			sceNetSocketClose(ioctlSock);
		}
		g->natStatus = 0;
		g->stunFlags = 0;
	} while (restart != 0);

	return 0;
}
