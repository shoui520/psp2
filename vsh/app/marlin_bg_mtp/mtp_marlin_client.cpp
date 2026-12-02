/*
 * SceMtpMlnSvc IPMI client implementation (MTP_MARLIN_METHOD_GET_INFO = 0x12340002,
 * MTP_MARLIN_METHOD_SET_INFO = 0x12340003).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include "mtp_marlin_client.h"

extern "C" {
void *malloc(size_t size);
void free(void *ptr);
char *strncpy(char *dst, const char *src, size_t n);
int sceClibPrintf(const char *fmt, ...);
}

namespace {

enum {
	MTP_MARLIN_METHOD_GET_INFO = 0x12340002,
	MTP_MARLIN_METHOD_SET_INFO = 0x12340003,
	MTP_MARLIN_EXTRA_SYNC_BUF_SIZE = 0x1400,
	MTP_SVC_ERROR_NO_MEMORY = (int)0x80540101
};

struct MtpMarlinGetInfoRequest {
	uint32_t type;
	uint32_t size;
	uint32_t offset;
};

struct MtpMarlinSetInfoRequest {
	uint32_t type;
	uint32_t offset;
	uint32_t size;
};

int getInfoSync(IPMI::Client *client, uint32_t type, uint32_t size, uint32_t offset,
		void *buf, uint32_t *outSize)
{
	int methodRet = 0;
	MtpMarlinGetInfoRequest req;
	req.type = type;
	req.size = size;
	req.offset = offset;

	IPMI::DataInfo inInfo;
	inInfo.pData = &req;
	inInfo.dataSize = sizeof(req);

	IPMI::BufferInfo outInfo[2];
	outInfo[0].pBuffer = buf;
	outInfo[0].bufferSize = size;
	outInfo[1].pBuffer = outSize;
	outInfo[1].bufferSize = sizeof(*outSize);

	int ret = client->invokeSyncMethod(MTP_MARLIN_METHOD_GET_INFO, &inInfo, 1,
					   &methodRet, outInfo, 2);
	if (ret == 0)
		ret = methodRet;
	return ret;
}

int setInfoSync(IPMI::Client *client, uint32_t type, uint32_t offset,
		const void *buf, uint32_t size)
{
	int methodRet = 0;
	MtpMarlinSetInfoRequest req;
	req.type = type;
	req.offset = offset;
	req.size = size;

	IPMI::DataInfo inInfo[2];
	inInfo[0].pData = &req;
	inInfo[0].dataSize = sizeof(req);
	inInfo[1].pData = buf;
	inInfo[1].dataSize = size;

	int ret = client->invokeSyncMethod(MTP_MARLIN_METHOD_SET_INFO, inInfo, 2,
					   &methodRet, NULL, 0);
	if (ret == 0)
		ret = methodRet;
	return ret;
}

} /* namespace */

MtpMarlinClient::MtpMarlinClient()
	: m_client(NULL)
{
}

MtpMarlinClient::~MtpMarlinClient()
{
	if (m_client != NULL) {
		m_client->disconnect();
		m_client->destroy();
		free(m_client);
		m_client = NULL;
	}
}

int MtpMarlinClient::Initialize()
{
	IPMI::Client::Config config;
	strncpy(config.serviceName, "SceMtpMlnSvc", sizeof(config.serviceName));
	config.eventFlagCount = 1;
	config.maxSyncCallInSize += MTP_MARLIN_EXTRA_SYNC_BUF_SIZE;
	config.maxSyncCallOutSize += MTP_MARLIN_EXTRA_SYNC_BUF_SIZE;

	SceSize bufSize = IPMI::Client::getBufferSize(&config);
	void *buf = malloc(bufSize);
	if (buf == NULL) {
		sceClibPrintf("Error %s(%u): no memory\n", "Initialize", 41);
		return MTP_SVC_ERROR_NO_MEMORY;
	}

	int ret = IPMI::Client::create(&m_client, &config, &m_client, buf);
	if (ret != 0) {
		free(buf);
		return ret;
	}

	int connRet;
	ret = m_client->connect(NULL, 0, &connRet);
	if (ret != 0) {
		m_client->destroy();
		free(buf);
		m_client = NULL;
		return ret;
	}

	if (connRet != 0)
		return connRet;
	return 0;
}

int MtpMarlinClient::Finalize()
{
	m_client->disconnect();
	m_client->destroy();
	free(m_client);
	m_client = NULL;
	return 0;
}

int MtpMarlinClient::GetInfo(uint32_t type, uint32_t size, uint32_t offset,
			     void *buf, uint32_t *outSize)
{
	return getInfoSync(m_client, type, size, offset, buf, outSize);
}

int MtpMarlinClient::SetInfo(uint32_t type, uint32_t offset,
			     const void *buf, uint32_t size)
{
	return setInfoSync(m_client, type, offset, buf, size);
}
