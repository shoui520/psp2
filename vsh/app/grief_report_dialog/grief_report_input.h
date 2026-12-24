/*
 * grief_report_input.h: payloads of the grief_report.tmp file that apps write
 * for SceGriefReportDialogApp (psgr:send).
 */
#ifndef GRIEF_REPORT_INPUT_H
#define GRIEF_REPORT_INPUT_H

#include <scetypes.h>
#include <np/np_common.h>
#include <rtc.h>

/*
 * Caller-supplied input payloads (copied from grief_report.tmp by eboot.bin
 * and passed into SceGriefReportDialog exports). Each payload omits the
 * 8-byte (category, reason) header present in the SceNpGriefReport param structs.
 */
struct GriefInputGeneral {
	char attachPath[2048];		/* +0x0000 */
	char attachName[256];		/* +0x0800 */
	SceSize attachSize;		/* +0x0900 (2304) */
	SceNpId offenderNpId;		/* +0x0904 (2308) */
	char message[2049];		/* +0x0928 (2344) */
	char pad[15];			/* -> 0x1138 (4408) */
};

struct GriefInputGroupMessage {
	char attachPath[2048];		/* +0x0000 */
	char attachName[256];		/* +0x0800 */
	SceSize attachSize;		/* +0x0900 (2304) */
	char senderPsId[33];		/* +0x0904 (2308) */
	SceNpId from;			/* +0x0925 (2341) */
	SceNpId to[100];		/* +0x0949 (2377) */
	SceUInt8 padding[3];		/* +0x1759 (5977) */
	SceInt32 toCount;		/* +0x175C (5980) */
	SceRtcTick date;		/* +0x1760 (5984) */
	char messageId[513];		/* +0x1768 (5992) */
	char subject[1025];		/* +0x1969 (6505) */
	char body[8493];		/* +0x1D6A (7530) */
	char messageGroupId[257];	/* +0x3E97 (16023) */
};

struct GriefInputActivity {
	char offender[64];		/* +0x0000 */
	SceRtcTick date;		/* +0x0040 (64) */
	char owner[64];			/* +0x0048 (72) */
	SceInt32 statusId;		/* +0x0088 (136) */
	SceInt32 commentId;		/* +0x008C (140) */
	char comment[1025];		/* +0x0090 (144) */
	char commentPadding[15];	/* +0x0491..0x049F */
	char thread[16385];		/* +0x04A0 (1184) */
	char threadPadding[7];		/* -> 0x44A8 (17576) */
};

struct GriefInputInvitation {
	char attachPath[2048];		/* +0x0000 */
	char attachName[256];		/* +0x0800 */
	SceSize attachSize;		/* +0x0900 (2304) */
	SceNpId from;			/* +0x0904 (2308) */
	SceNpId to[100];		/* +0x0928 (2344) */
	SceInt32 toCount;		/* +0x1738 (5944) */
	SceUInt32 padding;		/* +0x173C (5948) */
	SceRtcTick date;		/* +0x1740 (5952) */
	char invitationId[61];		/* +0x1748 (5960) */
	char npTitleId[13];		/* +0x1785 (6021) */
	char npTitleName[169];		/* +0x1792 (6034) */
	char message[2049];		/* +0x183B (6203) */
	char sessionId[46];		/* +0x203C (8252) */
	char sessionName[257];		/* +0x206A (8298) */
	char sessionStatus[513];	/* +0x216B (8555) */
};

struct GriefInputGameAlert {
	char attachPath[2048];		/* +0x0000 */
	char attachName[256];		/* +0x0800 */
	SceSize attachSize;		/* +0x0900 (2304) */
	char senderPsId[33];		/* +0x0904 (2308) */
	SceNpId from;			/* +0x0925 (2341) */
	SceNpId to[100];		/* +0x0949 (2377) */
	SceUInt8 padding[3];		/* +0x1759 (5977) */
	SceInt32 toCount;		/* +0x175C (5980) */
	SceRtcTick date;		/* +0x1760 (5984) */
	char messageId[513];		/* +0x1768 (5992) */
	char npTitleId[13];		/* +0x1969 (6505) */
	char npTitleName[169];		/* +0x1976 (6518) */
	char subject[257];		/* +0x1A1F (6687) */
	char message[2049];		/* +0x1B20 (6944) */
};

#endif /* GRIEF_REPORT_INPUT_H */
