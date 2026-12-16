#include <manx/NetworkProfile.h>

#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

typedef void (*SceNetCtlCallback)(int eventType, void *arg);

union SceNetCtlInfo {
	char cnfName[65];
	uint32_t device;
	uint32_t httpProxyConfig;
	char httpProxyServer[256];
	uint32_t httpProxyPort;
	char ipAddress[16];
	unsigned char raw[256];
};

extern "C" {
int sceNetCtlInit(void);
int sceNetCtlInetRegisterCallback(SceNetCtlCallback func, void *arg, int *cid);
int sceNetCtlInetUnregisterCallback(int cid);
int sceNetCtlInetGetInfo(int code, SceNetCtlInfo *info);
int sceNetCtlCheckCallback(void);
int sceNetSocket(const char *name, int domain, int type, int protocol);
int SceNetInternal_93F2FF08(int s, int flag);
int sceNetSocketClose(int s);
int sceAppMgrAppDataMount(int id, const char *mountPoint);
int sceAppMgrUmount(const char *mountPoint);
}

static char s_uploadMountPoint[16];
static char s_ipAddressBuf[16];
static int s_netCtlCallbackId = 0;

static const char s_affirmTrustRootCert[] =
	"# AffirmTrust Premium ECC\n"
	"-----BEGIN CERTIFICATE-----\n"
	"MIIB/jCCAYWgAwIBAgIIdJclisc/elQwCgYIKoZIzj0EAwMwRTELMAkGA1UEBhMC\n"
	"VVMxFDASBgNVBAoMC0FmZmlybVRydXN0MSAwHgYDVQQDDBdBZmZpcm1UcnVzdCBQ\n"
	"cmVtaXVtIEVDQzAeFw0xMDAxMjkxNDIwMjRaFw00MDEyMzExNDIwMjRaMEUxCzAJ\n"
	"BgNVBAYTAlVTMRQwEgYDVQQKDAtBZmZpcm1UcnVzdDEgMB4GA1UEAwwXQWZmaXJt\n"
	"VHJ1c3QgUHJlbWl1bSBFQ0MwdjAQBgcqhkjOPQIBBgUrgQQAIgNiAAQNMF4bFZ0D\n"
	"0KF5Nbc6PJJ6yhUczWLznCZcBz3lVPqj1swS6vQUX+iOGasvLkjmrBhDeKzQN8O9\n"
	"ss0s5kfiGuZjuD0uL3jET9v0D6RoTFVya5UdThhClXjMNzyR4ptlKymjQjBAMB0G\n"
	"A1UdDgQWBBSaryl6wBE1NSZRMADDav5A1a7WPDAPBgNVHRMBAf8EBTADAQH/MA4G\n"
	"A1UdDwEB/wQEAwIBBjAKBggqhkjOPQQDAwNnADBkAjAXCfOHiFBar8jAQr9HX/Vs\n"
	"aobgxCd05DhT1wV/GzTjxi+zygk8N53X57hG8f2h4nECMEJZh0PUUd+60wkyWs6I\n"
	"flc9nF9Ca/UHLbXwgpP5WW+uZPpY5Yse42O+tYHNbwKMeQ==\n"
	"-----END CERTIFICATE-----\n\n";

struct ExtraRootCertDesc {
	const char *pem;
	size_t length;
};

static const ExtraRootCertDesc s_extraRootCert = {
	s_affirmTrustRootCert,
	sizeof(s_affirmTrustRootCert) - 1,
};

static void netCtlEventCallback(int eventType, void *)
{
	if (eventType == 3)
		Manx::NetworkProfile::updateProxyInfo();
}

namespace Manx {

class NetworkProfileImpl : public NetworkProfileImplBase {
public:
	NetworkProfileImpl();
	virtual ~NetworkProfileImpl();

	virtual void finalize();
	virtual void initServerCerts();
	virtual void initProxyInfo();
	virtual void updateProxyInfo();
	virtual void netCtlCheck();
	virtual const char *ipAddress(bool refresh);
	virtual bool mountUploadDir();
	virtual bool unMountUploadDir();
};

NetworkProfileImpl::NetworkProfileImpl()
{
	m_sslVerifyPeer = 1;
	m_sslVerifyHost = 2;
}

NetworkProfileImplBase *NetworkProfileImplBase::shared()
{
	if (s_instance == 0)
		s_instance = new NetworkProfileImpl();
	return s_instance;
}

NetworkProfileImpl::~NetworkProfileImpl()
{
}

void NetworkProfileImpl::finalize()
{
	sceNetCtlInetUnregisterCallback(s_netCtlCallbackId);
	NetworkProfileImplBase::destroy();
}

void NetworkProfileImpl::initServerCerts()
{
	const char *certPath = getenv("WEBKIT_NET_SERVERCERTS_PATH");
	if (certPath == 0)
		return;
	if (m_caCertData != 0)
		return;

	int fd = open(certPath, 0);
	if (fd < 0)
		return;

	struct stat st;
	if (fstat(fd, &st) < 0) {
		close(fd);
		return;
	}

	int64_t fileSize = (int64_t)st.st_size;
	int extraBlock = (fileSize % 1024 != 0) ? 1 : 0;
	size_t allocSize = (size_t)(((fileSize / 1024) + extraBlock) * 1024 + 0x30c);
	char *buf = (char *)malloc(allocSize);
	if (buf == 0) {
		close(fd);
		return;
	}

	memset(buf, 0, allocSize);
	int bytesRead = read(fd, buf, (size_t)fileSize);
	if (bytesRead < 0 || (int64_t)bytesRead != fileSize) {
		close(fd);
		free(buf);
		return;
	}

	memcpy(buf + bytesRead, s_extraRootCert.pem, s_extraRootCert.length);
	m_caCertData = buf;
	m_caCertSize = (int)allocSize;
	close(fd);
}

void NetworkProfileImpl::initProxyInfo()
{
	sceNetCtlInit();
	if (sceNetCtlInetRegisterCallback(netCtlEventCallback, 0, &s_netCtlCallbackId) >= 0)
		updateProxyInfo();
}

void NetworkProfileImpl::updateProxyInfo()
{
	int sock = sceNetSocket("SceWebKitProcessIcmConnect", 2, 2, 0);
	if (sock >= 0) {
		int err = SceNetInternal_93F2FF08(sock, 0);
		sceNetSocketClose(sock);
		if (err < 0) {
			m_proxyEnabled = false;
			return;
		}
	}

	SceNetCtlInfo info;
	if (sceNetCtlInetGetInfo(20, &info) < 0) {
		m_proxyEnabled = false;
		return;
	}
	if (info.httpProxyConfig == 0) {
		m_proxyEnabled = false;
		return;
	}
	if (sceNetCtlInetGetInfo(22, &info) < 0) {
		m_proxyEnabled = false;
		return;
	}
	uint32_t port = info.httpProxyPort;
	if (sceNetCtlInetGetInfo(21, &info) < 0) {
		m_proxyEnabled = false;
		return;
	}

	char proxyBuf[1024];
	snprintf(proxyBuf, sizeof(proxyBuf), "http://%s:%d", info.httpProxyServer, port);
	strncpy(m_proxy, proxyBuf, sizeof(m_proxy));
	m_proxyEnabled = true;
}

const char *NetworkProfileImpl::ipAddress(bool)
{
	SceNetCtlInfo info;
	if (sceNetCtlInetGetInfo(15, &info) < 0)
		return "";
	strncpy(s_ipAddressBuf, info.ipAddress, sizeof(s_ipAddressBuf));
	return s_ipAddressBuf;
}

bool NetworkProfileImpl::mountUploadDir()
{
	return sceAppMgrAppDataMount(100, s_uploadMountPoint) == 0;
}

bool NetworkProfileImpl::unMountUploadDir()
{
	return sceAppMgrUmount(s_uploadMountPoint) == 0;
}

void NetworkProfileImpl::netCtlCheck()
{
	sceNetCtlCheckCallback();
}

} // namespace Manx
