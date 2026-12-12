/*
 * sw_wgn_ioctl.h — argument blocks of the Wagner ioctls that both the SDI layer
 * (which fills them) and the software device driver (which reads them) use.
 */
#ifndef DTCPIP_SW_WGN_IOCTL_H
#define DTCPIP_SW_WGN_IOCTL_H

#include <stdint.h>

/* one DMA port of a start_transfer request (the driver's dmap) */
struct SdiStreamPortDesc {
	uint32_t addr;		/* +0x00 */
	uint32_t bufLen;	/* +0x04: buffer length */
	uint32_t syncLen;	/* +0x08: sync length */
	uint32_t unitLen;	/* +0x0C: unit length (0 = no units) */
	uint32_t unitHdrLen;	/* +0x10: unit header length */
	uint32_t reserved;	/* +0x14 */
};

/* WAGNER_IOC_STT_TRANS (0xC4B07814) argument, 1200 bytes */
struct SdiStreamStartReq {
	uint8_t sessionId;			/* +0x00: content device ID */
	uint8_t streamId;			/* +0x01 */
	uint8_t reserved[2];			/* +0x02 */
	uint8_t hasIv;				/* +0x04 */
	uint8_t iv[8];				/* +0x05 */
	struct SdiStreamPortDesc port[2];	/* +0x10: in (dmap#0), out (dmap#1) */
	uint32_t streamType;			/* +0x40: route */
	uint32_t packetSize;			/* +0x44 */
	uint8_t lifetimeMin;			/* +0x48: returned by the driver */
	uint8_t hasTimestamp;			/* +0x49 */
	uint8_t isPcpMode;			/* +0x4A */
	uint8_t reservedFlag;			/* +0x4B */
	uint32_t atsCount;			/* +0x4C */
	uint32_t syncPattern;			/* +0x50 */
	uint32_t syncMask;			/* +0x54 */
	uint8_t tsResync;			/* +0x58 */
	uint8_t mediaFormat;			/* +0x59 */
	uint8_t extFlag;			/* +0x5A */
	uint8_t sacChannelId;			/* +0x5B */
	uint8_t cciInfo[48];			/* +0x5C */
	uint8_t extKeyA[16];			/* +0x8C */
	uint8_t extKeyB[16];			/* +0x9C */
	uint32_t extKeyMode;			/* +0xAC */
	uint8_t optionData[1024];		/* +0xB0 */
};

/* WAGNER_IOC_SYNC_TRANS (0xC0507817) argument, 80 bytes */
struct SdiStreamSyncReq {
	uint32_t streamId;	/* +0x00 */
	int timeoutMs;		/* +0x04 */
	uint32_t addr;		/* +0x08: done address */
	uint32_t len;		/* +0x0C: done length */
	uint8_t dirFlag;	/* +0x10: port select */
	uint8_t cciInfo[48];	/* +0x11 */
	uint8_t iv[8];		/* +0x41 */
	uint8_t state;		/* +0x49: done flag */
	int flags;		/* +0x4C */
};

/* WAGNER_IOC_MOV_ENDP (0x800C7818) argument, 12 bytes */
struct SdiStreamMovEndpReq {
	uint32_t streamId;	/* +0x00 */
	uint8_t dirFlag;	/* +0x04: port index */
	uint32_t pos;		/* +0x08: offset */
};

#endif
