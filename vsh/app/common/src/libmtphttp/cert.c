/*
 * SceLibHttp's loaded certificates: the CA certificates (a list) and the client certificate
 * with its private key, kept for the SSL glue under their own locks.
 */

#include <ssl/mes3.2.1/include/sslinternal.h>
#include "http_internal.h"

/* a CA certificate (SceHttp_F8885CFD) */
typedef struct HttpsLoadedCa {
	void *data;
	SceSize size;
	struct HttpsLoadedCa *next;
} HttpsLoadedCa;

/* the client certificate (SceHttp_031EBD2A) and its private key (SceHttp_802E3C30) */
typedef struct HttpsClientCert {
	void *cert;
	SceSize certSize;
	void *privKey;
	SceSize privKeySize;
} HttpsClientCert;

static HttpsLoadedCa *g_httpsCaList;
static HttpsClientCert *g_httpsClientCert;
static void *(*g_httpsCertMalloc)(SceSize size);
static void (*g_httpsCertFree)(void *ptr);
static SceBool g_httpsCertInitialized;
static SceKernelLwMutexWork g_httpsClientCertLock;	/* "SceLibHttpLoadedCert" */
static SceKernelLwMutexWork g_httpsCaListLock;		/* "SceLibHttpLoadedCert" */

int SceHttp_E0825488(void *(*mallocFunc)(SceSize size), void (*freeFunc)(void *ptr))
{
	int ret;

	ret = sceKernelCreateLwMutex(&g_httpsCaListLock, "SceLibHttpLoadedCert", 2, 0, NULL);
	if (ret < 0)
		return ret;
	ret = sceKernelCreateLwMutex(&g_httpsClientCertLock, "SceLibHttpLoadedCert", 2, 0, NULL);
	if (ret < 0)
		return ret;
	g_httpsCertMalloc = mallocFunc;
	g_httpsCertFree = freeFunc;
	g_httpsCertInitialized = 1;
	return ret;
}

/* drops the client certificate and its private key */
int SceHttp_42108FBE(void)
{
	sceKernelLockLwMutex(&g_httpsClientCertLock, 1, NULL);
	if (g_httpsClientCert != NULL) {
		g_httpsCertFree(g_httpsClientCert->cert);
		g_httpsCertFree(g_httpsClientCert->privKey);
		g_httpsCertFree(g_httpsClientCert);
		g_httpsClientCert = NULL;
	}
	return sceKernelUnlockLwMutex(&g_httpsClientCertLock, 1);
}

/* drops the CA certificates */
int SceHttp_0CC59EF6(void)
{
	HttpsLoadedCa *ca, *next;

	sceKernelLockLwMutex(&g_httpsCaListLock, 1, NULL);
	ca = g_httpsCaList;
	while (ca != NULL) {
		next = ca->next;
		g_httpsCertFree(ca->data);
		g_httpsCertFree(ca);
		ca = next;
	}
	g_httpsCaList = NULL;
	return sceKernelUnlockLwMutex(&g_httpsCaListLock, 1);
}

int SceHttp_11C9BCE8(void)
{
	int ret;

	g_httpsCertInitialized = 0;
	if (g_httpsCaList != NULL)
		SceHttp_0CC59EF6();
	if (g_httpsClientCert != NULL)
		SceHttp_42108FBE();
	ret = sceKernelDeleteLwMutex(&g_httpsCaListLock);
	if (ret < 0)
		return ret;
	return sceKernelDeleteLwMutex(&g_httpsClientCertLock);
}

SceBool _sceHttpsCertIsInitialized(void)
{
	return g_httpsCertInitialized;
}

/* the index'th CA certificate: copied when buf holds it, its size to *outSize */
int _sceHttpsCertGetCa(int unused, int index, void *buf, SceSize size, void *unused2,
		       SceSize *outSize)
{
	int ret = 0;
	HttpsLoadedCa *ca;
	int i;

	sceKernelLockLwMutex(&g_httpsCaListLock, 1, NULL);
	for (ca = g_httpsCaList, i = 0; ca != NULL; ca = ca->next, i++) {
		if (i == index)
			break;
	}
	if (ca != NULL) {
		if (buf != NULL && size >= ca->size)
			sceClibMemcpy_safe(buf, ca->data, ca->size);
		if (outSize != NULL)
			*outSize = ca->size;
	} else {
		ret = HTTPS_SSL_ERROR_INVALID_ID;
	}
	sceKernelUnlockLwMutex(&g_httpsCaListLock, 1);
	return ret;
}

int _sceHttpsCertGetClientCert(void *buf, SceSize size, SceSize *outSize)
{
	int ret = 0;

	sceKernelLockLwMutex(&g_httpsClientCertLock, 1, NULL);
	if (g_httpsClientCert != NULL && g_httpsClientCert->cert != NULL) {
		if (buf != NULL && size >= g_httpsClientCert->certSize)
			sceClibMemcpy_safe(buf, g_httpsClientCert->cert,
					   g_httpsClientCert->certSize);
		if (outSize != NULL)
			*outSize = g_httpsClientCert->certSize;
	} else {
		ret = SCE_HTTP_ERROR_NOT_FOUND;
	}
	sceKernelUnlockLwMutex(&g_httpsClientCertLock, 1);
	return ret;
}

int _sceHttpsCertGetPrivateKey(void *buf, SceSize size, SceSize *outSize)
{
	int ret = 0;

	sceKernelLockLwMutex(&g_httpsClientCertLock, 1, NULL);
	if (g_httpsClientCert != NULL && g_httpsClientCert->privKey != NULL) {
		if (buf != NULL && size >= g_httpsClientCert->privKeySize)
			sceClibMemcpy_safe(buf, g_httpsClientCert->privKey,
					   g_httpsClientCert->privKeySize);
		if (outSize != NULL)
			*outSize = g_httpsClientCert->privKeySize;
	} else {
		ret = SCE_HTTP_ERROR_NOT_FOUND;
	}
	sceKernelUnlockLwMutex(&g_httpsClientCertLock, 1);
	return ret;
}

/* puts libhttp's callback on an SSL context */
int SceHttp_A9A39BA1(void *sslCtx, void *arg)
{
	int ret = 0;

	if (sslCtx == NULL || arg == NULL)
		return HTTPS_SSL_ERROR_INVALID_VALUE;
	SceSslInternal_260F5A85(sslCtx, 1);
	SceSslInternal_AF50B945(sslCtx, _sceHttpsSslCallback, arg);
	return ret;
}

int SceHttp_A4CF892E(void *sslCtx, void *arg)
{
	return 0;
}
