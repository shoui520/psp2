#pragma once

#include "Socket.h"

extern "C" {
#include <libsfmt19937.h>
}

struct SslVerifyContext {
	int flags;
	const char *host;
	int *outError;
	int *outVerifyResult;
	void *userArg;
	void *verifyCb;
	void *(*alloc)(void *, size_t);
	void *(*realloc)(void *, void *, size_t);
	void (*free)(void *, void *);
	void *allocArg;
};

struct ssl_st;

struct SslSessionState {
	struct ssl_st *ssl;
	void *ctx;
	SslVerifyContext *verify;
	int lastError;
	int verifyResult;
};

class IbisSslSocket : public IbisSocket {
public:
	explicit IbisSslSocket(SocketEventListener *listener);
	virtual ~IbisSslSocket();

	virtual int Close();
	virtual int Recv(char *buffer, int offset, unsigned int length);
	virtual int Send(const char *buffer, int offset, unsigned int length);

	int StartTls();
	int Handshake(int flags);

private:
	static void *SslAlloc(void *arg, size_t size);
	static void *SslRealloc(void *arg, void *ptr, size_t size);
	static void SslFree(void *arg, void *ptr);
	static void SslInfoCallback(void *ssl, int where, int ret);
	static void SslMessageCallback();
	static int TranslateSslError(SslSessionState *state, int ioResult);

	SslSessionState *m_ssl;
	SceSfmt19937Context *m_rng;
};
