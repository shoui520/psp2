#ifndef MANX_SSL_H
#define MANX_SSL_H

namespace Manx {

class X509chain;

namespace Ssl {

class SslContext {
public:
	SslContext();
	virtual ~SslContext();

	bool m_isMainResource;
	X509chain *m_chainForJSExt;
	X509chain *m_chainForBadCertNotify;
	int m_sslError;
	bool m_validHost;
	bool m_syncReq;
	char *m_host;
	char **m_pems;
	int m_pemlen;
	bool m_confirm;
	void *m_userData;

	static void (*postNotifyOriginFrame)(void *);
};

void initialize();
void finalize();
void sslctxfun(void *sslctx, void *param);
void sslctxfunForWebSocket(void *sslctx, void *param);

} // namespace Ssl
} // namespace Manx

#endif /* MANX_SSL_H */
