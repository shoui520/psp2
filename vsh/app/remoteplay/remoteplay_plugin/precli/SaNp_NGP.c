/* What the PREMO client asks PlayStation Network: the PS3's address and the login ID. */
#include <std/string.h>
#include <kernel/regmgr.h>
#include <np/np_common.h>
#include "sa.h"
#include "../np_uploader/np_uploader.h"

#define NP_TICKET_SIZE		1024
#define NP_LOGIN_ID_SIZE	65

#define NP_UPLOADER_SERVICE	23

/* what SaNpGetRemoteAddr has to give back */
#define NP_REMOTE_INIT		0x01
#define NP_REMOTE_CONTEXT	0x02
#define NP_REMOTE_LIST		0x04
#define NP_REMOTE_DOWNLOAD	0x08

int SceNpManager_7CE94530(int request, void *ticket, SceSize *size);
int SceNpManager_80036A44(int request);
int SceNpManager_82DA7CFD(int request, SceNpId *npId);
int SceNpManager_8D7981D4(void);

static inline int GetTicket(void *ticket, SceSize *size, SceNpId *npId)
{
	SceSize ticketSize = 0;

	int ret = SceNpManager_8D7981D4();
	if (ret >= 0) {
		int request = ret;

		ret = SceNpManager_7CE94530(request, NULL, &ticketSize);
		if (ret >= 0 && *size >= ticketSize) {
			ret = SceNpManager_7CE94530(request, ticket, size);
			if (ret >= 0)
				ret = SceNpManager_82DA7CFD(request, npId);
		}
		if (request >= 0)
			SceNpManager_80036A44(request);
	}
	return ret;
}

static inline int DownloadRemoteAddr(const void *ticket, SceSize ticketSize, const SceNpId *npId,
				     SaRemoteAddr *remote)
{
	int done = 0;
	int listRequest = 0;
	int downloadRequest = 0;
	NpUploaderDataInfo *info = NULL;
	NpUploaderDownload download;

	int ret = npUploaderInit();
	if (ret >= 0) {
		done |= NP_REMOTE_INIT;
		ret = npUploaderCreateContext(npId);
		if (ret >= 0) {
			done |= NP_REMOTE_CONTEXT;
			ret = npUploaderCreateRequest(npId, NP_UPLOADER_SERVICE, 0);
			if (ret >= 0) {
				listRequest = ret;
				done |= NP_REMOTE_LIST;
				ret = npUploaderGetDataList(listRequest, ticket, ticketSize, npId,
							    NP_UPLOADER_QUOTA_PREMO, &info, 0, 1,
							    NULL);
			}
		}
	}
	if (ret >= 0) {
		if (info->size < sizeof(*remote)) {
			ret = PREMO_ERROR_VERSION;
		} else {
			ret = npUploaderCreateRequest(npId, NP_UPLOADER_SERVICE, 0);
			if (ret >= 0) {
				downloadRequest = ret;
				done |= NP_REMOTE_DOWNLOAD;
				ret = npUploaderDownload(downloadRequest, ticket, ticketSize, npId,
							 info->reference, remote, info->size,
							 &download, NULL);
			}
		}
	}

	if (done & NP_REMOTE_DOWNLOAD)
		npUploaderDeleteRequest(downloadRequest);
	if (done & NP_REMOTE_LIST)
		npUploaderDeleteRequest(listRequest);
	if (done & NP_REMOTE_CONTEXT)
		npUploaderDeleteContext(npId);
	if (done & NP_REMOTE_INIT)
		npUploaderTerm();

	if (ret > 0)
		ret = 0;
	if (ret == NP_UPLOADER_ERROR_DATA_NOT_FOUND)
		ret = PREMO_ERROR_NP_NO_DATA;
	return ret;
}

int SaNpGetRemoteAddr(SaRemoteAddr *remote)
{
	SceSize ticketSize = NP_TICKET_SIZE;
	SceNpId npId;
	char ticket[NP_TICKET_SIZE];

	sce_paf_memset(remote, 0, sizeof(*remote));

	int ret = GetTicket(ticket, &ticketSize, &npId);
	if (ret >= 0)
		ret = DownloadRemoteAddr(ticket, ticketSize, &npId, remote);
	return ret;
}

int SaNpGetLoginId(char *loginId)
{
	return sceRegMgrGetKeyStr("/CONFIG/NP", "login_id", loginId, NP_LOGIN_ID_SIZE);
}
