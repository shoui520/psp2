/*
 * NetworkRequest implementation (0x8104E398..0x8104E4C8).
 */
#include "manager/include/network_mgr.h"

#include <std/string.h>

namespace mail {

NetworkRequest::NetworkRequest(int32_t reqType)
	: paf::common::RefObj()
	, m_objectId(0)
	, m_reqType(reqType)
	, m_flags(0)
	, m_result(0)
	, m_sem("SceGrpMsgNetworkRequest", 0, 255, NULL)
{
	sce_paf_memset(m_intArgs, 0, sizeof(m_intArgs));
}

NetworkRequest::~NetworkRequest()
{
}

void NetworkRequest::SetStringArg(int32_t index, const paf::string &val)
{
	m_strArgs[index] = val;
}

void NetworkRequest::SetObjArg(int32_t index, paf::intrusive_ptr<paf::common::RefObj> obj)
{
	m_objArgs[index] = obj;
}

void NetworkRequest::SetResult(int32_t result)
{
	m_result = result;
}

int32_t NetworkRequest::Wait(int32_t)
{
	m_sem.Acquire();
	return 0;
}

void NetworkRequest::Notify()
{
	m_flags |= 4u;
	m_sem.Release();
}

} /* namespace mail */
