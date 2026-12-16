#ifndef MANX_NETWORK_PROFILE_H
#define MANX_NETWORK_PROFILE_H

#include <stddef.h>

#define MAX_COOKIE_JAR_FILE_SIZE (1024 * 1024)

namespace Manx {

enum HttpAuthType {
	HttpAuthNone = 0,
	HttpAuthBasic = 1,
	HttpAuthDigest = 2,
};

enum SettingOptType {
	NetPropsSslVerifyVersion = 0,
	NetPropsFollowLocation = 1,
	NetPropsMaxRedirs = 2,
	NetPropsConnectTimeout = 3,
	NetPropsDnsCacheTimeout = 4,
	NetPropsSslVerifyPeer = 5,
	NetPropsSslVerifyHost = 6,
	NetPropsSslCipherList = 7,
	NetPropsProxyType = 8,
	NetPropsCookieFilename = 9,
	NetPropsEncoding = 10,
	NetPropsCaCertMemory = 11,
	NetPropsServerCertPath = 12,
	NetPropsClientCertPath = 13,
	NetPropsClientKeyPath = 14,
	NetPropsClientKeyPass = 15,
	NetPropsUserPass = 16,
	NetPropsProxy = 17,
	NetPropsNoProxy = 18,
	NetPropsKeepAlive = 19,
	NetPropsMaximumHTTPConnectionCountPerHost = 20,
	NetPropsMaxTotalConnections = 21,
};

class NetworkProfileImplBase {
public:
	NetworkProfileImplBase();
	virtual ~NetworkProfileImplBase();

	virtual bool initCommon() { return false; }
	virtual bool initCookie() { return false; }
	virtual void finalize() {}
	virtual void initServerCerts() {}
	virtual bool initOptionA() { return true; }
	virtual bool initOptionB() { return true; }
	virtual bool initOptionC() { return true; }
	virtual void initProxyInfo() {}
	virtual void updateProxyInfo() {}
	virtual void netCtlCheck() {}
	virtual void setOnLineStateCallback(void (*)(bool)) {}
	virtual bool isOnLine() { return true; }
	virtual const char *ipAddress(bool) { return ""; }
	virtual bool mountUploadDir() { return false; }
	virtual bool unMountUploadDir() { return false; }
	virtual bool initNetworkEnv() { return false; }
	virtual void setIFilterHTTPProxy(bool, const char *, unsigned int, int, const char *, unsigned int, const char *, unsigned int) {}

	void set(SettingOptType prop, long value);
	void set(SettingOptType prop, const char *value, size_t len);
	int get(SettingOptType prop);
	const char *getString(SettingOptType prop);
	int get(SettingOptType prop, char *buf, size_t len);
	int get(SettingOptType prop, void **data, int *size);

	static NetworkProfileImplBase *shared();
	static void destroy();
	static NetworkProfileImplBase *s_instance;

	bool cookieEnabled() const { return m_cookieEnabled; }
	void setCookieEnabled(bool enabled) { m_cookieEnabled = enabled; }
	bool proxyEnabled() const { return m_proxyEnabled; }
	bool useIFilterProxy() const { return m_useIFilterProxy != 0; }

protected:
	int m_sslVerifyVersion;
	int m_followLocation;
	int m_maxRedirs;
	int m_connectTimeout;
	int m_dnsCacheTimeout;
	int m_sslVerifyPeer;
	int m_sslVerifyHost;
	char m_sslCipherList[1024];
	char m_cookieFilename[1024];
	bool m_cookieEnabled;
	bool m_proxyEnabled;
	unsigned char m_useIFilterProxy;
	char m_encoding[1024];
	void *m_caCertData;
	size_t m_caCertCapacity;
	int m_caCertSize;
	char m_serverCertPath[1024];
	char m_clientCertPath[1024];
	char m_clientKeyPath[1024];
	char m_clientKeyPass[1024];
	char m_userPass[1024];
	char m_iFilterProxy[1024];
	char m_proxy[1024];
	int m_proxyType;
	char m_noProxy[1024];
	int m_maxHttpConnPerHost;
	int m_maxTotalConnections;
};

class NetworkProfile {
public:
	static void initialize();
	static void finalize();
	static void updateProxyInfo();
	static void netCtlCheck();
	static bool proxyEnabled();
	static bool cookieEnabled();
	static void setCookieEnabled(bool enabled);
	static void set(SettingOptType prop, long value);
	static void set(SettingOptType prop, const char *value, size_t len);
	static void set(SettingOptType prop, const char *value);
	static int get(SettingOptType prop);
	static int get(SettingOptType prop, char *buf, size_t len);
	static int get(SettingOptType prop, void **data, int *size);
	static const char *getString(SettingOptType prop);
	static bool mountUploadDir();
	static bool unMountUploadDir();
	static void setIFilterHTTPProxy(bool enable, const char *host, unsigned int hostLen, int port,
		const char *user, unsigned int userLen, const char *pass, unsigned int passLen);
	static bool isOnLine();
	static void setOnLineStateCallback(void (*callback)(bool));
	static const char *ipAddress(bool refresh = false);
};

} // namespace Manx

#endif /* MANX_NETWORK_PROFILE_H */
