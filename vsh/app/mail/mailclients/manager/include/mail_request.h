/*
 * MailRequest: synchronous request wait/response handle (72 bytes, 0x81042500..0x81042630).
 * Also SharedDataHolder<T> (20 bytes, vtable 0x8113EC00) used to carry paf::common::SharedPtr
 * payloads inside MailRequest::m_resultObj.
 */
#ifndef VSH_APP_MAIL_MAILCLIENTS_MANAGER_MAIL_REQUEST_H
#define VSH_APP_MAIL_MAILCLIENTS_MANAGER_MAIL_REQUEST_H

#include <stdint.h>
#include <std/memory>
#include <std/string>
#include <common/ref_obj.h>
#include <common/shared_ptr.h>
#include <thread/thread.h>
#include "vsh/cdlg/src/psn_mail_dialog/src/msg_api/msg_api_types.h"

namespace mail {

class MailRequest : public paf::common::RefObj {
public:
	explicit MailRequest(int32_t requestId);
	virtual ~MailRequest();

	void SetResponse(const msg_api::MsgApiCallbackData *resp, bool copyData);
	int32_t Wait(int32_t timeout);
	void Notify();

	uint32_t m_objectId;					/* +0x08 */
	int32_t m_requestId;					/* +0x0C */
	msg_api::MsgApiCallbackData m_response;				/* +0x10 (24B) */
	bool m_ownsData;					/* +0x28 */
	paf::thread::Semaphore m_sem;				/* +0x2C (4B) */
	uint64_t m_extra;					/* +0x30 (8B) */
	paf::intrusive_ptr<paf::common::RefObj> m_resultObj;	/* +0x38 */
	paf::intrusive_ptr<paf::common::RefObj> m_auxObj;	/* +0x3C */
	int32_t m_result;					/* +0x40 */
};

template <typename T>
class SharedPtrWrapper : public paf::common::RefObj {
public:
	explicit SharedPtrWrapper(const paf::common::SharedPtr<T> &ptr)
		: RefObj()
		, m_objectId(0)
		, m_ptr(ptr)
	{
	}

	virtual ~SharedPtrWrapper() {}

	uint32_t m_objectId;				/* +0x08 */
	paf::common::SharedPtr<T> m_ptr;		/* +0x0C (8B) */
};

} /* namespace mail */

#endif /* VSH_APP_MAIL_MAILCLIENTS_MANAGER_MAIL_REQUEST_H */
