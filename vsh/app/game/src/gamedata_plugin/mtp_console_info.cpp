/*
 * SceGameDataPlugin: MTP console-info HTTP sender
 * (0x81092468..0x8109294c).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <stdlib.h>
#include <string.h>
#include <std/stdio.h>
#include <thread/thread.h>

extern "C" {
int sceMtpHttpWrapperLoadStartModules(int flags);
int sceMtpHttpWrapperStopUnloadModules(void);
int sceMtpSslWrapperInit(uint32_t poolSize);
int sceMtpSslWrapperTerm(void);
int sceMtpHttpWrapperInit(uint32_t poolSize);
int sceMtpHttpWrapperTerm(void);
int sceMtpHttpWrapperCreateTemplate(const char *userAgent, int httpVer, int autoProxyConf);
int sceMtpHttpWrapperDeleteTemplate(int tmplId);
int sceMtpHttpWrapperCreateConnectionWithURL(int tmplId, const char *url, int enableKeepalive);
int sceMtpHttpWrapperDeleteConnection(int connId);
int sceMtpHttpWrapperCreateRequestWithURL(int connId, int method, const char *url, uint64_t contentLength);
int sceMtpHttpWrapperDeleteRequest(int reqId);
int sceMtpHttpWrapperSendRequest(int reqId, const void *postData, uint32_t size);
int sceMtpHttpWrapperGetStatusCode(int reqId, int *statusCode);
int sceMtpHttpWrapperAbortRequest(int reqId);

int SceMtpClient_B62AE7A2(void *client, int32_t *outReady);
int SceMtpClient_BB38FFFC(void *client, char *outUrl, uint32_t urlBufSize, int32_t *outDone);
int SceMtpClient_3B7F84F1(void *client, int32_t result);
int SceMtpClient_D47C33B5(void *client);
}

static void *s_mtpClient = NULL;
static paf::thread::RWLock *s_rwLock = NULL;
static paf::thread::Mutex *s_mutex = NULL;
static paf::thread::Cond *s_cond = NULL;
static int32_t s_consoleInfoReady = 0;
static bool s_modulesLoaded = false;
static bool s_sslInited = false;
static bool s_httpInited = false;
static int32_t s_requestId = 0;

int32_t gamedataMtpHttpTerm(void)
{
	int32_t ret = 0;
	s_mtpClient = NULL;
	s_consoleInfoReady = 0;

	if (s_rwLock != NULL) {
		delete s_rwLock;
		s_rwLock = NULL;
	}
	if (s_cond != NULL) {
		delete s_cond;
		s_cond = NULL;
	}
	if (s_mutex != NULL) {
		delete s_mutex;
		s_mutex = NULL;
	}
	if (s_httpInited) {
		int32_t r = sceMtpHttpWrapperTerm();
		if (r < 0) {
			ret = r;
			sce_paf_printf_dummy();
		}
		s_httpInited = false;
	}
	if (s_sslInited) {
		int32_t r = sceMtpSslWrapperTerm();
		if (r < 0) {
			if (ret == 0)
				ret = r;
			sce_paf_printf_dummy();
		}
		s_sslInited = false;
	}
	if (s_modulesLoaded) {
		int32_t r = sceMtpHttpWrapperStopUnloadModules();
		if (r < 0) {
			if (ret == 0)
				ret = r;
			sce_paf_printf_dummy();
		}
		s_modulesLoaded = false;
	}
	return ret;
}

int32_t gamedataMtpHttpInit(void *mtpClient)
{
	int32_t ret = 0;
	if (mtpClient == NULL) {
		ret = (int32_t)0x80540102;
		gamedataMtpHttpTerm();
		return ret;
	}

	s_mtpClient = mtpClient;

	s_rwLock = new paf::thread::RWLock("SceMtpConsoleInfoRWLock", 0);
	if (s_rwLock == NULL) {
		ret = (int32_t)0x80540101;
		gamedataMtpHttpTerm();
		return ret;
	}
	s_mutex = new paf::thread::Mutex("SceMtpConsoleInfoMutex", 0);
	if (s_mutex == NULL) {
		ret = (int32_t)0x80540101;
		gamedataMtpHttpTerm();
		return ret;
	}
	s_cond = new paf::thread::Cond(*s_mutex, "SceMtpConsoleInfoMutex", 0);
	if (s_cond == NULL) {
		ret = (int32_t)0x80540101;
		gamedataMtpHttpTerm();
		return ret;
	}

	ret = sceMtpHttpWrapperLoadStartModules(4);
	if (ret >= 0) {
		s_modulesLoaded = true;
		ret = sceMtpSslWrapperInit(0x4B000);
		if (ret >= 0) {
			s_sslInited = true;
			ret = sceMtpHttpWrapperInit(0x18000);
			if (ret >= 0) {
				s_httpInited = true;
			} else {
				sce_paf_printf_dummy();
			}
		} else {
			sce_paf_printf_dummy();
		}
	} else {
		sce_paf_printf_dummy();
	}

	if (ret != 0)
		gamedataMtpHttpTerm();
	return ret;
}

int32_t gamedataMtpHttpCheckReady(int32_t *outReady)
{
	if (s_mtpClient == NULL)
		return (int32_t)0x80540107;
	int32_t ret = SceMtpClient_B62AE7A2(s_mtpClient, outReady);
	if (ret < 0)
		sce_paf_printf_dummy();
	s_consoleInfoReady = *outReady;
	return ret;
}

int32_t gamedataMtpHttpRun(void)
{
	if (s_mtpClient == NULL)
		return (int32_t)0x80540107;
	int32_t statusCode = 0;
	if (s_consoleInfoReady == 0)
		return (int32_t)0x80540102;

	int32_t tmplId = 0;
	int32_t connId = 0;
	int32_t ret = 0;
	char urlBuf[1280];
	urlBuf[0] = '\0';
	memset(&urlBuf[1], 0, sizeof(urlBuf) - 1);

	for (;;) {
		int32_t done = 0;
		for (;;) {
			done = 0;
			ret = SceMtpClient_BB38FFFC(s_mtpClient, urlBuf, sizeof(urlBuf) - 1, &done);
			if (ret != (int32_t)0x80540103)
				break;
			s_mutex->Lock();
			s_cond->Wait(100);
			s_mutex->Unlock();
		}
		if (done == 1)
			break;
		if (ret < 0) {
			sce_paf_printf_dummy();
			break;
		}
		ret = sceMtpHttpWrapperCreateTemplate("mtp-console-info-sender/1.0", 2, 1);
		if (ret < 0) {
			sce_paf_printf_dummy();
			break;
		}
		tmplId = ret;
		ret = sceMtpHttpWrapperCreateConnectionWithURL(tmplId, urlBuf, 1);
		if (ret < 0) {
			sce_paf_printf_dummy();
			break;
		}
		connId = ret;
		ret = sceMtpHttpWrapperCreateRequestWithURL(connId, 0, urlBuf, 0);
		if (ret < 0) {
			sce_paf_printf_dummy();
			break;
		}
		s_rwLock->WriterLock();
		s_requestId = ret;
		s_rwLock->WriterUnlock();

		ret = sceMtpHttpWrapperSendRequest(s_requestId, NULL, 0);
		if (ret < 0) {
			sce_paf_printf_dummy();
			break;
		}
		ret = sceMtpHttpWrapperGetStatusCode(s_requestId, &statusCode);
		if (ret < 0) {
			sce_paf_printf_dummy();
			break;
		}

		if (s_requestId != 0) {
			if (sceMtpHttpWrapperDeleteRequest(s_requestId) < 0)
				sce_paf_printf_dummy();
			s_rwLock->WriterLock();
			s_requestId = 0;
			s_rwLock->WriterUnlock();
		}
		if (connId != 0) {
			if (sceMtpHttpWrapperDeleteConnection(connId) < 0)
				sce_paf_printf_dummy();
			connId = 0;
		}
		if (tmplId != 0) {
			if (sceMtpHttpWrapperDeleteTemplate(tmplId) < 0)
				sce_paf_printf_dummy();
			tmplId = 0;
		}
	}

	if (s_requestId != 0) {
		if (sceMtpHttpWrapperDeleteRequest(s_requestId) < 0)
			sce_paf_printf_dummy();
		s_rwLock->WriterLock();
		s_requestId = 0;
		s_rwLock->WriterUnlock();
	}
	if (connId != 0) {
		if (sceMtpHttpWrapperDeleteConnection(connId) < 0)
			sce_paf_printf_dummy();
	}
	if (tmplId != 0) {
		if (sceMtpHttpWrapperDeleteTemplate(tmplId) < 0)
			sce_paf_printf_dummy();
	}

	int32_t notifyVal = (ret < 0) ? ret : statusCode;
	if (SceMtpClient_3B7F84F1(s_mtpClient, notifyVal) < 0)
		sce_paf_printf_dummy();
	return ret;
}

int32_t gamedataMtpHttpCancel(void)
{
	if (s_mtpClient == NULL)
		return (int32_t)0x80540107;
	int32_t ret = SceMtpClient_D47C33B5(s_mtpClient);
	if (ret < 0)
		sce_paf_printf_dummy();
	s_cond->Notify();
	s_rwLock->ReaderLock();
	if (s_requestId != 0) {
		if (sceMtpHttpWrapperAbortRequest(s_requestId) < 0)
			sce_paf_printf_dummy();
	}
	s_rwLock->ReaderUnlock();
	return ret;
}
