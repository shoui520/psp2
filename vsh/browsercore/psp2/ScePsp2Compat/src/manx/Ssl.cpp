#include <manx/Ssl.h>
#include <manx/Mutex.h>
#include <manx/NetworkProfile.h>
#include <manx/X509.h>
#include <manx/util.h>

#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <openssl/bio.h>
#include <openssl/buffer.h>
#include <openssl/crypto.h>
#include <openssl/pem.h>
#include <openssl/ssl.h>
#include <openssl/x509.h>
#include <openssl/x509v3.h>

namespace Manx {
namespace Ssl {

void (*SslContext::postNotifyOriginFrame)(void *) = 0;

static Mutex *s_locks = 0;
static long *s_lockCounts = 0;

static void lockingCallback(int mode, int type, const char *file, int line);
static int addLockCallback(int *num, int amount, int type, const char *file, int line);
static int verifyCallbackForWebSocket(X509_STORE_CTX *ctx, void *arg);
static int verifyCallback(X509_STORE_CTX *ctx, void *arg);
static void infoCallbackForWebSocket(const SSL *ssl, int where, int ret);
static void infoCallback(const SSL *ssl, int where, int ret);

SslContext::SslContext()
	: m_isMainResource(false)
	, m_chainForJSExt(0)
	, m_chainForBadCertNotify(0)
	, m_sslError(0)
	, m_validHost(false)
	, m_syncReq(false)
	, m_host(0)
	, m_pems(0)
	, m_pemlen(0)
	, m_confirm(false)
	, m_userData(0)
{
}

SslContext::~SslContext()
{
	if (m_chainForBadCertNotify) {
		delete m_chainForBadCertNotify;
		m_chainForBadCertNotify = 0;
	}
	if (m_pems) {
		for (int i = 0; i < m_pemlen; ++i)
			free(m_pems[i]);
		free(m_pems);
	}
}

void initialize()
{
	CRYPTO_set_mem_functions(malloc, realloc, free);
	s_locks = new Mutex[CRYPTO_num_locks()];
	s_lockCounts = new long[CRYPTO_num_locks()];
	for (int i = 0; i < CRYPTO_num_locks(); ++i)
		s_lockCounts[i] = 0;
	CRYPTO_set_locking_callback(lockingCallback);
	CRYPTO_set_add_lock_callback(addLockCallback);
}

void finalize()
{
	CRYPTO_set_add_lock_callback(0);
	CRYPTO_set_locking_callback(0);
	delete[] s_lockCounts;
	delete[] s_locks;
	s_lockCounts = 0;
	s_locks = 0;
}

void loadRootCerts(SSL_CTX *ctx)
{
	void *certBuf = 0;
	int certSize = 0;
	if (NetworkProfile::get(NetPropsCaCertMemory, &certBuf, &certSize) == 0) {
		BIO *bio = BIO_new_mem_buf(certBuf, certSize);
		X509 *cert = 0;
		while ((cert = PEM_read_bio_X509(bio, 0, 0, 0)) != 0) {
			if (!X509_STORE_add_cert(ctx->cert_store, cert))
				break;
			X509_free(cert);
		}
		if (cert)
			X509_free(cert);
		if (bio)
			BIO_free(bio);
	}
}

void extractCertPems(X509_STORE_CTX *ctx, SslContext *sslCtx)
{
	sslCtx->m_pemlen = 0;
	STACK_OF(X509) *chain = X509_STORE_CTX_get_chain(ctx);
	if (!chain)
		return;
	int count = sk_X509_num(chain);
	if (count <= 0)
		return;
	BIO *bio = BIO_new(BIO_s_mem());
	char **pems = static_cast<char **>(malloc(sizeof(char *) * count));
	if (pems && bio) {
		bool ok = true;
		for (int i = 0; i < count; ++i) {
			X509 *cert = sk_X509_value(chain, count - 1 - i);
			if (!cert) {
				ok = false;
				break;
			}
			BIO_reset(bio);
			if (PEM_write_bio_X509(bio, cert)) {
				BUF_MEM *mem = 0;
				BIO_get_mem_ptr(bio, &mem);
				if (mem->length != 0) {
					pems[i] = static_cast<char *>(malloc(mem->length + 1));
					if (pems[i]) {
						memset(pems[i], 0, mem->length + 1);
						memcpy(pems[i], mem->data, mem->length);
					}
				}
			}
		}
		if (ok) {
			BIO_free(bio);
			sslCtx->m_pems = pems;
			sslCtx->m_pemlen = count;
			return;
		}
	}
	if (bio)
		BIO_free(bio);
	if (pems) {
		for (int i = 0; i < count; ++i) {
			if (pems[i])
				free(pems[i]);
		}
		free(pems);
	}
}

void sslctxfunForWebSocket(void *sslctx, void *param)
{
	SSL_CTX *ctx = static_cast<SSL_CTX *>(sslctx);
	loadRootCerts(ctx);
	SSL_CTX_set_quiet_shutdown(ctx, 1);
	SSL_CTX_set_mode(ctx, SSL_MODE_AUTO_RETRY);
	SSL_CTX_set_info_callback(ctx, infoCallbackForWebSocket);
	SSL_CTX_set_ex_data(ctx, 0, param);
	SSL_CTX_set_cert_verify_callback(ctx, verifyCallbackForWebSocket, param);
}

void sslctxfun(void *sslctx, void *param)
{
	SSL_CTX *ctx = static_cast<SSL_CTX *>(sslctx);
	loadRootCerts(ctx);
	SSL_CTX_set_quiet_shutdown(ctx, 1);
	SSL_CTX_set_mode(ctx, SSL_MODE_AUTO_RETRY);
	SSL_CTX_set_info_callback(ctx, infoCallback);
	SSL_CTX_set_ex_data(ctx, 0, param);
	SSL_CTX_set_cert_verify_callback(ctx, verifyCallback, param);
}

static char toUpperAscii(char c)
{
	if (c >= 'a' && c <= 'z')
		return static_cast<char>(c - ('a' - 'A'));
	return c;
}

static int strCaseEqual(const char *a, const char *b)
{
	while (*a != '\0' && *b != '\0') {
		if (toUpperAscii(*a) != toUpperAscii(*b))
			break;
		++a;
		++b;
	}
	return toUpperAscii(*a) == toUpperAscii(*b) ? 1 : 0;
}

static bool wildcardMatch(const char *host, const char *pattern)
{
	while (true) {
		char c = *pattern++;
		if (c == '\0')
			return *host == '\0';
		if (c == '*') {
			if (*pattern == '\0')
				return true;
			while (*host != '\0') {
				if (wildcardMatch(host++, pattern))
					return true;
			}
			return false;
		}
		if (toUpperAscii(c) != toUpperAscii(*host++))
			return false;
	}
}

static int parseIPv4(const char *src, unsigned char *dst)
{
	static const char digits[] = "0123456789";
	int sawDigit = 0;
	int octets = 0;
	unsigned char tmp[4];
	unsigned char *tp = tmp;
	*tp = 0;
	int ch;
	while ((ch = *src++) != '\0') {
		const char *pch = strchr(digits, ch);
		if (pch) {
			unsigned int val = static_cast<unsigned int>(*tp) * 10 + static_cast<unsigned int>(pch - digits);
			if ((sawDigit && *tp == 0) || val > 255)
				return 0;
			*tp = static_cast<unsigned char>(val);
			if (!sawDigit) {
				if (++octets > 4)
					return 0;
				sawDigit = 1;
			}
		} else if (ch == '.' && sawDigit) {
			if (octets == 4)
				return 0;
			*++tp = 0;
			sawDigit = 0;
		} else {
			return 0;
		}
	}
	if (octets < 4)
		return 0;
	memcpy(dst, tmp, 4);
	return 1;
}

static bool hostMatchesPattern(const char *host, const char *pattern)
{
	if (!pattern || !*pattern || !host || !*host)
		return false;
	return strCaseEqual(host, pattern) || wildcardMatch(host, pattern);
}

static void verifyHostname(X509 *cert, const char *host, SslContext *ctx)
{
	unsigned char ipAddr[4];
	int targetType = GEN_DNS;
	size_t addrSize = 0;
	if (parseIPv4(host, ipAddr)) {
		addrSize = 4;
		targetType = GEN_IPADD;
	}

	char commonName[256];
	memset(commonName, 0, sizeof(commonName));
	X509_NAME *subj = X509_get_subject_name(cert);
	if (subj && X509_NAME_get_text_by_NID(subj, NID_commonName, commonName, sizeof(commonName)) != -1
		&& strCaseEqual(host, commonName)) {
		ctx->m_validHost = true;
		return;
	}

	int matched = -1;
	STACK_OF(GENERAL_NAME) *altnames = static_cast<STACK_OF(GENERAL_NAME) *>(
		X509_get_ext_d2i(cert, NID_subject_alt_name, 0, 0));
	if (altnames) {
		int num = sk_GENERAL_NAME_num(altnames);
		for (int i = 0; i < num && matched != 1; ++i) {
			const GENERAL_NAME *check = sk_GENERAL_NAME_value(altnames, i);
			if (check->type == targetType) {
				const char *altptr = reinterpret_cast<const char *>(ASN1_STRING_data(check->d.ia5));
				size_t altlen = static_cast<size_t>(ASN1_STRING_length(check->d.ia5));
				switch (targetType) {
				case GEN_DNS:
					matched = (altlen == strlen(altptr) && hostMatchesPattern(host, altptr)) ? 1 : 0;
					break;
				case GEN_IPADD:
					matched = (altlen == addrSize && memcmp(altptr, ipAddr, altlen) == 0) ? 1 : 0;
					break;
				default:
					break;
				}
			}
		}
		GENERAL_NAMES_free(altnames);
		if (matched == 1) {
			ctx->m_validHost = true;
			return;
		}
		if (matched == 0) {
			ctx->m_validHost = false;
			return;
		}
	}

	int pos = -1;
	unsigned char *peerCN = reinterpret_cast<unsigned char *>(const_cast<char *>(""));
	X509_NAME *name = X509_get_subject_name(cert);
	if (name) {
		int next;
		while ((next = X509_NAME_get_index_by_NID(name, NID_commonName, pos)) >= 0)
			pos = next;
		if (pos >= 0) {
			X509_NAME_ENTRY *entry = X509_NAME_get_entry(name, pos);
			ASN1_STRING *str = X509_NAME_ENTRY_get_data(entry);
			if (str) {
				int utf8Len = ASN1_STRING_to_UTF8(&peerCN, str);
				if (peerCN && strlen(reinterpret_cast<const char *>(peerCN)) != static_cast<size_t>(utf8Len)) {
					OPENSSL_free(peerCN);
					ctx->m_validHost = false;
					return;
				}
			}
		}
	}
	if (peerCN != reinterpret_cast<const unsigned char *>("") && hostMatchesPattern(host, reinterpret_cast<const char *>(peerCN))) {
		OPENSSL_free(peerCN);
		ctx->m_validHost = true;
	}
}

static void lockingCallback(int mode, int type, const char *file, int line)
{
	(void)file;
	(void)line;
	if (mode & CRYPTO_LOCK) {
		s_locks[type].lock();
		s_lockCounts[type]++;
	} else if (mode & CRYPTO_UNLOCK) {
		s_locks[type].unlock();
	}
}

static int addLockCallback(int *num, int amount, int type, const char *file, int line)
{
	(void)type;
	(void)file;
	(void)line;
	return Manx::atomicAdd(num, amount);
}

static int verifyCallbackForWebSocket(X509_STORE_CTX *ctx, void *arg)
{
	(void)ctx;
	(void)arg;
	return 1;
}

static int verifyCallback(X509_STORE_CTX *ctx, void *arg)
{
	SslContext *sslCtx = static_cast<SslContext *>(arg);
	int verified = X509_verify_cert(ctx);
	int err = X509_STORE_CTX_get_error(ctx);
	const char *secureWeb = getenv("MANX_SECURE_WEB_PROCESS");
	if (secureWeb && strcmp(secureWeb, "1") == 0
		&& (err == X509_V_ERR_CERT_NOT_YET_VALID
			|| err == X509_V_ERR_CERT_HAS_EXPIRED
			|| err == X509_V_ERR_ERROR_IN_CERT_NOT_BEFORE_FIELD
			|| err == X509_V_ERR_ERROR_IN_CERT_NOT_AFTER_FIELD)) {
		verified = 1;
	}

	STACK_OF(X509) *chain = X509_STORE_CTX_get_chain(ctx);
	if (chain) {
		X509 *leaf = sk_X509_value(chain, 0);
		if (!leaf)
			return 0;
		verifyHostname(leaf, sslCtx->m_host, sslCtx);
	}

	if (verified == 1 && sslCtx->m_validHost) {
		if (sslCtx->m_isMainResource) {
			X509chain *xchain = new X509chain(ctx);
			if (xchain)
				sslCtx->m_chainForJSExt = xchain;
		}
	} else if (verified != 1 || !sslCtx->m_validHost) {
		if (!sslCtx->m_chainForBadCertNotify) {
			X509chain *xchain = new X509chain(ctx);
			if (xchain)
				sslCtx->m_chainForBadCertNotify = xchain;
		}
		if (sslCtx->m_validHost)
			sslCtx->m_sslError = err;
		else
			sslCtx->m_sslError = 100;
	}
	return 1;
}

static void infoCallbackForWebSocket(const SSL *ssl, int where, int ret)
{
	(void)ssl;
	(void)where;
	(void)ret;
}

static void infoCallback(const SSL *ssl, int where, int ret)
{
	(void)ret;
	if ((where & SSL_CB_HANDSHAKE_DONE) && ssl) {
		SSL_CTX *ctx = SSL_get_SSL_CTX(ssl);
		if (ctx) {
			SslContext *sslCtx = static_cast<SslContext *>(SSL_CTX_get_ex_data(ctx, 0));
			if (sslCtx && SslContext::postNotifyOriginFrame && !sslCtx->m_syncReq)
				SslContext::postNotifyOriginFrame(sslCtx);
		}
	}
}

} // namespace Ssl
} // namespace Manx
