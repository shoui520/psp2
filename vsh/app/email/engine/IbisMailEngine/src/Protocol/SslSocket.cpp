#include "SslSocket.h"
#include "../IbisMailEngine/PRXMain.h"
#include <kernel/threadmgr.h>
#include <net/errno.h>
#include <libhttp/httpinternal.h>

extern "C" {
#include <ssl/mes3.2.1/include/sslinternal.h>
int SceHttp_A4CF892E(void *sslCtx, void *arg);
}

#define EMAIL_SSL_OPTIONS		0x22001FFBu
#define EMAIL_SSL_MODE			0x40000
#define EMAIL_SSL_CTRL_SESSION_CACHE	44

#define EMAIL_SSL_INFO_READ		0x04
#define EMAIL_SSL_INFO_WRITE		0x08
#define EMAIL_SSL_INFO_ALERT		0x4000

void *IbisSslSocket::SslAlloc(void *, size_t size)
{
	return emailMalloc(size);
}

void *IbisSslSocket::SslRealloc(void *, void *ptr, size_t size)
{
	return emailRealloc(ptr, size);
}

void IbisSslSocket::SslFree(void *, void *ptr)
{
	emailFree(ptr);
}

void IbisSslSocket::SslInfoCallback(void *, int where, int ret)
{
	if ((where & EMAIL_SSL_INFO_ALERT) == 0)
		return;
	if ((where & EMAIL_SSL_INFO_WRITE) != 0) {
		switch (static_cast<SceUChar8>(ret)) {
		case 0: break;
		case 10: break;
		case 20: break;
		case 30: break;
		case 40: break;
		case 41: break;
		case 42: break;
		case 43: break;
		case 44: break;
		case 45: break;
		case 46: break;
		case 47: break;
		default: break;
		}
	}
	if ((where & EMAIL_SSL_INFO_READ) != 0) {
		switch (static_cast<SceUChar8>(ret)) {
		case 0: break;
		case 10: break;
		case 20: break;
		case 30: break;
		case 40: break;
		case 41: break;
		case 42: break;
		case 43: break;
		case 44: break;
		case 45: break;
		case 46: break;
		case 47: break;
		default: break;
		}
	}
}

void IbisSslSocket::SslMessageCallback()
{
}

IbisSslSocket::IbisSslSocket(SocketEventListener *listener)
	: IbisSocket(listener)
{
	m_ssl = new SslSessionState();
	if (m_ssl)
		email_memset(m_ssl, 0, sizeof(m_ssl->ssl));
	m_rng = new SceSfmt19937Context();
	if (m_rng)
		email_memset(m_rng, 0, sizeof(m_rng->idx));
}

int IbisSslSocket::Close()
{
	IbisScopedLock lock(m_mutex);
	if (sceSslInternalIsInitalized() < 0)
		return 0;

	SslSessionState *state = m_ssl;
	if (state->ctx) {
		SceHttp_A4CF892E(state->ctx, NULL);
		if (state->verify) {
			emailFree(state->verify);
			state->verify = NULL;
		}
	}
	if (state->ssl) {
		SceSslInternal_EC9FAF42(state->ssl);
		SceSslInternal_19B2BB58(state->ssl);
		state->ssl = NULL;
	}
	if (state->ctx) {
		SceSslInternal_EF9EBAC7(state->ctx);
		state->ctx = NULL;
	}
	CloseInternal();
	return 0;
}

IbisSslSocket::~IbisSslSocket()
{
	Close();
	if (m_rng) {
		delete m_rng;
		m_rng = NULL;
	}
	if (m_ssl) {
		delete m_ssl;
		m_ssl = NULL;
	}
}

__attribute__((noinline)) int IbisSslSocket::Handshake(int flags)
{
	void *lib = NULL;
	SslSessionState *state = m_ssl;

	int err = sceSslInternalIsInitalized();
	if (err < 0)
		return err;

	if (!state->ctx) {
		sceSfmt19937InitGenRand(m_rng, static_cast<SceUInt32>(sceKernelGetProcessId()));
		err = SceSslInternal_2185BB05(&lib);
		if (err < 0)
			goto cleanup;

		state->ctx = SceSslInternal_E746465E(lib, SceSslInternal_A374CD7B());
		SceUInt32 seed[780];
		err = sceSfmt19937FillArray32(m_rng, seed, 780);
		if (err < 0)
			goto cleanup;

		int seedErr = SceSslInternal_67FB1CD3(state->ctx, seed, sizeof(seed));
		if (seedErr != 0) {
			err = SceSslInternal_461C5990(SSL_INTERNAL_LIBRARY_SSL, seedErr);
			goto cleanup;
		}

		SceSslInternal_FBEB1FD7(state->ctx, EMAIL_SSL_OPTIONS);

		state->verify = static_cast<SslVerifyContext *>(emailMalloc(sizeof(SslVerifyContext)));
		if (!state->verify) {
			err = static_cast<int>(0x80106A04u);
			goto cleanup;
		}

		const char *hostStr = m_host->GetString();
		state->verify->flags = flags;
		state->verify->host = hostStr;
		state->verify->outError = &state->lastError;
		state->verify->outVerifyResult = &state->verifyResult;
		state->verify->userArg = NULL;
		state->verify->verifyCb = NULL;
		state->verify->alloc = SslAlloc;
		state->verify->realloc = SslRealloc;
		state->verify->free = SslFree;
		state->verify->allocArg = NULL;
		state->lastError = static_cast<int>(0x80106A15u);

		err = SceHttp_A9A39BA1(state->ctx, state->verify);
		if (err < 0)
			goto cleanup;

		SceSslInternal_CC7F4211(state->ctx, EMAIL_SSL_CTRL_SESSION_CACHE, 0, NULL);
	}

	if (state->ssl) {
		SceSslInternal_19B2BB58(state->ssl);
		state->ssl = NULL;
	}

	state->ssl = static_cast<struct ssl_st *>(SceSslInternal_D28834E6(state->ctx));
	if (!state->ssl) {
		err = static_cast<int>(0x80106A04u);
		goto cleanup;
	}

	SceSslInternal_0DB6C206(state->ssl, EMAIL_SSL_MODE);
	{
		void *bio = SceSslInternal_FFE2ED51(m_socket, 0);
		SceSslInternal_4A1557A7(state->ssl, bio, bio);
	}
	SceSslInternal_F2C9B744(state->ssl, SslInfoCallback);
	SceSslInternal_F71DB06F(state->ssl, SslMessageCallback, NULL);
	SceSslInternal_CEE46B33(state->ssl);

	{
		int connRes = SceSslInternal_E5EDD91B(state->ssl);
		int sslErr = SceSslInternal_2F0FC3CD(state->ssl, connRes);
		switch (sslErr) {
		case SSL_INTERNAL_ERROR_NONE:
			return 0;
		case SSL_INTERNAL_ERROR_SSL:
			err = state->lastError;
			if (err == 0)
				err = static_cast<int>(0x80106A15u);
			break;
		case SSL_INTERNAL_ERROR_WANT_READ:
		case SSL_INTERNAL_ERROR_WANT_WRITE:
		case SSL_INTERNAL_ERROR_SYSCALL:
		case SSL_INTERNAL_ERROR_ZERO_RETURN:
			if (*sceNetErrnoLoc() > 0) {
				err = static_cast<int>(static_cast<unsigned int>(*sceNetErrnoLoc()) | 0x80410100u);
			} else if (*sceNetErrnoLoc() == 0) {
				err = state->lastError;
			} else {
				err = static_cast<int>(0x80106A15u);
			}
			break;
		default:
			err = static_cast<int>(0x80106A15u);
			break;
		}
	}

cleanup:
	if (state->ctx) {
		SceHttp_A4CF892E(state->ctx, NULL);
		if (state->verify) {
			emailFree(state->verify);
			state->verify = NULL;
		}
	}
	if (state->ssl) {
		SceSslInternal_EC9FAF42(state->ssl);
		SceSslInternal_19B2BB58(state->ssl);
		state->ssl = NULL;
	}
	if (state->ctx) {
		SceSslInternal_EF9EBAC7(state->ctx);
		state->ctx = NULL;
	}
	return err;
}

int IbisSslSocket::StartTls()
{
	IbisScopedLock lock(m_mutex);
	email_memset(m_ssl, 0, sizeof(m_ssl->ssl));
	return Handshake(101);
}

__attribute__((noinline)) int IbisSslSocket::TranslateSslError(SslSessionState *state, int ioResult)
{
	int res = 0;
	switch (SceSslInternal_2F0FC3CD(state->ssl, ioResult)) {
	case SSL_INTERNAL_ERROR_NONE:
		res = ioResult;
		break;
	case SSL_INTERNAL_ERROR_SSL:
		res = static_cast<int>(0x80106A1Cu);
		break;
	case SSL_INTERNAL_ERROR_WANT_READ:
		res = static_cast<int>(static_cast<unsigned int>(*sceNetErrnoLoc()) | 0x80410100u);
		break;
	case SSL_INTERNAL_ERROR_WANT_WRITE:
		res = static_cast<int>(static_cast<unsigned int>(*sceNetErrnoLoc()) | 0x80410100u);
		break;
	case SSL_INTERNAL_ERROR_SYSCALL:
		if (ioResult != 0)
			res = static_cast<int>(static_cast<unsigned int>(*sceNetErrnoLoc()) | 0x80410100u);
		break;
	case SSL_INTERNAL_ERROR_ZERO_RETURN:
		break;
	default:
		break;
	}
	return res;
}

int IbisSslSocket::Recv(char *buffer, int offset, unsigned int length)
{
	SslSessionState *state = m_ssl;
	int err = sceSslInternalIsInitalized();
	if (err < 0)
		return err;
	if (!state || !state->ssl)
		return static_cast<int>(0x80106A10u);
	int n = SceSslInternal_4F781BB6(state->ssl, buffer + offset, static_cast<int>(length));
	return TranslateSslError(state, n);
}

int IbisSslSocket::Send(const char *buffer, int offset, unsigned int length)
{
	SslSessionState *state = m_ssl;
	int err = sceSslInternalIsInitalized();
	if (err < 0)
		return err;
	int n = sceSslInternalWrite(state->ssl, buffer + offset, static_cast<int>(length));
	int res = TranslateSslError(state, n);
	m_lastWasSend = true;
	return res;
}
