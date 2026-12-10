/*
 * SceNpMatching2: the list of hosts a connection tries, one after the other.
 */

#include <libkernel/libkernel.h>
#include "np_matching2_internal.h"

HostList::HostList(void)
{
	m_index = 0;
	sceClibMemset(this, 0, 8);
}

HostList::~HostList()
{
	if (m_host != NULL)
		npMatching2Free(m_host);
}

int HostList::init(const char **hostName, SceUInt32 hostNum, const SceUShort16 *port,
	SceUInt32 portNum)
{
	SceUInt32 i;
	int ret;

	if (hostName == NULL || port == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	if (hostNum == 0 || portNum == 0)
		return NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	if (m_host != NULL) {
		npMatching2Free(m_host);
		m_host = NULL;
	}
	m_hostNum = hostNum;
	m_host = (struct NpMatching2Host *)npMatching2Malloc(sizeof(struct NpMatching2Host) * hostNum);
	if (m_host == NULL) {
		ret = SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
		goto error;
	}
	sceClibMemset(m_host, 0, sizeof(struct NpMatching2Host) * hostNum);
	for (i = 0; i < hostNum; i++) {
		if (hostName[i] == NULL) {
			ret = NP_MATCHING2_ERROR_NULL_POINTER;
			goto error;
		}
		sceClibStrncpy(m_host[i].name, hostName[i], NP_MATCHING2_HOST_NAME_LEN);
		if (i < portNum)
			m_host[i].port = port[i];
		else
			m_host[i].port = port[0];
	}
	return 0;

error:
	if (m_host != NULL)
		npMatching2Free(m_host);
	return ret;
}

int HostList::copy(const HostList *other)
{
	SceUInt32 i;

	if (other == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	if (other->m_hostNum == 0 || other->m_host == NULL)
		return NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	if (m_host != NULL) {
		npMatching2Free(m_host);
		m_host = NULL;
	}
	m_hostNum = other->m_hostNum;
	m_host = (struct NpMatching2Host *)npMatching2Malloc(
		sizeof(struct NpMatching2Host) * m_hostNum);
	if (m_host == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	sceClibMemset(m_host, 0, sizeof(struct NpMatching2Host) * other->m_hostNum);
	for (i = 0; i < other->m_hostNum; i++) {
		sceClibStrncpy(m_host[i].name, other->m_host[i].name, NP_MATCHING2_HOST_NAME_LEN + 1);
		m_host[i].port = other->m_host[i].port;
	}
	return 0;
}

void HostList::setPort(SceUShort16 port)
{
	SceUInt32 i;

	for (i = 0; i < m_hostNum; i++)
		m_host[i].port = port;
}

const char *HostList::getHostName(void)
{
	if (m_hostNum == 0)
		return NULL;
	return m_host[m_index].name;
}

SceUShort16 HostList::getPort(void)
{
	if (m_hostNum == 0)
		return 0;
	return m_host[m_index].port;
}

bool HostList::isEmpty(void)
{
	return m_hostNum == 0;
}

bool HostList::isLast(void)
{
	if (m_hostNum == 0)
		return true;
	if (m_hostNum - 1 == m_index)
		return true;
	return false;
}

void HostList::next(void)
{
	m_index++;
	if (m_index >= m_hostNum)
		m_index = 0;
}

void HostList::rewind(void)
{
	m_index = 0;
}

int HostList::clear(void)
{
	if (m_host != NULL) {
		npMatching2Free(m_host);
		m_hostNum = 0;
		m_host = NULL;
	}
	m_index = 0;
	return 0;
}
