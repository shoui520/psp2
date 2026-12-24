/*
 * MailRequest implementation (0x81042500..0x81042630).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/stdlib.h>
#include <std/string.h>
#include "manager/include/mail_request.h"

using namespace paf;
using namespace paf::common;

namespace mail {

MailRequest::MailRequest(int32_t requestId)
	: RefObj()
	, m_objectId(0)
	, m_requestId(requestId)
	, m_ownsData(false)
	, m_sem("SceGrpMsgMailRequest", 0, 255, 0)
	, m_extra(0)
	, m_resultObj()
	, m_auxObj()
	, m_result(0)
{
	sce_paf_memset(&m_response, 0, sizeof(m_response));
}

MailRequest::~MailRequest()
{
	if (m_ownsData) {
		sce_paf_free(m_response.data);
		m_response.data = NULL;
	}
	m_resultObj = NULL;
	m_auxObj = NULL;
}

void MailRequest::SetResponse(const msg_api::MsgApiCallbackData *resp, bool copyData)
{
	if (resp == NULL)
		return;
	if (m_ownsData) {
		sce_paf_free(m_response.data);
		m_response.data = NULL;
	}
	m_ownsData = copyData;
	m_response = *resp;
	if (copyData && resp->data != NULL && resp->dataSize > 0) {
		m_response.data = sce_paf_malloc((size_t)resp->dataSize);
		sce_paf_memcpy(m_response.data, resp->data, (size_t)resp->dataSize);
	}
}

int32_t MailRequest::Wait(int32_t timeout)
{
	(void)timeout;
	m_sem.Acquire();
	return 0;
}

void MailRequest::Notify()
{
	m_sem.Release();
}

} /* namespace mail */
