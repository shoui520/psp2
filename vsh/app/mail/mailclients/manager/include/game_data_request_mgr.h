/*
 * GameDataRequestManager: SceGrpMsgGameDataRequestMap wrapper around gcd_core
 * (0x8103B1C8..0x8103B8A8).
 */
#ifndef VSH_APP_MAIL_MAILCLIENTS_MANAGER_GAME_DATA_REQUEST_MGR_H
#define VSH_APP_MAIL_MAILCLIENTS_MANAGER_GAME_DATA_REQUEST_MGR_H

#include <stdint.h>
#include <std/map>
#include <std/memory>
#include <std/string>
#include <common/ref_obj.h>
#include <common/shared_ptr.h>
#include <file/file.h>
#include <thread/thread.h>
#include "vsh/cdlg/src/game_custom_data_impl_dialog/gcd_core.h"
#include "manager/include/mail_request.h"

namespace mail {

class Account;

class GameDataRequestManager {
public:
	GameDataRequestManager();
	~GameDataRequestManager();

	int32_t Initialize(paf::intrusive_ptr<Account> account);
	int32_t Finalize();
	int32_t RequestDetail(int32_t *outReqId, const paf::string &itemId);
	paf::common::SharedPtr<paf::File> RequestThumbnail(
		int32_t *outReqId, const paf::string &itemId);
	void OnCallback(const gcd_core::GcdCallbackEvent *ev);

	static void StaticCallback(const gcd_core::GcdCallbackEvent *ev, void *userData);
	static GameDataRequestManager *s_instance;

	paf::intrusive_ptr<Account> m_account;				/* +0x00 */
	gcd_core::IGcdCore *m_core;					/* +0x04 */
	paf::map<int32_t, paf::intrusive_ptr<MailRequest> > m_requests;	/* +0x08 (16B) */
	paf::thread::Mutex m_mutex;					/* +0x18 (32B) */
};

} /* namespace mail */

#endif /* VSH_APP_MAIL_MAILCLIENTS_MANAGER_GAME_DATA_REQUEST_MGR_H */
