#include <manx/NetworkProfile.h>
#include <stdlib.h>
#include <string.h>

extern "C" char *ScePsp2Compat_730294FE(char *dst, const char *src, size_t size)
{
	memset(dst, 0, size);
	return strncpy(dst, src, size - 1);
}

namespace Manx {

NetworkProfileImplBase *NetworkProfileImplBase::s_instance = 0;

NetworkProfileImplBase::NetworkProfileImplBase()
	: m_sslVerifyVersion(1)
	, m_followLocation(1)
	, m_maxRedirs(20)
	, m_connectTimeout(-17)
	, m_dnsCacheTimeout(300)
	, m_cookieEnabled(true)
	, m_proxyEnabled(false)
	, m_useIFilterProxy(false)
	, m_caCertData(0)
	, m_caCertCapacity(0)
	, m_caCertSize(0)
	, m_proxyType(0)
	, m_maxHttpConnPerHost(6)
	, m_maxTotalConnections(-1)
{
	memset(m_sslCipherList, 0, sizeof(m_sslCipherList));
	strncpy(m_sslCipherList,
		"ECDHE-ECDSA-AES128-GCM-SHA256:ECDHE-ECDSA-AES256-SHA:ECDHE-ECDSA-AES128-SHA:ECDHE-ECDSA-AES128-SHA256:ECDHE-ECDSA-RC4-SHA:"
		"ECDHE-RSA-AES128-GCM-SHA256:ECDHE-RSA-AES256-SHA:ECDHE-RSA-AES128-SHA:ECDHE-RSA-RC4-SHA:"
		"ECDH-ECDSA-AES256-SHA:ECDH-ECDSA-AES128-SHA:ECDH-ECDSA-DES-CBC3-SHA:"
		"DHE-RSA-AES256-SHA:DHE-RSA-AES128-SHA:"
		"AES256-SHA256:AES256-SHA:AES128-SHA256:AES128-SHA :DES-CBC3-SHA:RC4-SHA:RC4-MD5:DHE-DSS-DES-CBC3-SHA",
		sizeof(m_sslCipherList) - 1);

	memset(m_cookieFilename, 0, sizeof(m_cookieFilename));
	strncpy(m_cookieFilename, "savedata0:Cookie.jar.pad", sizeof(m_cookieFilename) - 1);

	memset(m_encoding, 0, sizeof(m_encoding));
	strncpy(m_encoding, "gzip,deflate", sizeof(m_encoding) - 1);

	memset(m_noProxy, 0, sizeof(m_noProxy));
	strncpy(m_noProxy, "", sizeof(m_noProxy) - 1);

	memset(m_serverCertPath, 0, sizeof(m_serverCertPath));
	memset(m_clientCertPath, 0, sizeof(m_clientCertPath));
	memset(m_clientKeyPath, 0, sizeof(m_clientKeyPath));
	memset(m_clientKeyPass, 0, sizeof(m_clientKeyPass));
	memset(m_userPass, 0, sizeof(m_userPass));
	memset(m_iFilterProxy, 0, sizeof(m_iFilterProxy));
	memset(m_proxy, 0, sizeof(m_proxy));
}

NetworkProfileImplBase::~NetworkProfileImplBase()
{
	if (m_caCertData != 0) {
		free(m_caCertData);
		m_caCertCapacity = 0;
		m_caCertSize = 0;
	}
}

void NetworkProfileImplBase::set(SettingOptType prop, long value)
{
	switch (prop) {
	case NetPropsSslVerifyVersion:
		if (value >= 0 && value <= 1)
			m_sslVerifyVersion = value;
		break;
	case NetPropsFollowLocation:
		if (value >= 0 && value <= 1)
			m_followLocation = value;
		break;
	case NetPropsMaxRedirs:
		if (value == 0)
			m_followLocation = 0;
		if (value >= 0)
			m_maxRedirs = value;
		break;
	case NetPropsConnectTimeout:
		m_connectTimeout = value;
		break;
	case NetPropsDnsCacheTimeout:
		if (value >= -1)
			m_dnsCacheTimeout = value;
		break;
	case NetPropsSslVerifyPeer:
		if (value >= 0 && value <= 1)
			m_sslVerifyPeer = value;
		break;
	case NetPropsSslVerifyHost:
		if (value == 2)
			m_sslVerifyHost = 2;
		break;
	case NetPropsProxyType:
		if (value >= 0 && value <= 7)
			m_proxyType = value;
		break;
	case NetPropsKeepAlive:
		if (value == 0 || value == 1)
			m_cookieEnabled = (value != 0);
		break;
	case NetPropsMaximumHTTPConnectionCountPerHost:
		if (value > 0 || value <= 16)
			m_maxHttpConnPerHost = value;
		break;
	case NetPropsMaxTotalConnections:
		m_maxTotalConnections = value;
		break;
	default:
		break;
	}
}

void NetworkProfileImplBase::set(SettingOptType prop, const char *value, size_t len)
{
	if (len > 1023)
		len = 1023;
	switch (prop) {
	case NetPropsSslCipherList:
		strncpy(m_sslCipherList, value, len);
		break;
	case NetPropsCookieFilename:
		strncpy(m_cookieFilename, value, len);
		break;
	case NetPropsEncoding:
		strncpy(m_encoding, value, len);
		break;
	case NetPropsServerCertPath:
		strncpy(m_serverCertPath, value, len);
		break;
	case NetPropsClientCertPath:
		strncpy(m_clientCertPath, value, len);
		break;
	case NetPropsClientKeyPath:
		strncpy(m_clientKeyPath, value, len);
		break;
	case NetPropsClientKeyPass:
		strncpy(m_clientKeyPass, value, len);
		break;
	case NetPropsUserPass:
		strncpy(m_userPass, value, len);
		break;
	case NetPropsProxy:
		if (m_useIFilterProxy == 1)
			strncpy(m_iFilterProxy, value, len);
		else
			strncpy(m_proxy, value, len);
		break;
	case NetPropsNoProxy:
		strncpy(m_noProxy, value, len);
		break;
	default:
		break;
	}
}

int NetworkProfileImplBase::get(SettingOptType prop)
{
	int value = -1;
	switch (prop) {
	case NetPropsSslVerifyVersion:
		value = m_sslVerifyVersion;
		break;
	case NetPropsFollowLocation:
		value = m_followLocation;
		break;
	case NetPropsMaxRedirs:
		value = m_maxRedirs;
		break;
	case NetPropsConnectTimeout:
		value = m_connectTimeout;
		break;
	case NetPropsDnsCacheTimeout:
		value = m_dnsCacheTimeout;
		break;
	case NetPropsSslVerifyPeer:
		value = m_sslVerifyPeer;
		break;
	case NetPropsSslVerifyHost:
		value = m_sslVerifyHost;
		break;
	case NetPropsProxyType:
		value = m_proxyType;
		break;
	case NetPropsKeepAlive:
		value = m_cookieEnabled;
		break;
	case NetPropsMaximumHTTPConnectionCountPerHost:
		value = m_maxHttpConnPerHost;
		break;
	case NetPropsMaxTotalConnections:
		value = m_maxTotalConnections;
		break;
	default:
		break;
	}
	return value;
}

const char *NetworkProfileImplBase::getString(SettingOptType prop)
{
	switch (prop) {
	case NetPropsSslCipherList:
		return m_sslCipherList;
	case NetPropsCookieFilename:
		return m_cookieFilename;
	case NetPropsEncoding:
		return m_encoding;
	case NetPropsServerCertPath:
		return m_serverCertPath;
	case NetPropsClientCertPath:
		return m_clientCertPath;
	case NetPropsClientKeyPath:
		return m_clientKeyPath;
	case NetPropsClientKeyPass:
		return m_clientKeyPass;
	case NetPropsUserPass:
		return m_userPass;
	case NetPropsProxy:
		return (m_useIFilterProxy == 1) ? m_iFilterProxy : m_proxy;
	case NetPropsNoProxy:
		return m_noProxy;
	default:
		return 0;
	}
}

int NetworkProfileImplBase::get(SettingOptType prop, char *buf, size_t len)
{
	if (buf == 0)
		return -1;
	const char *str = getString(prop);
	if (str == 0)
		return -1;
	memset(buf, 0, len);
	strncpy(buf, str, len - 1);
	return 0;
}

int NetworkProfileImplBase::get(SettingOptType prop, void **data, int *size)
{
	if (prop != NetPropsCaCertMemory)
		return -1;
	if (data == 0 || size == 0)
		return -1;
	*data = m_caCertData;
	*size = m_caCertSize;
	return 0;
}

void NetworkProfileImplBase::destroy()
{
	if (s_instance != 0)
		delete s_instance;
}

} // namespace Manx
