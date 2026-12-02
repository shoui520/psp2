/*
 * np_grief_report_internal.h: internal types, error codes, and declarations for
 * SceNpGriefReport (vs0:vsh/common/np_grief_report.suprx).
 */
#ifndef NP_GRIEF_REPORT_INTERNAL_H
#define NP_GRIEF_REPORT_INTERNAL_H

#include <stddef.h>
#include <scetypes.h>
#include <rtc.h>
#include <kernel/threadmgr.h>
#include <libkernel/libkernel.h>
#include <libhttp.h>
#include <libsha1.h>
#include <np/np_common.h>
#include <np_common/np_common.h>

#define NP_GRIEF_MAX_ATTACH_SIZE		0x300000u
#define NP_GRIEF_MAX_RESPONSE_BODY_SIZE		0x18000u
#define NP_GRIEF_TRANS_TYPE_REPORT		32

#define NP_GRIEF_ERR_SERVER_BASE		(-2141875456)	/* 0x80559300 */
#define NP_GRIEF_ERR_ALREADY_INITIALIZED	(-2141875424)	/* 0x80559320 */
#define NP_GRIEF_ERR_INVALID_ALLOCATOR		(-2141875423)	/* 0x80559321 */
#define NP_GRIEF_ERR_NO_SERVER_INFO		(-2141875422)	/* 0x80559322 */
#define NP_GRIEF_ERR_BAD_RESPONSE		(-2141875421)	/* 0x80559323 */
#define NP_GRIEF_ERR_OUT_OF_MEMORY		(-2141875420)	/* 0x80559324 */
#define NP_GRIEF_ERR_ABORTED			(-2141875419)	/* 0x80559325 */
#define NP_GRIEF_ERR_BODY_TOO_LARGE		(-2141875418)	/* 0x80559326 */
#define NP_GRIEF_ERR_INVALID_TYPE		(-2141875417)	/* 0x80559327 */
#define NP_GRIEF_ERR_INVALID_ARGUMENT		(-2141875416)	/* 0x80559328 */
#define NP_GRIEF_ERR_NOT_INITIALIZED		(-2141875415)	/* 0x80559329 */
#define NP_GRIEF_ERR_HTTP_SERVER		(-2141875414)	/* 0x8055932A */
#define NP_GRIEF_ERR_ALREADY_COMPLETED		(-2141875413)	/* 0x8055932B */
#define NP_GRIEF_ERR_INSUFFICIENT_ARGUMENT	(-2141875412)	/* 0x8055932C */
#define NP_GRIEF_ERR_NO_SUCH_ELEMENT		(-2141875411)	/* 0x8055932D */
#define NP_GRIEF_ERR_INVALID_ID			(-2141875410)	/* 0x8055932E */
#define NP_GRIEF_ERR_CLIENT_EXISTS		(-2141875409)	/* 0x8055932F */
#define NP_GRIEF_ERR_TOO_MANY_OBJECTS		(-2141875408)	/* 0x80559330 */
#define NP_GRIEF_ERR_CLIENT_NOT_FOUND		(-2141875407)	/* 0x80559331 */
#define NP_GRIEF_ERR_UNKNOWN_SIG_TYPE		(-2141875406)	/* 0x80559332 */
#define NP_GRIEF_ERR_INVALID_SIGNATURE		(-2141875405)	/* 0x80559333 */

#define NP_GRIEF_BXCE_PARSE_IN_PROGRESS		(-2138758912)	/* 0x80852100 */

/* ScebXCe C API subset (layouts match sys/internal/usermode/src/bXCe/bxce_internal.h) */
typedef SceUInt32 GriefBxceNodeId;

typedef struct GriefBxceAttributeList {
	SceUInt8 opaque[0x14];
} GriefBxceAttributeList;

typedef struct GriefBxceDocument {
	SceUInt8 opaque[0x464];
} GriefBxceDocument;

typedef struct GriefBxceSerializer {
	SceUInt8 opaque[8];
} GriefBxceSerializer;

typedef struct GriefBxceDocumentBuilder {
	SceUInt8 pad0[0xAC];
	int status;
	SceUInt8 pad1[0x20];
	GriefBxceDocument *document;
	SceUInt8 pad2[0x10];
} GriefBxceDocumentBuilder;

typedef struct GriefBxceNodeList {
	const GriefBxceDocument *doc;
	void *head;
	void *tail;
	int length;
} GriefBxceNodeList;

extern void *ScebXCe_B8DDE741(SceSize size);
extern void ScebXCe_EC560647(void *ptr);
extern int ScebXCe_11D1FC0D(GriefBxceDocumentBuilder *builder);
extern int ScebXCe_8FA315F1(GriefBxceDocumentBuilder *builder);
extern void ScebXCe_A40944DD(void *parser, SceUInt8 skip);
extern int ScebXCe_BC0D9A6B(GriefBxceDocumentBuilder *builder, const char *input, int size,
			    SceUInt8 isFinal);
extern GriefBxceSerializer *ScebXCe_8EA5A077(GriefBxceSerializer *serializer);
extern void ScebXCe_D24E80F2(GriefBxceSerializer *serializer);
extern int ScebXCe_D7FE96A2(GriefBxceSerializer *serializer, const GriefBxceDocument *doc,
			    char **out, SceUInt32 *outSize, SceUInt8 writeDeclaration);
extern int ScebXCe_FAB50608(GriefBxceDocument *doc, SceUInt8 isDom);
extern int ScebXCe_B0891B13(GriefBxceDocument *doc);
extern GriefBxceNodeId ScebXCe_CED6BECF(const GriefBxceDocument *doc);
extern GriefBxceNodeId ScebXCe_75E1B095(const GriefBxceDocument *doc);
extern GriefBxceNodeId ScebXCe_FEA6E4A1(const GriefBxceDocument *doc, GriefBxceNodeId node);
extern const char *ScebXCe_33825EFF(const GriefBxceDocument *doc, GriefBxceNodeId node);
extern GriefBxceNodeId ScebXCe_B034C595(const GriefBxceDocument *doc, GriefBxceNodeId node);
extern GriefBxceNodeId ScebXCe_134F491C(const GriefBxceDocument *doc, GriefBxceNodeId node);
extern const char *ScebXCe_B4989A58(const GriefBxceDocument *doc, GriefBxceNodeId attr);
extern const char *ScebXCe_84383D8E(const GriefBxceDocument *doc, GriefBxceNodeId attr);
extern GriefBxceNodeList *ScebXCe_1FA24DC0(const GriefBxceDocument *doc, GriefBxceNodeId node,
					   const char *name);
extern GriefBxceNodeId ScebXCe_6C46D786(const GriefBxceNodeList *list, SceUInt32 index);
extern void ScebXCe_1F59F0C4(GriefBxceNodeList *list);
extern GriefBxceNodeId ScebXCe_AC0E4F67(GriefBxceDocument *doc, GriefBxceNodeId parent,
					const char *name, const GriefBxceAttributeList *attrs,
					const char *text, SceUInt32 textLength);
extern int ScebXCe_E7C8B20D(GriefBxceAttributeList *list);
extern int ScebXCe_9C2F9897(GriefBxceAttributeList *list);
extern int ScebXCe_3DD761CF(GriefBxceAttributeList *list, const char *name, const char *value);

/* ScePafStdc imports */
extern void *sce_paf_memcpy(void *dst, const void *src, size_t n);
extern void *sce_paf_memset(void *dst, int c, size_t n);
extern char *sce_paf_strncpy(char *dst, const char *src, size_t n);

/* SceNpManager imports */
extern int SceNpManager_8D7981D4(void);
extern int SceNpManager_80036A44(int reqId);
extern int SceNpManager_7CE94530(int reqId, void *buf, SceSize *size);

/* SceLibKernel open PSID */
typedef struct SceKernelOpenPsId {
	SceUInt8 id[16];
} SceKernelOpenPsId;

extern int sceKernelGetOpenPsId(SceKernelOpenPsId *id);

typedef struct NpGriefAllocator {
	void *(*allocFunc)(SceSize size);
	void (*freeFunc)(void *ptr);
} NpGriefAllocator;

typedef struct NpGriefAllocNode {
	void *ptr;
	struct NpGriefAllocNode *next;
} NpGriefAllocNode;

typedef struct NpGriefClient {
	SceInt32 id;				/* +0x00 */
	SceInt32 refCount;			/* +0x04 */
	SceInt32 removed;			/* +0x08 */
	char onlineId[20];			/* +0x0C..+0x1F */
	int httpTemplateId;			/* +0x20 */
	SceUID mutexId;				/* +0x24 */
	char env[16];				/* +0x28..+0x37 */
	char country[4];			/* +0x38..+0x3B */
	SceUInt32 reservedWord;			/* +0x3C */
	SceUInt32 reservedWord2;		/* +0x40 */
	NpGriefAllocNode *allocList;		/* +0x44 */
	struct NpGriefClient *next;		/* +0x48 */
	struct NpGriefClient *prev;		/* +0x4C */
} NpGriefClient;

typedef struct NpGriefSendState {
	SceInt32 phase;				/* +0x00: 0=init, 1=sending, 2=done, 3=aborted */
	SceInt32 errorCode;			/* +0x04 */
	SceUInt64 remainingAttach;		/* +0x08 */
} NpGriefSendState;

typedef struct NpGriefTransaction {
	SceInt32 id;				/* +0x00 */
	SceInt32 refCount;			/* +0x04 */
	SceInt32 removed;			/* +0x08 */
	SceUInt32 reservedWord;			/* +0x0C */
	int httpConnId;				/* +0x10 */
	int httpReqId;				/* +0x14 */
	SceInt32 kind;				/* +0x18 */
	SceInt32 aborted;			/* +0x1C */
	NpGriefAllocNode *allocList;		/* +0x20 */
	NpGriefClient *client;			/* +0x24 */
	struct NpGriefTransaction *next;	/* +0x28 */
	struct NpGriefTransaction *prev;	/* +0x2C */
	SceUInt32 reservedWord2;		/* +0x30 */
	SceInt32 reqType;			/* +0x34 */
	NpGriefSendState *sendState;		/* +0x38 */
	SceUInt32 reservedWord3;		/* +0x3C */
} NpGriefTransaction;

typedef struct NpGriefFqdnNode {
	char *fqdn;				/* +0x00 */
	SceUInt32 reserved[2];			/* +0x04..+0x0B */
	struct NpGriefFqdnNode *next;		/* +0x0C */
} NpGriefFqdnNode;

/* Report parameter structures */
typedef struct NpGriefLegacyReportParam {
	SceInt32 category;			/* +0x00 */
	SceInt32 reason;			/* +0x04 */
	const SceNpId *source;			/* +0x08 */
	const SceNpId *dest;			/* +0x0C */
	SceRtcTick messageDate;			/* +0x10 */
	const char *messageId;			/* +0x18 */
	const char *title;			/* +0x1C */
	const char *body;			/* +0x20 */
	const char *attachmentName;		/* +0x24 */
	SceSize attachmentSize;			/* +0x28 */
} NpGriefLegacyReportParam;

typedef struct NpGriefMsgReportParam {
	SceInt32 category;			/* +0x0000 */
	SceInt32 reason;			/* +0x0004 */
	SceUInt8 pad0[2048];			/* +0x0008 */
	char attachmentName[256];		/* +0x0808 (2056) */
	SceSize attachmentSize;			/* +0x0908 (2312) */
	char senderPsId[33];			/* +0x090C (2316) */
	SceNpId from;				/* +0x092D (2349) */
	SceNpId to[100];			/* +0x0951 (2385) */
	SceUInt8 pad1[3];			/* +0x1761 (5985) */
	SceInt32 toCount;			/* +0x1764 (5988) */
	SceRtcTick date;			/* +0x1768 (5992) */
	char messageId[513];			/* +0x1770 (6000) */
	char subject[1025];			/* +0x1971 (6513) */
	char body[8493];			/* +0x1D72 (7538) */
	char messageGroupId[256];		/* +0x3E9F (16031) */
} NpGriefMsgReportParam;

typedef struct NpGriefInvitationReportParam {
	SceInt32 category;			/* +0x0000 */
	SceInt32 reason;			/* +0x0004 */
	SceUInt8 pad0[2048];			/* +0x0008 */
	char attachmentName[256];		/* +0x0808 (2056) */
	SceSize attachmentSize;			/* +0x0908 (2312) */
	SceNpId from;				/* +0x090C (2316) */
	SceNpId to[100];			/* +0x0930 (2352) */
	SceInt32 toCount;			/* +0x1740 (5952) */
	SceUInt32 pad1;				/* +0x1744 (5956) */
	SceRtcTick date;			/* +0x1748 (5960) */
	char invitationId[61];			/* +0x1750 (5968) */
	char npTitleId[13];			/* +0x178D (6029) */
	char npTitleName[169];			/* +0x179A (6042) */
	char message[2049];			/* +0x1843 (6211) */
	char sessionId[46];			/* +0x2044 (8260) */
	char sessionName[257];			/* +0x2072 (8306) */
	char sessionStatus[256];		/* +0x2173 (8563) */
} NpGriefInvitationReportParam;

typedef struct NpGriefGameAlertReportParam {
	SceInt32 category;			/* +0x0000 */
	SceInt32 reason;			/* +0x0004 */
	SceUInt8 pad0[2048];			/* +0x0008 */
	char attachmentName[256];		/* +0x0808 (2056) */
	SceSize attachmentSize;			/* +0x0908 (2312) */
	char senderPsId[33];			/* +0x090C (2316) */
	SceNpId from;				/* +0x092D (2349) */
	SceNpId to[100];			/* +0x0951 (2385) */
	SceUInt8 pad1[3];			/* +0x1761 (5985) */
	SceInt32 toCount;			/* +0x1764 (5988) */
	SceRtcTick date;			/* +0x1768 (5992) */
	char messageId[513];			/* +0x1770 (6000) */
	char npTitleId[13];			/* +0x1971 (6513) */
	char npTitleName[169];			/* +0x197E (6526) */
	char subject[257];			/* +0x1A27 (6695) */
	char message[2049];			/* +0x1B28 (6952) */
} NpGriefGameAlertReportParam;

typedef struct NpGriefActivityReportParam {
	SceInt32 category;			/* +0x0000 */
	SceInt32 reason;			/* +0x0004 */
	SceUInt8 pad0[2048];			/* +0x0008 */
	char attachmentName[256];		/* +0x0808 (2056) */
	SceSize attachmentSize;			/* +0x0908 (2312) */
	char offender[68];			/* +0x090C (2316) */
	SceRtcTick date;			/* +0x0950 (2384) */
	char owner[64];				/* +0x0958 (2392) */
	SceInt32 statusId;			/* +0x0998 (2456) */
	SceInt32 commentId;			/* +0x099C (2460) */
	char comment[1025];			/* +0x09A0 (2464) */
	char thread[16385];			/* +0x0DA1 (3489) */
} NpGriefActivityReportParam;

typedef struct NpGriefSimpleReportParam {
	SceInt32 category;			/* +0x0000 */
	SceInt32 reason;			/* +0x0004 */
	SceUInt8 pad0[2048];			/* +0x0008 */
	char attachmentName[256];		/* +0x0808 (2056) */
	SceSize attachmentSize;			/* +0x0908 (2312) */
	char offender[64];			/* +0x090C (2316) */
	char message[2049];			/* +0x094C (2380) */
} NpGriefSimpleReportParam;

/* grief_client.c */
int griefAllocInit(const NpGriefAllocator *alloc);
void griefAllocTerm(void);
void *griefAlloc(SceSize size);
void griefFree(void *ptr);

int griefSendHttpRequest(NpGriefTransaction *tx, const void *body, SceSize bodySize,
			 SceSize *sentOut);
int griefClientCreate(const void *onlineId);
int griefClientSetEnvAndCountry(const void *onlineId, const char *env, const char *country);
int griefTransCreate(const void *onlineId, int reqType, void *optArg);
int griefTransAbort(int transId);
int griefClientDestroy(const void *onlineId);
int griefTransDestroy(int transId);

int griefCoreInit(void);
int griefCoreTerm(void);
int griefCoreIsInit(void);

int griefOpenEndpointUrl(NpGriefTransaction *tx, unsigned int endpointId, const char *fqdn,
			 SceSize contentLen);
int griefCloseHttpRequest(NpGriefTransaction *tx);
int griefCheckResultAttr(const GriefBxceDocument *doc, const char *tagName);
int griefRecvAndParseWrapper(NpGriefTransaction *tx, GriefBxceDocument **docOut, int sigMode,
			     SceUInt64 *remainingOut);
int griefTransLookup(int transId, NpGriefTransaction **txOut);
int griefTransTrackAlloc(NpGriefTransaction *tx, void *ptr);
void griefFormatInt(char *dst, int value);
void griefAddInfoLengthHeader(int httpReqId, SceSize infoLen);
int griefFormatNpIdToJid(char **out, const SceNpId *npId);
int griefEscapeXmlString(char **out, const char *src);
int griefFormatOpenPsId(char *out);
int griefGetFqdnList(int transId, NpGriefFqdnNode **listOut);

/* grief_xml_util.c */
int griefBase64Encode(char **out, const void *data, SceSize size);
void griefAddRootPlatformAttrs(GriefBxceAttributeList *attrs);
int griefAddIntAttr(GriefBxceAttributeList *attrs, const char *name, int value);
int griefAppendIntElement(GriefBxceDocument *doc, GriefBxceNodeId parent, const char *name,
			  int value);
int griefAppendJidElement(GriefBxceDocument *doc, GriefBxceNodeId parent,
			  const GriefBxceAttributeList *attrs, const char *name,
			  const SceNpId *npId);
int griefAppendOpenPsIdElement(GriefBxceDocument *doc, GriefBxceNodeId parent,
			       const GriefBxceAttributeList *attrs, const char *name);
int griefAppendEscapedElement(GriefBxceDocument *doc, GriefBxceNodeId parent,
			      const char *name, const GriefBxceAttributeList *attrs,
			      const char *text, SceSize maxLen);

/* grief_xml.c */
int griefBuildLegacyReportXml(char **xmlOut, const void *ticket, SceSize ticketSize,
			      const SceNpId *ticketNpId, const NpGriefLegacyReportParam *param);
int griefBuildMsgReportXml(char **xmlOut, const void *ticket, SceSize ticketSize,
			   const SceNpId *ticketNpId, const NpGriefMsgReportParam *param);
int griefBuildInvitationReportXml(char **xmlOut, const void *ticket, SceSize ticketSize,
				  const SceNpId *ticketNpId,
				  const NpGriefInvitationReportParam *param);
int griefBuildGameAlertReportXml(char **xmlOut, const void *ticket, SceSize ticketSize,
				 const SceNpId *ticketNpId,
				 const NpGriefGameAlertReportParam *param);
int griefBuildActivityReportXml(char **xmlOut, const void *ticket, SceSize ticketSize,
				const SceNpId *ticketNpId,
				const NpGriefActivityReportParam *param);
int griefBuildSimpleReportXml(char **xmlOut, const void *ticket, SceSize ticketSize,
			      const SceNpId *ticketNpId, const NpGriefSimpleReportParam *param);

/* Exported SceNpGriefReport APIs */
int SceNpGriefReport_7290BA53(const NpGriefAllocator *alloc);
int SceNpGriefReport_CC050129(void);
int SceNpGriefReport_B4EC968E(int *isInitOut);
int SceNpGriefReport_9F0E12B6(void);
int SceNpGriefReport_972642AC(int reqId);
int SceNpGriefReport_59A02CF0(int reqId, void *buf, SceSize *size);
int SceNpGriefReport_5138980A(const SceNpId *npId);
int SceNpGriefReport_8252852A(const SceNpId *npId);
int SceNpGriefReport_F06CA8C3(int transId);
int SceNpGriefReport_A020DDEE(const SceNpId *npId);
int SceNpGriefReport_13C6B372(int transId);
int SceNpGriefReport_EC05EE9F(int transId, const void *ticket, SceSize ticketSize,
			      const SceNpId *ticketNpId, const NpGriefLegacyReportParam *param,
			      const void *attachData, SceSize attachSize, void *option);
int SceNpGriefReport_63B2BD27(int transId, const void *ticket, SceSize ticketSize,
			      const SceNpId *ticketNpId, const NpGriefMsgReportParam *param,
			      const void *attachData, SceSize attachSize);
int SceNpGriefReport_D870A755(int transId, const void *ticket, SceSize ticketSize,
			      const SceNpId *ticketNpId, const NpGriefInvitationReportParam *param,
			      const void *attachData, SceSize attachSize);
int SceNpGriefReport_7BBB809B(int transId, const void *ticket, SceSize ticketSize,
			      const SceNpId *ticketNpId, const NpGriefGameAlertReportParam *param,
			      const void *attachData, SceSize attachSize);
int SceNpGriefReport_2C6703F6(int transId, const void *ticket, SceSize ticketSize,
			      const SceNpId *ticketNpId, const NpGriefActivityReportParam *param,
			      const void *attachData, SceSize attachSize);
int SceNpGriefReport_0A533A46(int transId, const void *ticket, SceSize ticketSize,
			      const SceNpId *ticketNpId, const NpGriefSimpleReportParam *param);
int SceNpGriefReport_2D2D1B9B(void);

#endif /* NP_GRIEF_REPORT_INTERNAL_H */
