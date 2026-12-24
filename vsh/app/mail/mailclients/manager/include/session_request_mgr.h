/*
 * SessionRequestManager: SceGrpMsgSessionRequestMap wrapper around si_core
 * (0x81052EAC..0x81053794).
 */
#ifndef VSH_APP_MAIL_MAILCLIENTS_MANAGER_SESSION_REQUEST_MGR_H
#define VSH_APP_MAIL_MAILCLIENTS_MANAGER_SESSION_REQUEST_MGR_H

#include <stdint.h>
#include <std/map>
#include <std/memory>
#include <std/string>
#include <common/ref_obj.h>
#include <common/shared_ptr.h>
#include <file/file.h>
#include <thread/thread.h>
#include "vsh/cdlg/src/invitation_impl_dialog/si_core.h"
#include "manager/include/mail_request.h"

namespace mail {

class Account;

class SessionRequestManager {
public:
	SessionRequestManager();
	~SessionRequestManager();

	int32_t Initialize(paf::intrusive_ptr<Account> account);
	int32_t Finalize();
	int32_t RequestInvitationDetail(int32_t *outReqId, const paf::string &invitationId);
	paf::common::SharedPtr<paf::File> RequestSessionImage(
		int32_t *outReqId, const paf::string &sessionId);
	int32_t RequestSessionInfo(int32_t *outReqId, const paf::string &sessionId);
	void AbortRequest(int32_t reqId);
	void OnCallback(const si_core::SiCallbackEvent *ev);

	static void StaticCallback(const si_core::SiCallbackEvent *ev, void *userData);
	static SessionRequestManager *s_instance;

	paf::intrusive_ptr<Account> m_account;				/* +0x00 */
	si_core::ISiCore *m_core;					/* +0x04 */
	paf::map<int32_t, paf::intrusive_ptr<MailRequest> > m_requests;	/* +0x08 (16B) */
	paf::thread::Mutex m_mutex;					/* +0x18 (32B) */
};

} /* namespace mail */

#endif /* VSH_APP_MAIL_MAILCLIENTS_MANAGER_SESSION_REQUEST_MGR_H */
