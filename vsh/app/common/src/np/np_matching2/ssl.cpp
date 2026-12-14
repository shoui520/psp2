/*
 * SceNpMatching2: the SSL session an SSL socket runs over, on the system's SSL library.
 */

#include <net/socket.h>
#include <net/errno.h>
#include <libkernel/libkernel.h>
extern "C" {
#include <ssl/mes3.2.1/include/sslinternal.h>
}
#include <libhttp/httpinternal.h>
#include "np_matching2_internal.h"

/* SSL_CTX_set_options() of the context */
#define SSL_CONTEXT_OPTIONS		0x22001FFB
/* SSL_CTX_ctrl() command: the session cache mode */
#define SSL_CONTEXT_CTRL_SESSION_CACHE	44
/* SSL_set_mode() of the connection */
#define SSL_CONNECTION_MODE		0x40000
/* the SDK from which libhttp checks the server's certificate */
#define SSL_VERIFY_SDK_VERSION		0x01500000

/* the info callback's where: an alert, read or written */
#define SSL_INFO_ALERT			0x4000
#define SSL_INFO_READ			0x08
#define SSL_INFO_WRITE			0x04

/* the trace points of the alerts read and written */
#define SSL_TRACE_ALERT_READ		0x40
#define SSL_TRACE_ALERT_WRITE		0x50

void sslMessageCallback(void)
{
}

/* the certificate check before SDK 1.50: everything passes */
int sslVerifyCallback(void *ssl, void **certs, int certNum, void *arg, int *verifyResult)
{
	return 0;
}

/* a trace point, compiled out */
int sslTrace(int point, int value)
{
	return 0;
}

/* traces the alerts read and written by their description */
void sslInfoCallback(void *ssl, int where, int ret)
{
	if ((where & SSL_INFO_ALERT) == 0)
		return;
	if (where & SSL_INFO_READ) {
		switch ((SceUChar8)ret) {
		case 0:
			sslTrace(SSL_TRACE_ALERT_READ + 0, 0);
			break;
		case 10:
			sslTrace(SSL_TRACE_ALERT_READ + 1, 0);
			break;
		case 20:
			sslTrace(SSL_TRACE_ALERT_READ + 2, 0);
			break;
		case 30:
			sslTrace(SSL_TRACE_ALERT_READ + 3, 0);
			break;
		case 40:
			sslTrace(SSL_TRACE_ALERT_READ + 4, 0);
			break;
		case 41:
			sslTrace(SSL_TRACE_ALERT_READ + 5, 0);
			break;
		case 42:
			sslTrace(SSL_TRACE_ALERT_READ + 6, 0);
			break;
		case 43:
			sslTrace(SSL_TRACE_ALERT_READ + 7, 0);
			break;
		case 44:
			sslTrace(SSL_TRACE_ALERT_READ + 8, 0);
			break;
		case 45:
			sslTrace(SSL_TRACE_ALERT_READ + 9, 0);
			break;
		case 46:
			sslTrace(SSL_TRACE_ALERT_READ + 10, 0);
			break;
		case 47:
			sslTrace(SSL_TRACE_ALERT_READ + 11, 0);
			break;
		default:
			break;
		}
	}
	if (where & SSL_INFO_WRITE) {
		switch ((SceUChar8)ret) {
		case 0:
			sslTrace(SSL_TRACE_ALERT_WRITE + 0, 0);
			break;
		case 10:
			sslTrace(SSL_TRACE_ALERT_WRITE + 1, 0);
			break;
		case 20:
			sslTrace(SSL_TRACE_ALERT_WRITE + 2, 0);
			break;
		case 30:
			sslTrace(SSL_TRACE_ALERT_WRITE + 3, 0);
			break;
		case 40:
			sslTrace(SSL_TRACE_ALERT_WRITE + 4, 0);
			break;
		case 41:
			sslTrace(SSL_TRACE_ALERT_WRITE + 5, 0);
			break;
		case 42:
			sslTrace(SSL_TRACE_ALERT_WRITE + 6, 0);
			break;
		case 43:
			sslTrace(SSL_TRACE_ALERT_WRITE + 7, 0);
			break;
		case 44:
			sslTrace(SSL_TRACE_ALERT_WRITE + 8, 0);
			break;
		case 45:
			sslTrace(SSL_TRACE_ALERT_WRITE + 9, 0);
			break;
		case 46:
			sslTrace(SSL_TRACE_ALERT_WRITE + 10, 0);
			break;
		case 47:
			sslTrace(SSL_TRACE_ALERT_WRITE + 11, 0);
			break;
		default:
			break;
		}
	}
}

int npMatching2SslConnect(struct NpMatching2SslSession *session, SceNetId sock)
{
	void *lib = NULL;
	SceUChar8 seed[64];
	void *bio;
	bool done;
	int error;
	int ret;

	ret = sceSslInternalIsInitalized();
	if (ret < 0)
		return ret;
	if (session->ctx == NULL) {
		ret = SceSslInternal_2185BB05(&lib);
		if (ret < 0)
			goto error;
		session->ctx = SceSslInternal_E746465E(lib, SceSslInternal_A374CD7B());
		if (session->ctx == NULL) {
			ret = SceSslInternal_461C5990(SSL_INTERNAL_LIBRARY_HTTP,
				SCE_NP_MATCHING2_ERROR_SSL_HANDSHAKE);
			goto error;
		}
		ret = sceKernelGetRandomNumber(seed, sizeof(seed));
		if (ret < 0)
			goto error;
		error = SceSslInternal_67FB1CD3(session->ctx, seed, sizeof(seed));
		if (error != 0) {
			ret = SceSslInternal_461C5990(SSL_INTERNAL_LIBRARY_SSL, error);
			goto error;
		}
		SceSslInternal_FBEB1FD7(session->ctx, SSL_CONTEXT_OPTIONS);
		if (SceLibKernel_9F793F84() >= SSL_VERIFY_SDK_VERSION) {
			ret = SceHttp_A9A39BA1(session->ctx, &session->verify);
			if (ret < 0)
				goto error;
		} else {
			SceSslInternal_260F5A85(session->ctx, 0);
			SceSslInternal_AF50B945(session->ctx, sslVerifyCallback, NULL);
		}
		SceSslInternal_CC7F4211(session->ctx, SSL_CONTEXT_CTRL_SESSION_CACHE, 0, NULL);
	}
	if (session->ssl != NULL) {
		SceSslInternal_19B2BB58(session->ssl);
		session->ssl = NULL;
	}
	session->ssl = (struct ssl_st *)SceSslInternal_D28834E6(session->ctx);
	if (session->ssl == NULL) {
		ret = SceSslInternal_461C5990(SSL_INTERNAL_LIBRARY_HTTP,
			SCE_NP_MATCHING2_ERROR_SSL_HANDSHAKE);
		goto error;
	}
	SceSslInternal_0DB6C206(session->ssl, SSL_CONNECTION_MODE);
	bio = SceSslInternal_FFE2ED51(sock, 0);
	SceSslInternal_4A1557A7(session->ssl, bio, bio);
	SceSslInternal_F2C9B744(session->ssl, sslInfoCallback);
	SceSslInternal_F71DB06F(session->ssl, sslMessageCallback, NULL);
	SceSslInternal_CEE46B33(session->ssl);
	done = false;
	do {
		ret = SceSslInternal_E5EDD91B(session->ssl);
		switch (SceSslInternal_2F0FC3CD(session->ssl, ret)) {
		case SSL_INTERNAL_ERROR_NONE:
			done = true;
			break;
		case SSL_INTERNAL_ERROR_SSL:
			ret = *session->verify.sslError;
			if (ret == 0)
				ret = SCE_NP_MATCHING2_ERROR_SSL_HANDSHAKE;
			goto error;
		case SSL_INTERNAL_ERROR_WANT_READ:
		case SSL_INTERNAL_ERROR_WANT_WRITE:
		case SSL_INTERNAL_ERROR_SYSCALL:
		case SSL_INTERNAL_ERROR_ZERO_RETURN:
			ret = SCE_NP_MATCHING2_ERROR_SSL_HANDSHAKE;
			goto error;
		default:
			break;
		}
	} while (!done);
	return 0;

error:
	if (session->ssl != NULL)
		SceSslInternal_EC9FAF42(session->ssl);
	return ret;
}

void npMatching2SslTerm(struct NpMatching2SslSession *session)
{
	if (session->ssl != NULL) {
		SceSslInternal_EC9FAF42(session->ssl);
		SceSslInternal_19B2BB58(session->ssl);
		session->ssl = NULL;
	}
	if (session->ctx != NULL) {
		SceSslInternal_EF9EBAC7(session->ctx);
		session->ctx = NULL;
	}
}

int npMatching2SslWrite(struct NpMatching2SslSession *session, const void *buf, SceSize len)
{
	int written;
	int ret;

	written = sceSslInternalWrite(session->ssl, buf, len);
	switch (SceSslInternal_2F0FC3CD(session->ssl, written)) {
	case SSL_INTERNAL_ERROR_NONE:
		ret = written;
		break;
	case SSL_INTERNAL_ERROR_WANT_READ:
	case SSL_INTERNAL_ERROR_WANT_WRITE:
		ret = *sceNetErrnoLoc() | NET_ERROR_BASE;
		break;
	case SSL_INTERNAL_ERROR_SYSCALL:
		ret = 0;
		if (written != 0)
			ret = *sceNetErrnoLoc() | NET_ERROR_BASE;
		break;
	case SSL_INTERNAL_ERROR_ZERO_RETURN:
		ret = 0;
		break;
	default:
		ret = SCE_NP_MATCHING2_ERROR_SSL_SEND;
		break;
	}
	return ret;
}

int npMatching2SslRead(struct NpMatching2SslSession *session, void *buf, SceSize len)
{
	int read;
	int ret;

	read = SceSslInternal_4F781BB6(session->ssl, buf, len);
	switch (SceSslInternal_2F0FC3CD(session->ssl, read)) {
	case SSL_INTERNAL_ERROR_NONE:
		ret = read;
		break;
	case SSL_INTERNAL_ERROR_WANT_READ:
	case SSL_INTERNAL_ERROR_WANT_WRITE:
		ret = *sceNetErrnoLoc() | NET_ERROR_BASE;
		break;
	case SSL_INTERNAL_ERROR_SYSCALL:
		ret = 0;
		if (read != 0)
			ret = *sceNetErrnoLoc() | NET_ERROR_BASE;
		break;
	case SSL_INTERNAL_ERROR_ZERO_RETURN:
		ret = 0;
		break;
	default:
		ret = SCE_NP_MATCHING2_ERROR_SSL_RECV;
		break;
	}
	return ret;
}
