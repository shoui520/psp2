#include <errno.h>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

#include <kernel/threadmgr.h>
#include <net.h>

typedef struct {
    SceNetId eid;
    SceUInt32 watchPattern;
    SceUInt32 firedPattern;
} PipeSelectCallbackData;

static int pipeSelectCallback(int notifyId, int notifyCount, int notifyArg, void *common)
{
    PipeSelectCallbackData *data = (PipeSelectCallbackData *)common;
    SceUInt32 matched;

    (void)notifyCount;
    matched = (SceUInt32)notifyArg & data->watchPattern;
    data->firedPattern = matched;
    if (matched != 0) {
        SceUInt timeout = 0;
        sceKernelWaitEvent(notifyId, (SceUInt32)notifyArg, NULL, NULL, &timeout);
        if (sceNetEpollAbort(data->eid, 0) < 0)
            (void)*sceNetErrnoLoc();
    }
    return 0;
}

int gethostbyname_r(const char *name, struct hostent *ret, char *buf,
                    size_t buflen, struct hostent **result, int *h_errnop)
{
    size_t namelen;
    SceNetInAddr addr[3];
    SceNetInAddr *bufWords = (SceNetInAddr *)buf;
    int rid;
    int err;

    *result = NULL;
    namelen = strlen(name);
    if (buflen < namelen + 13 || buflen < namelen + 1) {
        *h_errnop = ERANGE;
        return ERANGE;
    }

    bufWords[1].s_addr = 0;
    bufWords[0].s_addr = (SceUInt32)(uintptr_t)&bufWords[2];
    memcpy(&bufWords[3], name, namelen + 1);
    memset(addr, 0, sizeof(addr));

    if (sceNetInetPton(SCE_NET_AF_INET, name, addr) == 0) {
        rid = sceNetResolverCreate("SceWebKitPosixNetdb", NULL, 0);
        if (rid < 0) {
            printf("sceNetResolverCreate() failed (0x%x errno=%d)\n", -1, *sceNetErrnoLoc());
            err = rid;
        } else {
            int st = sceNetResolverStartNtoa(rid, name, addr, 0, 0, 0);
            if (st < 0) {
                printf("sceNetResolverStartNtoa() failed (0x%x errno=%d)\n", st, *sceNetErrnoLoc());
                sceNetResolverDestroy(rid);
                err = st;
            } else {
                int dst = sceNetResolverDestroy(rid);
                if (dst < 0) {
                    printf("sceNetResolverDestroy() failed (0x%x errno=%d)\n", rid, *sceNetErrnoLoc());
                    err = dst;
                } else {
                    err = 0;
                }
            }
        }
        if (err < 0) {
            int e = psp2_get_socket_errno();
            *h_errnop = e;
            return e;
        }
    }

    bufWords[2].s_addr = addr[0].s_addr;
    ret->h_aliases = NULL;
    ret->h_name = (char *)&bufWords[3];
    ret->h_addrtype = AF_INET;
    ret->h_length = 4;
    ret->h_addr_list = (char **)bufWords;
    *result = ret;
    *h_errnop = 0;
    return 0;
}

int poll(struct pollfd *fds, nfds_t nfds, int timeout)
{
    SceNetId eid;
    struct pollfd merged[1024];
    SceNetEpollEvent events[1024];
    int uniqueCount = 0;
    int i, j;
    int ret;

    if ((int)nfds > 1023)
        return -1;

    eid = sceNetEpollCreate("SceWebKitPosixPoll", 0);
    if (eid < 0)
        return -1;

    for (i = 0; i < (int)nfds; ++i) {
        for (j = 0; j < uniqueCount; ++j) {
            if (merged[j].fd == fds[i].fd) {
                merged[j].events |= fds[i].events;
                break;
            }
        }
        if (j >= uniqueCount) {
            merged[uniqueCount].fd = fds[i].fd;
            merged[uniqueCount].events = fds[i].events;
            merged[uniqueCount].revents = fds[i].revents;
            ++uniqueCount;
        }
    }

    for (i = 0; i < uniqueCount; ++i) {
        SceNetEpollEvent ev;
        memset(&ev, 0, sizeof(ev));
        ev.events = (SceUInt32)merged[i].events;
        if (sceNetEpollControl(eid, SCE_NET_EPOLL_CTL_ADD, merged[i].fd, &ev) < 0) {
            sceNetEpollDestroy(eid);
            return -1;
        }
    }

    ret = sceNetEpollWait(eid, events, uniqueCount, timeout * 1000);
    if (ret > 0) {
        for (i = 0; i < (int)nfds; ++i) {
            for (j = 0; j < uniqueCount; ++j) {
                if (fds[i].fd == merged[j].fd) {
                    fds[i].revents = (short)((unsigned int)events[j].events & (unsigned int)fds[i].events);
                    break;
                }
            }
        }
    } else if (ret < 0) {
        ret = -1;
    }

    sceNetEpollDestroy(eid);
    return ret;
}

int select(int nfds, fd_set *readfds, fd_set *writefds, fd_set *exceptfds, struct timeval *timeout)
{
    int timeoutUsec = -1;
    SceUID pipeFd = 0;
    SceNetId eid;
    int sockCount = 0;
    int fd;
    int ret = -1;

    if (nfds < 0) {
        errno = EINVAL;
        psp2_set_socket_errno(errno);
        return -1;
    }

    if (nfds > FD_SETSIZE)
        pipeFd = nfds - 1;

    eid = sceNetEpollCreate("SceWebKitPosixSelect", 0);
    if (eid < 0) {
        errno = ENOMEM;
        psp2_set_socket_errno(errno);
        return -1;
    }

    for (fd = 0; fd < nfds && fd < FD_SETSIZE; ++fd) {
        unsigned int evMask = 0;
        if (readfds && FD_ISSET(fd, readfds))
            evMask |= SCE_NET_EPOLLIN;
        if (writefds && FD_ISSET(fd, writefds))
            evMask |= SCE_NET_EPOLLOUT;
        if (evMask != 0 || (exceptfds && FD_ISSET(fd, exceptfds))) {
            SceNetEpollEvent ev;
            memset(&ev, 0, sizeof(ev));
            ev.events = evMask;
            ev.data.fd = fd;
            if (sceNetEpollControl(eid, SCE_NET_EPOLL_CTL_ADD, fd, &ev) < 0) {
                errno = psp2_get_socket_errno();
                sceNetEpollDestroy(eid);
                return -1;
            }
            ++sockCount;
        }
    }

    if (timeout != NULL)
        timeoutUsec = (int)(timeout->tv_sec * 1000000 + timeout->tv_usec);

    if (sockCount == 0) {
        if (pipeFd == 0) {
            errno = EINVAL;
            psp2_set_socket_errno(errno);
            sceNetEpollDestroy(eid);
            return -1;
        }
        {
            SceKernelWaitEvent waitList[3];
            SceKernelResultEvent resList[3];
            SceUInt32 numWaits = 0;
            SceUInt t = (SceUInt)timeoutUsec;
            SceUInt *pTimeout = (timeoutUsec > 0) ? &t : NULL;
            int nRes;
            int k;

            if (readfds && FD_ISSET(pipeFd, readfds)) {
                waitList[numWaits].eventId = pipeFd;
                waitList[numWaits].eventPattern = 0x10001;
                ++numWaits;
            }
            if (writefds && FD_ISSET(pipeFd, writefds)) {
                waitList[numWaits].eventId = pipeFd;
                waitList[numWaits].eventPattern = 0x2;
                ++numWaits;
            }
            if (exceptfds && FD_ISSET(pipeFd, exceptfds)) {
                waitList[numWaits].eventId = pipeFd;
                waitList[numWaits].eventPattern = 0x10;
                ++numWaits;
            }

            nRes = sceKernelWaitMultipleEvents(waitList, numWaits, 1, resList, pTimeout);
            if (nRes <= 0) {
                if (nRes == (int)0x80028005) {
                    ret = 0;
                } else {
                    errno = nRes;
                    psp2_set_socket_errno(errno);
                    ret = -1;
                }
                sceNetEpollDestroy(eid);
                return ret;
            }

            if (readfds) FD_ZERO(readfds);
            if (writefds) FD_ZERO(writefds);
            if (exceptfds) FD_ZERO(exceptfds);

            if (!exceptfds) {
                for (k = 0; k < nRes; ++k) {
                    if (resList[k].resultPattern & 0x10) {
                        if (readfds) FD_SET(pipeFd, readfds);
                        if (writefds) FD_SET(pipeFd, writefds);
                        errno = EINTR;
                        psp2_set_socket_errno(errno);
                        sceNetEpollDestroy(eid);
                        return -1;
                    }
                }
            }

            ret = 0;
            for (k = 0; k < nRes; ++k) {
                if (resList[k].resultPattern & 0x10001) {
                    if (readfds) FD_SET(pipeFd, readfds);
                    ++ret;
                }
                if (resList[k].resultPattern & 0x2) {
                    if (writefds) FD_SET(pipeFd, writefds);
                    ++ret;
                }
                if (resList[k].resultPattern & 0x10) {
                    if (exceptfds) FD_SET(pipeFd, exceptfds);
                    ++ret;
                }
            }
            sceNetEpollDestroy(eid);
            return ret;
        }
    }

    {
        SceNetEpollEvent events[1024];
        PipeSelectCallbackData cbData;
        SceUID cbId = 0;
        int nEv;
        int k;

        cbData.eid = eid;
        cbData.watchPattern = 0;
        cbData.firedPattern = 0;

        if (pipeFd != 0) {
            if (readfds && FD_ISSET(pipeFd, readfds))
                cbData.watchPattern |= 0x10001;
            if (writefds && FD_ISSET(pipeFd, writefds))
                cbData.watchPattern |= 0x2;
            if (exceptfds && FD_ISSET(pipeFd, exceptfds))
                cbData.watchPattern |= 0x10;

            cbId = sceKernelCreateCallback("psp2-compat-pipe-cb", 0, pipeSelectCallback, &cbData);
            if (cbId < 0) {
                errno = ENOMEM;
                psp2_set_socket_errno(errno);
                sceNetEpollDestroy(eid);
                return -1;
            }
            if (sceKernelRegisterCallbackToEvent(pipeFd, cbId) < 0) {
                sceKernelDeleteCallback(cbId);
                errno = ENOMEM;
                psp2_set_socket_errno(errno);
                sceNetEpollDestroy(eid);
                return -1;
            }
        }

        nEv = sceNetEpollWaitCB(eid, events, sockCount, timeoutUsec);
        if (cbId != 0) {
            sceKernelUnregisterCallbackFromEvent(pipeFd, cbId);
            sceKernelDeleteCallback(cbId);
        }

        if (nEv == 0) {
            sceNetEpollDestroy(eid);
            return 0;
        }

        if (nEv > 0) {
            if (readfds) FD_ZERO(readfds);
            if (writefds) FD_ZERO(writefds);
            if (exceptfds) FD_ZERO(exceptfds);

            if (!exceptfds) {
                for (k = 0; k < nEv; ++k) {
                    if (events[k].events & (SCE_NET_EPOLLERR | SCE_NET_EPOLLHUP)) {
                        int efd = events[k].data.fd;
                        if (readfds) FD_SET(efd, readfds);
                        if (writefds) FD_SET(efd, writefds);
                        errno = EINTR;
                        psp2_set_socket_errno(errno);
                        sceNetEpollDestroy(eid);
                        return -1;
                    }
                }
            }

            ret = 0;
            for (k = 0; k < nEv; ++k) {
                int efd = events[k].data.fd;
                if (events[k].events & SCE_NET_EPOLLIN) {
                    if (readfds) FD_SET(efd, readfds);
                    ++ret;
                }
                if (events[k].events & SCE_NET_EPOLLOUT) {
                    if (writefds) FD_SET(efd, writefds);
                    ++ret;
                }
                if (events[k].events & (SCE_NET_EPOLLERR | SCE_NET_EPOLLHUP)) {
                    if (exceptfds) FD_SET(efd, exceptfds);
                    ++ret;
                }
            }
            sceNetEpollDestroy(eid);
            return ret;
        }

        if (*sceNetErrnoLoc() == SCE_NET_EINTR && pipeFd != 0) {
            if (readfds) FD_ZERO(readfds);
            if (writefds) FD_ZERO(writefds);
            if (exceptfds) FD_ZERO(exceptfds);

            if (!exceptfds && (cbData.firedPattern & 0x10)) {
                if (readfds) FD_SET(pipeFd, readfds);
                if (writefds) FD_SET(pipeFd, writefds);
                sceNetEpollDestroy(eid);
                return -1;
            }

            ret = 0;
            if (cbData.firedPattern & 0x10001) {
                if (readfds) FD_SET(pipeFd, readfds);
                ++ret;
            }
            if (cbData.firedPattern & 0x2) {
                if (writefds) FD_SET(pipeFd, writefds);
                ++ret;
            }
            if (cbData.firedPattern & 0x10) {
                if (exceptfds) FD_SET(pipeFd, exceptfds);
                ++ret;
            }
            if (ret > 0) {
                sceNetEpollDestroy(eid);
                return ret;
            }
        }

        errno = psp2_get_socket_errno();
        sceNetEpollDestroy(eid);
        return -1;
    }
}

int socket(int domain, int type, int protocol)
{
    int sceType;
    int sceProto = 0;
    int s;

    if (domain != AF_INET)
        return -1;

    switch (type) {
    case SOCK_STREAM:
        sceType = SCE_NET_SOCK_STREAM;
        break;
    case SOCK_DGRAM:
        sceType = SCE_NET_SOCK_DGRAM;
        break;
    case SOCK_RAW:
        sceType = SCE_NET_SOCK_RAW;
        break;
    default:
        return -1;
    }

    if (type == SOCK_RAW && protocol == 3)
        sceProto = 3;

    s = sceNetSocket("SceWebKitPosixSocket", SCE_NET_AF_INET, sceType, sceProto);
    return s < 0 ? -1 : s;
}

int closesocket(int s)
{
    return sceNetSocketClose(s) < 0 ? -1 : 0;
}

int setsockopt(int s, int level, int optname, const void *optval, socklen_t optlen)
{
    return sceNetSetsockopt(s, level, optname, optval, optlen) < 0 ? -1 : 0;
}

int getsockopt(int s, int level, int optname, void *optval, socklen_t *optlen)
{
    return sceNetGetsockopt(s, level, optname, optval, optlen) < 0 ? -1 : 0;
}

int getsockname(int s, struct sockaddr *name, socklen_t *namelen)
{
    SceNetSockaddr *sa = (SceNetSockaddr *)name;
    return sceNetGetsockname(s, sa, namelen) < 0 ? -1 : 0;
}

int connect(int s, const struct sockaddr *name, socklen_t namelen)
{
    const SceNetSockaddr *sa = (const SceNetSockaddr *)name;
    return sceNetConnect(s, sa, namelen) < 0 ? -1 : 0;
}

int shutdown(int s, int how)
{
    return sceNetShutdown(s, how) < 0 ? -1 : 0;
}

int accept(int s, struct sockaddr *addr, socklen_t *addrlen)
{
    SceNetSockaddr *sa = (SceNetSockaddr *)addr;
    int ret = sceNetAccept(s, sa, addrlen);
    return ret < 0 ? -1 : ret;
}

int bind(int s, const struct sockaddr *addr, socklen_t addrlen)
{
    const SceNetSockaddr *sa = (const SceNetSockaddr *)addr;
    return sceNetBind(s, sa, addrlen) < 0 ? -1 : 0;
}

int listen(int s, int backlog)
{
    return sceNetListen(s, backlog) < 0 ? -1 : 0;
}

ssize_t recv(int s, void *buf, size_t len, int flags)
{
    int ret = sceNetRecv(s, buf, (unsigned int)len, flags);
    return ret < 0 ? -1 : ret;
}

ssize_t recvfrom(int s, void *buf, size_t len, int flags, struct sockaddr *from, socklen_t *fromlen)
{
    int ret = sceNetRecvfrom(s, buf, (unsigned int)len, flags, (SceNetSockaddr *)from, fromlen);
    return ret < 0 ? -1 : ret;
}

ssize_t send(int s, const void *buf, size_t len, int flags)
{
    int ret = sceNetSend(s, buf, (unsigned int)len, flags);
    return ret < 0 ? -1 : ret;
}

ssize_t sendto(int s, const void *buf, size_t len, int flags, const struct sockaddr *to, socklen_t tolen)
{
    int ret = sceNetSendto(s, buf, (unsigned int)len, flags, (const SceNetSockaddr *)to, tolen);
    return ret < 0 ? -1 : ret;
}

int psp2_get_socket_errno(void)
{
    switch (*sceNetErrnoLoc()) {
    case 1:  return 1;
    case 2:  return 2;
    case 3:  return 3;
    case 4:  return 4;
    case 5:  return 5;
    case 6:  return 6;
    case 7:  return 7;
    case 8:  return 8;
    case 9:  return 9;
    case 10: return 10;
    case 11: return 45;
    case 12: return 12;
    case 13: return 13;
    case 14: return 14;
    case 15: return 2001;
    case 16: return 16;
    case 17: return 17;
    case 18: return 18;
    case 19: return 19;
    case 20: return 20;
    case 21: return 21;
    case 22: return 22;
    case 23: return 23;
    case 24: return 24;
    case 25: return 25;
    case 27: return 27;
    case 28: return 28;
    case 29: return 29;
    case 30: return 30;
    case 31: return 31;
    case 32: return 32;
    case 33: return 33;
    case 34: return 34;
    case 35: return 11;
    case 36: return 119;
    case 37: return 1006;
    case 38: return 1057;
    case 39: return 1016;
    case 40: return 122;
    case 44: return 2004;
    case 45: return 1061;
    case 46: return 2005;
    case 47: return 1004;
    case 48: return 1002;
    case 49: return 1003;
    case 50: return 1035;
    case 51: return 1037;
    case 52: return 1036;
    case 53: return 1012;
    case 54: return 1014;
    case 55: return 1039;
    case 56: return 1028;
    case 57: return 1053;
    case 58: return 2006;
    case 60: return 116;
    case 61: return 1013;
    case 62: return 1030;
    case 64: return 2007;
    case 65: return 1021;
    case 66: return 90;
    case 68: return 2003;
    case 69: return 2009;
    case 70: return 2008;
    case 71: return 2002;
    case 77: return 46;
    case 78: return 88;
    case 83: return 1047;
    case 85: return 138;
    case 86: return 134;
    case 87: return 140;
    case 88: return 77;
    case 90: return 1050;
    case 92: return 1074;
    default: return *sceNetErrnoLoc();
    }
}

void psp2_set_socket_errno(int err)
{
    int netErr = err;

    switch (err) {
    case 1:    netErr = 1;  break;
    case 2:    netErr = 2;  break;
    case 3:    netErr = 3;  break;
    case 4:    netErr = 4;  break;
    case 5:    netErr = 5;  break;
    case 6:    netErr = 6;  break;
    case 7:    netErr = 7;  break;
    case 8:    netErr = 8;  break;
    case 9:    netErr = 9;  break;
    case 10:   netErr = 10; break;
    case 11:   netErr = 35; break;
    case 12:   netErr = 12; break;
    case 13:   netErr = 13; break;
    case 14:   netErr = 14; break;
    case 16:   netErr = 16; break;
    case 17:   netErr = 17; break;
    case 18:   netErr = 18; break;
    case 19:   netErr = 19; break;
    case 20:   netErr = 20; break;
    case 21:   netErr = 21; break;
    case 22:   netErr = 22; break;
    case 23:   netErr = 23; break;
    case 24:   netErr = 24; break;
    case 25:   netErr = 25; break;
    case 27:   netErr = 27; break;
    case 28:   netErr = 28; break;
    case 29:   netErr = 29; break;
    case 30:   netErr = 30; break;
    case 31:   netErr = 31; break;
    case 32:   netErr = 32; break;
    case 33:   netErr = 33; break;
    case 34:   netErr = 34; break;
    case 45:   netErr = 11; break;
    case 46:   netErr = 77; break;
    case 77:   netErr = 88; break;
    case 116:  netErr = 60; break;
    case 119:  netErr = 36; break;
    case 122:  netErr = 40; break;
    case 134:  netErr = 86; break;
    case 138:  netErr = 85; break;
    case 140:  netErr = 87; break;
    case 1002: netErr = 48; break;
    case 1003: netErr = 49; break;
    case 1004: netErr = 47; break;
    case 1006: netErr = 37; break;
    case 1012: netErr = 53; break;
    case 1013: netErr = 61; break;
    case 1014: netErr = 54; break;
    case 1016: netErr = 39; break;
    case 1021: netErr = 65; break;
    case 1028: netErr = 56; break;
    case 1030: netErr = 62; break;
    case 1035: netErr = 50; break;
    case 1036: netErr = 52; break;
    case 1037: netErr = 51; break;
    case 1039: netErr = 55; break;
    case 1047: netErr = 83; break;
    case 1050: netErr = 90; break;
    case 1053: netErr = 57; break;
    case 1057: netErr = 38; break;
    case 1061: netErr = 45; break;
    case 1074: netErr = 92; break;
    case 2001: netErr = 15; break;
    case 2002: netErr = 71; break;
    case 2003: netErr = 68; break;
    case 2004: netErr = 44; break;
    case 2005: netErr = 46; break;
    case 2006: netErr = 58; break;
    case 2007: netErr = 64; break;
    default:   netErr = err; break;
    }

    *sceNetErrnoLoc() = netErr;
}
