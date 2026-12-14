/*
 * The network driver interface of SceNetPs (os0:kd/net_ps.skprx), as its
 * Ethernet drivers fill it in (os0:kd/bootimage/usb_ether_smsc,
 * usb_ether_rtl) and register it with SceNetPsForDriver_1ABF937D. The
 * interface name the drivers pass is "SceNetDrvEther". Type and field names
 * are reviewed descriptive names where Sony's names are unavailable.
 */

#pragma once

#include <scetypes.h>
#include <net/ether.h>
#include <stddef.h>

/* SceNetPs driver interface errors (0x8041xxxx; no SDK header names them) */
#define SCE_NET_ERROR_BASE			0x80410100U
#define SCE_NET_DRV_ERROR_FAILED		(-2143191039)	/* 0x80418001 */
#define SCE_NET_DRV_ERROR_TX_BUSY		(-2143191038)	/* 0x80418002 */
#define SCE_NET_DRV_ERROR_IO_TIMEOUT		(-2143191036)	/* 0x80418004 */
#define SCE_NET_DRV_ERROR_INVALID_PARAM		(-2143191035)	/* 0x80418005 */
#define SCE_NET_DRV_ERROR_NOT_SUPPORTED		(-2143191034)	/* 0x80418006 */
#define SCE_NET_DRV_ERROR_NOT_AVAILABLE		(-2143191033)	/* 0x80418007 */
#define SCE_NET_DRV_ERROR_INVALID_STATE		(-2143191032)	/* 0x80418008 */

#define SCE_NET_PS_ERROR_INVALID_PARAM		(-2143190783)	/* 0x80418101 */
#define SCE_NET_PS_ERROR_ATTACH_FAILED		(-2143190782)	/* 0x80418102 */
#define SCE_NET_PS_ERROR_SOCKET_FAILED		(-2143190779)	/* 0x80418105 */
#define SCE_NET_PS_ERROR_NOT_READY		(-2143190778)	/* 0x80418106 */
#define SCE_NET_PS_ERROR_NO_GATEWAY		(-2143190777)	/* 0x80418107 */
#define SCE_NET_PS_ERROR_GATEWAY_MISMATCH	(-2143190776)	/* 0x80418108 */
#define SCE_NET_PS_ERROR_NO_DEBUG_CLIENT	(-2143190775)	/* 0x80418109 */
#define SCE_NET_PS_ERROR_DEBUG_CLIENT_MISMATCH	(-2143190774)	/* 0x8041810a */
#define SCE_NET_PS_ERROR_UNKNOWN_DEBUG_COMMAND	(-2143190773)	/* 0x8041810b */
#define SCE_NET_DRV_ERROR_INVALID_SIZE		(-2143190772)	/* 0x8041810c */
#define SCE_NET_PS_ERROR_INVALID_INTERFACE	(-2143190771)	/* 0x8041810d */
#define SCE_NET_PS_ERROR_INTERFACE_NOT_FOUND	(-2143190770)	/* 0x8041810e */
#define SCE_NET_PS_ERROR_TIMEOUT		(-2143190769)	/* 0x8041810f */
#define SCE_NET_PS_ERROR_NOT_OPEN		(-2143190768)	/* 0x80418110 */

/* SceWlanBt / Robin WLAN errors (0x804116xx) */
#define SCE_WLAN_ERROR_NO_CHANNEL		(-2143218175)	/* 0x80411601 */
#define SCE_WLAN_ERROR_ASSOC_REJECTED		(-2143218174)	/* 0x80411602 */
#define SCE_WLAN_ERROR_ASSOC_AUTH_TIMEOUT	(-2143218173)	/* 0x80411603 */
#define SCE_WLAN_ERROR_ASSOC_STATUS_1		(-2143218172)	/* 0x80411604 */
#define SCE_WLAN_ERROR_ASSOC_STATUS_2		(-2143218171)	/* 0x80411605 */
#define SCE_WLAN_ERROR_TCM_ASSOC_SCAN		(-2143218169)	/* 0x80411607 */
#define SCE_WLAN_ERROR_TCM_ASSOC_JOIN		(-2143218168)	/* 0x80411608 */
#define SCE_WLAN_ERROR_ASSOC_TIMEOUT		(-2143218167)	/* 0x80411609 */
#define SCE_WLAN_ERROR_ASSOC_NO_RESPONSE	(-2143218166)	/* 0x8041160a */
#define SCE_WLAN_ERROR_ASSOC_FAILED		(-2143218165)	/* 0x8041160b */
#define SCE_WLAN_ERROR_ASSOC_ERROR		(-2143218164)	/* 0x8041160c */
#define SCE_WLAN_ERROR_CONFIG_FAILED		(-2143218047)	/* 0x80411681 */
#define SCE_WLAN_ERROR_DRIVER_BUSY		(-2143218045)	/* 0x80411683 */
#define SCE_WLAN_ERROR_IOCTL_FAILED		(-2143217984)	/* 0x804116c0 */
#define SCE_WLAN_ERROR_IOCTL_WORKER		(-2143217983)	/* 0x804116c1 */
#define SCE_WLAN_ERROR_IOCTL_STATUS		(-2143217982)	/* 0x804116c2 */
#define SCE_WLAN_ERROR_IOCTL_DUMP		(-2143217981)	/* 0x804116c3 */
#define SCE_WLAN_ERROR_IOCTL_SETUP		(-2143217980)	/* 0x804116c4 */
#define SCE_WLAN_ERROR_IOCTL_INIT		(-2143217979)	/* 0x804116c5 */
#define SCE_WLAN_ERROR_IOCTL_SHUTDOWN		(-2143217978)	/* 0x804116c6 */
#define SCE_WLAN_ERROR_IOCTL_POWER_SAVE		(-2143217977)	/* 0x804116c7 */
#define SCE_WLAN_ERROR_IOCTL_WAKE_ON		(-2143217976)	/* 0x804116c8 */
#define SCE_WLAN_ERROR_IOCTL_HOST_SLEEP_RESET	(-2143217975)	/* 0x804116c9 */
#define SCE_WLAN_ERROR_IOCTL_WAKE_OFF		(-2143217974)	/* 0x804116ca */

/* a packet's data: the frame runs from data to end */
struct NetDriverBuffer {
	unsigned char *allocationStart;
	unsigned char *allocationEnd;
	unsigned char *data;
	unsigned char *end;
	struct NetDriverBuffer *next;
};

_Static_assert(offsetof(struct NetDriverBuffer, data) == 8, "NetDriverBuffer data");
_Static_assert(offsetof(struct NetDriverBuffer, next) == 16, "NetDriverBuffer next");
_Static_assert(sizeof(struct NetDriverBuffer) == 20, "NetDriverBuffer size");

/* a packet SceNetPs hands to the driver or takes from it */
struct NetDriverPacket {
	unsigned int checksumFlags;
	unsigned int reserved0;
	unsigned int length;
	unsigned int allocationSize;
	unsigned int releaseTimeMs;
	unsigned int emulationFlags;
	unsigned int sequenceNumber;
	unsigned int reserved1;
	struct NetDriverBuffer *buffer;
	struct NetDriverPacket *next;
	struct NetDriverPacket *prev;
};

_Static_assert(offsetof(struct NetDriverPacket, length) == 8, "NetDriverPacket length");
_Static_assert(offsetof(struct NetDriverPacket, buffer) == 32, "NetDriverPacket buffer");
_Static_assert(offsetof(struct NetDriverPacket, next) == 36, "NetDriverPacket next");
_Static_assert(sizeof(struct NetDriverPacket) == 44, "NetDriverPacket size");

/*
 * NetDriver.notify takes 64-bit events: an event in the low word, its
 * argument in the high word
 */
#define NET_DRIVER_EVENT(event, argument) \
	((SceUInt64)(unsigned int)(argument) << 32 | (unsigned int)(event))

/* NetDriver.notify events */
#define NET_DRIVER_EVENT_STATUS		0	/* argument: NET_DRIVER_STATUS_* */
#define NET_DRIVER_EVENT_LINK_UP	1
#define NET_DRIVER_EVENT_LINK_DOWN	2
#define NET_DRIVER_EVENT_RESUMED	0x20	/* the USB power came back */

/* NET_DRIVER_EVENT_STATUS arguments */
#define NET_DRIVER_STATUS_STARTED	1
#define NET_DRIVER_STATUS_STOPPED	2
#define NET_DRIVER_STATUS_RECEIVED	4
#define NET_DRIVER_STATUS_ERROR		8	/* data: the error code */

/* NetDriver.control commands; the argument is one int unless noted */
#define NET_DRIVER_CTL_GET_LINK		0x40200001	/* NET_DRIVER_LINK_* */
#define NET_DRIVER_CTL_GET_PROMISCUOUS	0x40200002
#define NET_DRIVER_CTL_SET_LINK		0x60200001
#define NET_DRIVER_CTL_SET_PROMISCUOUS	0x60200002
#define NET_DRIVER_CTL_SET_MTU		0x61000002	/* the argument: a 64-bit MTU */

/* link modes: what NET_DRIVER_CTL_SET_LINK asks for, GET_LINK reports */
#define NET_DRIVER_LINK_UP		0x01
#define NET_DRIVER_LINK_FULL_DUPLEX	0x02
#define NET_DRIVER_LINK_AUTO		0x04
#define NET_DRIVER_LINK_10M		0x10
#define NET_DRIVER_LINK_100M		0x20
#define NET_DRIVER_LINK_1000M		0x40
#define NET_DRIVER_LINK_ANY		0x77	/* autonegotiate everything */

/* what the Ethernet drivers put in NetDriver.capabilities (bits unknown) */
#define NET_DRIVER_CAPABILITIES_ETHER	0xe0000
#define NET_DRIVER_TYPE_ETHER		1

/* the error an Ethernet driver reports when it cannot open now */
#define NET_DRIVER_ERROR_NOT_READY	0x80411682

struct SceNetPsDriverContext;

struct NetDriver {
	struct NetDriver *next;
	struct NetDriver *prev;
	/* SceNetPs services */
	void *(*allocate)(struct NetDriver *driver, unsigned int size,
			  unsigned int alignment);
	int (*free)(struct NetDriver *driver, void *ptr);
	struct NetDriverPacket *(*allocateRx)(struct NetDriver *driver, unsigned int length,
					    unsigned int alignment);
	struct NetDriverBuffer *(*appendBuffer)(struct NetDriver *driver,
					       struct NetDriverPacket *packet,
					       unsigned int length,
					       unsigned int alignment);
	void (*releaseTx)(struct NetDriver *driver, struct NetDriverPacket *packet);
	int (*deliverRx)(struct NetDriver *driver, struct NetDriverPacket *packet);
	struct NetDriverPacket *(*dequeueTx)(struct NetDriver *driver);
	int (*notify)(struct NetDriver *driver, SceUInt64 events, const void *data,
		      int size);
	int (*setMtu)(struct NetDriver *driver, unsigned int mtu);
	unsigned int reserved2[2];
	struct SceNetPsDriverContext *context;
	/* the driver's entry points */
	int (*stop)(struct NetDriver *driver, void *memoryBase, int memorySize);
	int (*start)(struct NetDriver *driver, void *memoryBase);
	int (*open)(struct NetDriver *driver, int argument); /* bring the link up, report STARTED */
	int (*close)(struct NetDriver *driver, int argument); /* take it down, report STOPPED */
	int (*kickTx)(struct NetDriver *driver, int argument);
	int (*multicast)(struct NetDriver *driver, const unsigned char *addresses, unsigned int size);
	int (*control)(struct NetDriver *driver, unsigned int command, int *argument, unsigned int size);
	unsigned int capabilities;
	unsigned int type;			/* NET_DRIVER_TYPE_* */
	SceNetEtherAddr mac;
	unsigned short padding;
	unsigned int mtu;
	unsigned int prefix;			/* bytes the driver puts before a frame */
	void *private;				/* the driver's context */
	/* statistics */
	unsigned int txBytes, txPackets, txBroadcastBytes, txBroadcastPackets;
	unsigned int txMulticastBytes, txMulticastPackets, txErrors, txDrops;
	unsigned int rxBytes, rxPackets, rxBroadcastBytes, rxBroadcastPackets;
	unsigned int rxMulticastBytes, rxMulticastPackets, rxDrops, rxErrors;
};

_Static_assert(offsetof(struct NetDriver, next) == 0, "NetDriver next");
_Static_assert(offsetof(struct NetDriver, prev) == 4, "NetDriver prev");
_Static_assert(offsetof(struct NetDriver, allocate) == 8, "NetDriver allocate");
_Static_assert(offsetof(struct NetDriver, free) == 12, "NetDriver free");
_Static_assert(offsetof(struct NetDriver, allocateRx) == 0x10, "NetDriver allocateRx");
_Static_assert(offsetof(struct NetDriver, appendBuffer) == 20, "NetDriver appendBuffer");
_Static_assert(offsetof(struct NetDriver, setMtu) == 40, "NetDriver setMtu");
_Static_assert(offsetof(struct NetDriver, context) == 0x34, "NetDriver context");
_Static_assert(offsetof(struct NetDriver, stop) == 0x38, "NetDriver stop");
_Static_assert(offsetof(struct NetDriver, mac) == 0x5c, "NetDriver mac");
_Static_assert(sizeof(struct NetDriver) == 0xb0, "NetDriver size");

/* name unknown: registers a driver with SceNetPs */
int SceNetPsForDriver_1ABF937D(void *driver);
/* name unknown: removes a driver's interface and its queued packets */
int SceNetPsForDriver_F5788FF8(void *argument);
