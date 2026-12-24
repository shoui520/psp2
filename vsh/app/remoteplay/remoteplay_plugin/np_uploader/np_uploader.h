/*
 * The NP uploader client: files a PlayStation Network account keeps on the community server.
 * The PS3 leaves the address Remote Play connects to in the account's "premo" quota.
 */
#ifndef _REMOTEPLAY_NP_UPLOADER_H
#define _REMOTEPLAY_NP_UPLOADER_H

#include <scetypes.h>
#include <rtc.h>
#include <np/np_common.h>

#ifdef __cplusplus
extern "C" {
#endif

/* SCE_NP_COMMUNITY_SERVER_ERROR's range: the uploader has no such file */
#define NP_UPLOADER_ERROR_DATA_NOT_FOUND	-2141911026	/* 0x8055080E */

typedef enum NpUploaderQuota {
	NP_UPLOADER_QUOTA_NONE		= 0,
	NP_UPLOADER_QUOTA_SYS		= 1,
	NP_UPLOADER_QUOTA_GAME		= 2,
	NP_UPLOADER_QUOTA_PREMO		= 3,
	NP_UPLOADER_QUOTA_PREMO2	= 4
} NpUploaderQuota;

/* a file in the list; the list belongs to its request */
typedef struct NpUploaderDataInfo {
	char reference[64];
	SceUInt64 size;
	SceUInt8 reserved[40];			/* nothing here fills it in */
	SceNpCommunicationId application;	/* 0x70 */
	SceRtcTick date;			/* 0x80 */
	SceUInt64 storedSize;			/* 0x88: the "size" element again */
	struct NpUploaderDataInfo *next;	/* 0x90 */
} NpUploaderDataInfo;

/* what comes with a file */
typedef struct NpUploaderDownload {
	SceUInt64 size;
	SceInt32 quota;				/* 0x08: NpUploaderQuota */
	SceNpId npId;				/* 0x0C */
	SceNpCommunicationId application;	/* 0x30 */
	SceRtcTick date;			/* 0x40 */
} NpUploaderDownload;

int npUploaderInit(void);
int npUploaderTerm(void);
int npUploaderCreateContext(const SceNpId *npId);
int npUploaderDeleteContext(const SceNpId *npId);
int npUploaderCreateRequest(const SceNpId *npId, int type, const void *option);
int npUploaderDeleteRequest(int request);
int npUploaderAbortRequest(int request);

/* the account's files in a quota, count of them from start */
int npUploaderGetDataList(int request, const void *ticket, SceSize ticketSize, const SceNpId *npId,
			  int quota, NpUploaderDataInfo **list, SceUInt32 start, SceUInt32 count,
			  const void *option);
/* the next size bytes of a file; how many there were, 0 at its end */
int npUploaderDownload(int request, const void *ticket, SceSize ticketSize, const SceNpId *npId,
		       const char *reference, void *data, SceUInt64 size,
		       NpUploaderDownload *download, const void *option);

#ifdef __cplusplus
}
#endif

#endif
