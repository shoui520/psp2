#include <manx/NetworkProfile.h>

#include <string.h>

namespace Manx {

void NetworkProfile::initialize()
{
	NetworkProfileImplBase::shared()->initServerCerts();
	NetworkProfileImplBase::shared()->initProxyInfo();
	NetworkProfileImplBase::shared()->initNetworkEnv();
}

void NetworkProfile::finalize()
{
	NetworkProfileImplBase::shared()->finalize();
}

void NetworkProfile::updateProxyInfo()
{
	NetworkProfileImplBase::shared()->updateProxyInfo();
}

void NetworkProfile::netCtlCheck()
{
	NetworkProfileImplBase::shared()->netCtlCheck();
}

bool NetworkProfile::proxyEnabled()
{
	return NetworkProfileImplBase::shared()->proxyEnabled()
		|| NetworkProfileImplBase::shared()->useIFilterProxy();
}

bool NetworkProfile::cookieEnabled()
{
	return NetworkProfileImplBase::shared()->cookieEnabled();
}

void NetworkProfile::setCookieEnabled(bool enabled)
{
	NetworkProfileImplBase::shared()->setCookieEnabled(enabled);
}

void NetworkProfile::set(SettingOptType prop, long value)
{
	NetworkProfileImplBase::shared()->set(prop, value);
}

void NetworkProfile::set(SettingOptType prop, const char *value, size_t len)
{
	NetworkProfileImplBase::shared()->set(prop, value, len);
}

void NetworkProfile::set(SettingOptType prop, const char *value)
{
	size_t len = strlen(value);
	NetworkProfileImplBase::shared()->set(prop, value, len);
}

int NetworkProfile::get(SettingOptType prop)
{
	return NetworkProfileImplBase::shared()->get(prop);
}

int NetworkProfile::get(SettingOptType prop, char *buf, size_t len)
{
	return NetworkProfileImplBase::shared()->get(prop, buf, len);
}

int NetworkProfile::get(SettingOptType prop, void **data, int *size)
{
	return NetworkProfileImplBase::shared()->get(prop, data, size);
}

const char *NetworkProfile::getString(SettingOptType prop)
{
	return NetworkProfileImplBase::shared()->getString(prop);
}

bool NetworkProfile::mountUploadDir()
{
	return NetworkProfileImplBase::shared()->mountUploadDir();
}

bool NetworkProfile::unMountUploadDir()
{
	return NetworkProfileImplBase::shared()->unMountUploadDir();
}

void NetworkProfile::setIFilterHTTPProxy(bool enable, const char *host, unsigned int hostLen, int port,
	const char *user, unsigned int userLen, const char *pass, unsigned int passLen)
{
	NetworkProfileImplBase::shared()->setIFilterHTTPProxy(enable, host, hostLen, port, user, userLen, pass, passLen);
}

bool NetworkProfile::isOnLine()
{
	return NetworkProfileImplBase::shared()->isOnLine();
}

void NetworkProfile::setOnLineStateCallback(void (*callback)(bool))
{
	NetworkProfileImplBase::shared()->setOnLineStateCallback(callback);
}

const char *NetworkProfile::ipAddress(bool refresh)
{
	return NetworkProfileImplBase::shared()->ipAddress(refresh);
}

} // namespace Manx
