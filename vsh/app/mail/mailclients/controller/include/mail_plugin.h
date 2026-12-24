/*
 * MailPlugin: core application controller holding all SceGrpMsg* managers
 * (0x10220 bytes, 0x81035F58..0x81036CC4).
 */
#ifndef VSH_APP_MAIL_MAILCLIENTS_CONTROLLER_MAIL_PLUGIN_H
#define VSH_APP_MAIL_MAILCLIENTS_CONTROLLER_MAIL_PLUGIN_H

#include <stdint.h>
#include <std/list>
#include <std/memory>
#include <std/string>
#include <common/ref_obj.h>
#include <graphics/surface/surface_pool.h>
#include <plugin.h>
#include "controller/include/mail_event.h"
#include "controller/include/task_mgr.h"
#include "manager/include/address_map.h"
#include "manager/include/game_data_request_mgr.h"
#include "manager/include/info_cache.h"
#include "manager/include/mail_request_mgr.h"
#include "manager/include/network_mgr.h"
#include "manager/include/session_request_mgr.h"
#include "manager/include/voice_message_mgr.h"
#include "common/include/mail_dialog.h"
#include "view/include/view_stack.h"

namespace mail {

extern bool g_friendsDbReady;

class Account;
class ImageSurfacePool;
class AvatarCacheHelper;

class MailPlugin {
public:
	explicit MailPlugin(paf::Plugin *plugin);
	virtual ~MailPlugin();

	virtual int32_t Initialize();
	virtual int32_t Finalize();
	virtual void OnMainThreadTick();

	void SetAccount(paf::intrusive_ptr<Account> account);
	paf::intrusive_ptr<Account> GetAccount();
	paf::string PopAppParam();
	bool IsMainThread() const;
	bool PollAppParams();
	void ProcessAppEvents();

	static void OnMainThreadTickCallback(void *userData);
	static void OnMainThreadLoopCallback(void *userData);

	paf::Plugin *m_plugin;					/* +0x00004 */
	paf::intrusive_ptr<Account> m_account;			/* +0x00008 */
	MailEventManager m_eventMgr;				/* +0x00010 (0x98B) */
	MailRequestManager m_mailRequestMgr;			/* +0x000A8 (0x48B) */
	SessionRequestManager m_sessionRequestMgr;		/* +0x000F0 (0x38B) */
	GameDataRequestManager m_gameDataRequestMgr;		/* +0x00128 (0x38B) */
	AddressMap *m_addressMap;				/* +0x00160 */
	NetworkManager m_networkMgr;				/* +0x00168 (0x50B) */
	TaskManager *m_receiveTaskMgr;				/* +0x001B8 */
	TaskManager *m_sendTaskMgr;				/* +0x001BC */
	TaskManager *m_searchTaskMgr;				/* +0x001C0 */
	TaskManager *m_miscTaskMgr;				/* +0x001C4 */
	DialogManager *m_dialogMgr;				/* +0x001C8 */
	ViewStack *m_viewStack;					/* +0x001CC */
	ImageSurfacePool *m_imagePool;				/* +0x001D0 */
	AvatarCacheHelper *m_avatarCacheHelper;			/* +0x001D4 */
	VoiceMessageManager m_voiceMgr;				/* +0x001D8 */
	InfoCache<AsmInfo> m_asmInfoCache;			/* +0x001DC (0x1CB) */
	int32_t m_mainThreadId;					/* +0x001F8 */
	uint8_t m_netMem[0x8000];				/* +0x001FC */
	uint8_t m_npCommunityMem[0x4000];			/* +0x081FC */
	uint8_t m_webApiMem[0x4000];				/* +0x0C1FC */
	paf::list<paf::string> m_appParams;			/* +0x101FC (12B) */
	int32_t m_dateFormat;					/* +0x10208 */
	bool m_isEnterCircle;					/* +0x1020C */
	int32_t m_webApiLibCtxId;				/* +0x10210 */
	void *m_avatarPoolMem;					/* +0x10214 */
	paf::graph::SurfacePool *m_avatarSurfacePool;		/* +0x10218 */
	bool m_isChatRestricted;					/* +0x1021C */
};

} /* namespace mail */

#endif /* VSH_APP_MAIL_MAILCLIENTS_CONTROLLER_MAIL_PLUGIN_H */
