/*
 * SceNpKdc's own types and helpers. No debug record names them; the names are ours, taken from
 * what the code does.
 */
#ifndef _NP_KDC_INTERNAL_H
#define _NP_KDC_INTERNAL_H

#include <scetypes.h>
#include <module/module.h>
#include <sbl/npdrm.h>
#include <vsh/app/common/include/np_common/np_common.h>
#include "../../mtp_client/mtp_client_lib.h"
#include "np_kdc.h"

#define NP_KDC_ERROR_NO_MEMORY			((int)0x80558201)
#define NP_KDC_ERROR_INVALID_ARG		((int)0x80558202)
#define NP_KDC_ERROR_BUFFER_TOO_SMALL		((int)0x80558203)
#define NP_KDC_ERROR_BUSY			((int)0x80558204)
#define NP_KDC_ERROR_BAD_RESPONSE		((int)0x80558205)
#define NP_KDC_ERROR_BAD_REASON			((int)0x80558206)
#define NP_KDC_ERROR_DRM_REFUSED		((int)0x80558208)
#define NP_KDC_ERROR_BAD_STATUS_CODE		((int)0x80558209)
#define NP_KDC_ERROR_NO_CONSOLE_INFO		((int)0x8055820a)
#define NP_KDC_ERROR_MTP_UNAVAILABLE		((int)0x8055820d)
#define NP_KDC_ERROR_NOT_STARTED		((int)0x80558211)
#define NP_KDC_ERROR_BUSY_OTHER			((int)0x80558212)
#define NP_KDC_ERROR_NOT_INITIALIZED		((int)0x80558213)
#define NP_KDC_ERROR_SSL_UNTRUSTED		((int)0x80558220)
#define NP_KDC_ERROR_SSL_EXPIRED		((int)0x80558221)
#define NP_KDC_ERROR_SSL_NAME			((int)0x80558222)
#define NP_KDC_ERROR_SSL_UNKNOWN_CA		((int)0x80558223)
#define NP_KDC_ERROR_SSL_BAD_CERT		((int)0x80558224)
#define NP_KDC_ERROR_MTP_STATUS			((int)0x80558229)
#define NP_KDC_ERROR_ACTIVATION_FAILED		((int)0x80558228)
#define NP_KDC_ERROR_ALREADY_ACTIVATED		((int)0x80558314)
#define NP_KDC_ERROR_SERVER_REFUSED		((int)0x80558350)
#define NP_KDC_ERROR_SERVER_RETRY		((int)0x80558351)
#define NP_KDC_ERROR_SERVER_BASE		((int)0x80558300)

#define KDC_NUM_PARAMS		8

/* the names of the form's fields */
enum {
	KDC_PARAM_LOGINID,
	KDC_PARAM_PASSWORD,
	KDC_PARAM_EPASSWORD,
	KDC_PARAM_CONSOLEID,
	KDC_PARAM_PRODUCTID,
	KDC_PARAM_PLATFORM,
	KDC_PARAM_C1,
	KDC_PARAM_ACTTYPE
};

typedef struct KdcParamDesc {
	SceSize length;
	const char *pName;
} KdcParamDesc;

typedef struct KdcHeaderField {
	const char *pName;
	const char *pValue;
} KdcHeaderField;

/* one field of the form: the name, then the value to escape */
typedef struct KdcParam {
	struct KdcParam *pNext;
	const KdcParamDesc *pDesc;
	SceSize size;
	char value[1];
} KdcParam;

/* the form's fields, with the ones present */
typedef struct KdcParamList {
	KdcParam *pHead;
	KdcParam *pTail;
	SceUInt32 mask;
} KdcParamList;

/* the request: its connection, the form and the server's answer */
typedef struct KdcRequest {
	SceInt32 connectionId;
	SceInt32 requestId;
	KdcParamList params;
	SceUInt32 flags;		/* 1: the answer names the consoles */
	char *pBody;
	SceSize bodySize;
	SceUInt32 maxConsole;
	SceUInt32 currentConsole;
	int reason;
	int drmRefused;
} KdcRequest;

/* what the computer's MTP responder answers a license request with */
typedef struct KdcHostLicense {
	SceUInt8 license[0x200];
	SceSize size;
} KdcHostLicense;

#define KDC_FLAG_CONSOLE_INFO	1

extern SceUInt8 g_busy;
extern KdcRequest *g_pRequest;
extern SceUInt8 g_initialized;
extern SceInt32 g_actType;
extern paf::Module *g_pMtpModule;
extern MtpClient *g_pMtpClient;
extern SceInt32 g_httpReady;
extern SceInt32 g_httpTemplate;
extern void *g_mspace;
extern const KdcParamDesc g_paramDescs[KDC_NUM_PARAMS];

extern "C" {

/* SceLibKernel's activation calls */
int SceLibKernel_9557D15C(SceUInt mode, const void *actData, void *challenge);
int sceSblGcAuthMgrPcactActivation(const void *activation, SceUInt size);

/* SceNpManager: the account's sign-in ID and password (the NID's name: nothing names it) */
int SceNpManager_DDF30B0E(char *loginId, void *password, void *reserved);

/* SceMtpClient's calls (the NID's names: Sony's messages name them BeginNpDrmGetLicense,
 * EndNpDrmGetLicense, BeginNpDrmActivate and EndNpDrmActivate) */
int SceMtpClient_99E4CEED(MtpClient *self);
int SceMtpClient_8313A28C(MtpClient *self);
MtpClient *SceMtpClient_90A60690(MtpClient *self);
int SceMtpClient_BFB9E02B(MtpClient *self, const char *contentId, const void *challenge,
			  SceSize challengeSize, int *handle);
int SceMtpClient_0FF15EF8(MtpClient *self, int handle, KdcHostLicense *license, int *status);
int SceMtpClient_9920926A(MtpClient *self, int retry, const void *challenge, SceSize challengeSize,
			  int *handle);
int SceMtpClient_1EA892F7(MtpClient *self, int handle, void *activation, SceUInt32 *maxConsole,
			  SceUInt32 *currentConsole, int *status);

/* SceHttp's private calls */
int sceHttpsEnableOptionPrivate(int id, int option);
int sceHttpsDisableOptionPrivate(int id, int option);

}

#endif /* _NP_KDC_INTERNAL_H */
