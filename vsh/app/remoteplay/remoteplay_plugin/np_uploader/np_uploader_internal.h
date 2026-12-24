/* The NP uploader client's own interface: accounts, requests, HTTP and the server's XML. */
#ifndef _REMOTEPLAY_NP_UPLOADER_INTERNAL_H
#define _REMOTEPLAY_NP_UPLOADER_INTERNAL_H

#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <kernel/threadmgr.h>
#include <libhttp.h>
#include <np/np_common.h>
#include <np/np_error.h>
#include <vsh/app/common/include/np_common/np_common.h>
#include <vsh/app/common/src/bXCe/bxce_internal.h>
#include "np_uploader.h"

#ifdef __cplusplus
extern "C" {
#endif

#define NP_STRLEN(str)		sceClibStrnlen(str, 0x7FFFFFFFU)

#define NP_XML_DECLARATION	"<?xml version=\"1.0\" encoding=\"utf-8\"?>"
#define NP_COMMUNITY_SERVER_ERROR_BASE	-2141911040	/* 0x80550800 */

#define NP_REQUEST_UPLOADER	23		/* NpTransaction::type */
#define NP_OWNER_UPLOADER	1		/* NpTransaction::owner */

/* the uploader's addresses */
typedef enum NpUploaderUrl {
	NP_URL_UPLOAD_DATA	= 16,
	NP_URL_DOWNLOAD_DATA	= 17,
	NP_URL_GET_DATA_LIST	= 18,
	NP_URL_GET_QUOTA	= 19,
	NP_URL_DELETE_DATA	= 20
} NpUploaderUrl;

/* where a response's signature is */
typedef enum NpSignature {
	NP_SIGNATURE_NONE	= 1,
	NP_SIGNATURE_HEADER	= 2,
	NP_SIGNATURE_COMMENT_3	= 3,		/* 3 to 9: in a comment before the document */
	NP_SIGNATURE_COMMENT_4	= 4,
	NP_SIGNATURE_COMMENT_5	= 5,
	NP_SIGNATURE_COMMENT_6	= 6,
	NP_SIGNATURE_COMMENT_7	= 7,
	NP_SIGNATURE_COMMENT_8	= 8,
	NP_SIGNATURE_COMMENT_9	= 9
} NpSignature;

/* memory freed with its owner */
typedef struct NpAllocation {
	void *ptr;
	struct NpAllocation *next;
} NpAllocation;

/* an account */
typedef struct NpClient {
	int id;					/* 0x00 */
	int refCount;
	int removed;
	SceNpOnlineId onlineId;			/* 0x0C */
	int httpTemplate;			/* 0x20 */
	SceUID mutex;
	char environment[16];			/* 0x28 */
	char country[4];			/* 0x38 */
	int reserved[2];			/* nothing here reads or writes it */
	NpAllocation *allocations;		/* 0x44 */
	struct NpClient *next;
	struct NpClient *prev;
} NpClient;

typedef enum NpDownloadState {
	NP_DOWNLOAD_IDLE	= 0,
	NP_DOWNLOAD_ACTIVE	= 1,
	NP_DOWNLOAD_DONE	= 2,
	NP_DOWNLOAD_FAILED	= 3
} NpDownloadState;

/* a request's file */
typedef struct NpDownload {
	int state;				/* 0x00: NpDownloadState */
	SceUInt64 total;			/* 0x08 */
	SceUInt8 reserved[64];			/* nothing here reads or writes it */
	SceUInt64 remaining;			/* 0x50 */
	SceInt64 result;			/* 0x58 */
} NpDownload;

/* a request */
typedef struct NpTransaction {
	int id;					/* 0x00 */
	int refCount;
	int removed;
	int reservedHead;				/* nothing here reads or writes it */
	int connection;				/* 0x10 */
	int httpRequest;
	int owner;
	int aborted;
	NpAllocation *allocations;		/* 0x20 */
	NpClient *client;
	struct NpTransaction *next;
	struct NpTransaction *prev;
	int reservedMiddle;				/* 0x30: nothing here reads or writes it */
	int type;
	void *option;				/* 0x38: an NpDownload for a download */
	int reservedTail;				/* nothing here reads or writes it */
} NpTransaction;

/* np_common's strtoll in base 10, which its header leaves out */
SceInt64 SceNpCommon_E1FF4E70(const char *str);

/* SceHttp's own options, which the SDK's header leaves out */
int sceHttpsEnableOptionPrivate(int id, SceUInt32 sslFlags);
int sceHttpsDisableOptionPrivate(int id, SceUInt32 sslFlags);
int sceHttpSetAcceptEncodingGZIPEnabled(int id, SceBool enable);

/* np_uploader.cpp */
int npHttpSend(NpTransaction *transaction, const void *body, SceSize size, int *result);

/* np_uploader_document.cpp */
int npBase64Encode(char **text, const void *data, SceSize size);
void npXmlAddPlatform(BxceAttributeList *attrs);
int npXmlAppendJid(BxceDocument *doc, BxceNodeId parent, const BxceAttributeList *attrs,
		   const char *name, const SceNpId *npId);
int npXmlAppendText(BxceDocument *doc, BxceNodeId parent, const char *name, const char *text);

/* np_uploader_client.cpp */
int npClientListInit(void);
int npClientListTerm(void);
int npClientCreate(const SceNpOnlineId *onlineId, const char *environment, const char *country);
void npClientRelease(NpClient *client);
int npClientAcquire(const char *onlineId, NpClient **client);
int npClientDelete(const char *onlineId);

/* np_uploader_http.cpp */
int npHttpClose(NpTransaction *transaction);
int npHttpOpen(NpTransaction *transaction, int url, const char *country, SceSize contentLength);

/* np_uploader_core.cpp */
int npCoreInit(void);
int npCoreTerm(void);
int npCoreIsInitialized(void);

/* np_uploader_memory.cpp */
int npMemoryInit(void);
int npMemoryTerm(void);
void *npMalloc(SceSize size);
void npFree(void *ptr);

/* np_uploader_response.cpp */
int npXmlCheckResult(const BxceDocument *doc, const char *name);
int npHttpReceiveDocument(NpTransaction *transaction, BxceDocument **doc, int signature,
			  SceUInt64 *remaining);
int npHttpExpect(NpTransaction *transaction, const void *expected, SceSize size);
int npXmlGetIntAttr(const BxceDocument *doc, BxceNodeId node, const char *name, int *value);
int npXmlGetInt(const BxceDocument *doc, BxceNodeId node, const char *name, int *value);
int npXmlGetInt64(const BxceDocument *doc, BxceNodeId node, const char *name, SceUInt64 *value);
int npXmlGetDate(const BxceDocument *doc, BxceNodeId node, const char *name, SceRtcTick *date);
int npXmlGetNpId(const BxceDocument *doc, BxceNodeId node, const char *name, SceNpId *npId);
int npXmlGetReference(const BxceDocument *doc, BxceNodeId node, const char *name, char *reference);
int npXmlGetQuota(const BxceDocument *doc, BxceNodeId node, const char *name, SceInt32 *quota);
int npXmlGetApplication(const BxceDocument *doc, BxceNodeId node, const char *name,
			SceNpCommunicationId *application);
int npXmlEnterElement(const BxceDocument *doc, BxceNodeId *node, const char *name);

/* np_uploader_transaction.cpp */
int npTransactionListInit(void);
int npTransactionListTerm(void);
int npTransactionRelease(NpTransaction *transaction);
int npTransactionAcquire(int id, NpTransaction **transaction);
int npTransactionDelete(int id, int owner);
int npTransactionKeep(NpTransaction *transaction, void *ptr);
int npTransactionCreate(NpClient *client, int type, int owner, void *option);

/* np_uploader_read.cpp */
int npHttpRead(NpTransaction *transaction, void *data, SceSize size, SceSize *readSize);
int npHttpReadSignature(NpTransaction *transaction, SceUInt8 *digest, SceUInt64 *contentLength);
int npHttpReadHeaders(NpTransaction *transaction, int *statusCode, SceUInt64 *contentLength,
		      SceSize *infoLength, SceUInt8 *digest, int signature);

/* np_uploader_jid.cpp */
int npJidToNpId(SceNpId *npId, const char *text);
int npNpIdToJid(char **text, const SceNpId *npId);

/* np_uploader_string.cpp */
SceSize npStrlcat(char *dst, const char *src, SceSize size);

/* np_uploader_heap.cpp */
int npHeapInit(SceSize size, void *memory);
void npHeapTerm(void);
void *npHeapMalloc(SceSize size);
void npHeapFree(void *ptr);

#ifdef __cplusplus
}
#endif

#endif
