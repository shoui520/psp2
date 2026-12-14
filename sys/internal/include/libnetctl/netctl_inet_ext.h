/*
 * libnetctl/netctl_inet_ext.h: SceNetCtl's unnamed inet exports as the
 * telephony plugins call them (vitasdk: none). The comments name the request
 * each one sends to the shell's NetCtl service.
 */
#ifndef LIBNETCTL_NETCTL_INET_EXT_H
#define LIBNETCTL_NETCTL_INET_EXT_H

#include <scetypes.h>
#include <libnetctl.h>

#ifdef __cplusplus
extern "C" {
#endif

struct NetCtlNetConfig;

/* registers an inet callback in the second callback table */
int SceNetCtl_AC326DB7(SceNetCtlCallback func, void *arg, int *cid);
/* unregisters a callback SceNetCtl_AC326DB7 registered */
int SceNetCtl_229EAA64(int cid);
/* posts the shell event that matches an inet notification type */
int SceNetCtl_AB1462C5(int type);
/* inet status (request 0x2000E) */
int SceNetCtl_E8E8DF18(int *value);
/* adhoc status (request 0x20022) */
int SceNetCtl_0CC36330(int *value);
/* connects with a network configuration (request 0x20008) */
int SceNetCtl_17FB44C4(const struct NetCtlNetConfig *config);
/* disconnects (request 0x2000A) */
int SceNetCtl_DD96DA85(void);
/* the error an inet event ended with (request 0x20003) */
int SceNetCtl_300E8877(int eventType, int *errorCode);
/* whether the WLAN is switched on (the service's handler 0x48) */
int SceNetCtl_C15740E9(int *enabled);

#ifdef __cplusplus
}
#endif

#endif /* LIBNETCTL_NETCTL_INET_EXT_H */
