/*
 * SceEmailEngine client wrapper, event dispatcher, account metadata, and
 * console information counter reporting (shared by SceEmailBg and SceEmail).
 */
#ifndef VSH_APP_EMAIL_COMMON_EMAIL_ENGINE_CLIENT_H
#define VSH_APP_EMAIL_COMMON_EMAIL_ENGINE_CLIENT_H

#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <std/map>
#include <std/set>
#include <allocator/heap_allocator.h>

/* SceEmailEngine event IDs */
#define EMAIL_EV_NEW_MESSAGE_LIST_START		1100
#define EMAIL_EV_NEW_MESSAGE_LIST_RECEIVE	1106
#define EMAIL_EV_NEW_MESSAGE_LIST_END		1107
#define EMAIL_EV_NEW_MESSAGE_LIST_UNSEEN	1108
#define EMAIL_EV_MESSAGE_SEND_START		1630
#define EMAIL_EV_MESSAGE_SEND_CONNECT		1631
#define EMAIL_EV_MESSAGE_SEND_GET_HOST_BY_NAME	1632
#define EMAIL_EV_MESSAGE_SEND_GREETING		1633
#define EMAIL_EV_MESSAGE_SEND_AUTHENTICATION	1634
#define EMAIL_EV_MESSAGE_SEND_PROGRESS		1635
#define EMAIL_EV_MESSAGE_SEND_MOVE		1636
#define EMAIL_EV_MESSAGE_SEND_END		1639
#define EMAIL_EV_CLEAN_START			1640
#define EMAIL_EV_CLEAN_DB_PRE_PROCESS_FINISHED	1641
#define EMAIL_EV_CLEAN_MESSAGE_DELETED		1642
#define EMAIL_EV_CLEAN_END			1643

/* Opaque SceEmailEngine C++ event object */
struct SceEmailEngineEvent;

typedef void (*EmailEventCallback)(void *userArg, SceUInt32 requestId,
				   SceEmailEngineEvent *event);

/* SceEmailEngine C++ exports used by the client wrapper and SceEmailBg */
extern "C" {
int SceEmailEngine_FA5D426F(SceEmailEngineEvent *event);
SceUInt32 SceEmailEngine_E496AA91(SceEmailEngineEvent *event);
int SceEmailEngine_41E65FEE(SceEmailEngineEvent *event);
int SceEmailEngine_56D2822B(SceEmailEngineEvent *event);
void *SceEmailEngine_D4411D62(SceEmailEngineEvent *event);
int SceEmailEngine_17D538BC(void *payload);
const char *SceEmailEngine_CB66C2F0(SceEmailEngineEvent *event);
int SceEmailEngine_504F4211(SceEmailEngineEvent *event);
void *SceEmailEngine_6D662F64(SceEmailEngineEvent *event);
int SceEmailEngine_C98F6B4A(void *stats);
int *SceEmailEngine_4E62EF1C(void *stats);
}

/* Account summary returned by EmailEngineClient::GetAccountList (128 bytes) */
class EmailAccountInfo {
public:
	SceInt32 accountId;
	SceInt32 enabled;
	SceInt32 accountType;
	paf::string accountName;
	paf::string name;
	paf::string address;
	paf::string hostName;
	paf::string userId;
	paf::string password;
	SceInt32 incomingPort;
	SceInt32 incomingSsl;
	SceInt32 incomingAuth;
	SceInt32 viewOrder;
	SceInt32 unreadCount;
	SceInt32 primarySmtpId;
	SceInt32 leaveMessageFlag;
	paf::string imapPathPrefix;

	EmailAccountInfo()
		: accountId(0)
		, enabled(0)
		, accountType(0)
		, accountName()
		, name()
		, address()
		, hostName()
		, userId()
		, password()
		, incomingPort(0)
		, incomingSsl(0)
		, incomingAuth(0)
		, viewOrder(0)
		, unreadCount(0)
		, primarySmtpId(0)
		, leaveMessageFlag(0)
		, imapPathPrefix()
	{
	}

	virtual ~EmailAccountInfo()
	{
	}
};

class EmailEngineClient {
public:
	typedef paf::map<EmailEventCallback, void *> CallbackMap;

	EmailEngineClient();
	~EmailEngineClient();

	static EmailEngineClient *GetInstance();
	static int Initialize(paf::memory::HeapAllocator *heap, const char *workDir,
			      int basePriority, SceInt32 cpuMask, bool syncConsoleInfo);
	static int Finalize();

	int RegisterEventCallback(int eventId, EmailEventCallback cb, void *userArg);
	int UnregisterEventCallback(int eventId, EmailEventCallback cb);

	void ReportConsoleInfo(SceEmailEngineEvent *event);
	void DispatchEventCallbacks(int eventId, SceUInt32 requestId,
				    SceEmailEngineEvent *event);
	int PollEvents();
	int CancelAll();

	int GetAccountList(paf::vector<EmailAccountInfo> *outAccounts, SceUInt32 *outReqId,
			   bool includeDeleted);
	int FetchNewMessages(SceUInt32 *outReqId, SceInt32 accountId, SceInt32 folderId,
			     bool flag);
	int SendPendingMessages(SceUInt32 *outReqId, SceInt32 accountId);
	int CleanMessages(SceUInt32 *outReqId);
	int CheckCleanNeeded(SceUInt32 *outReqId, SceInt32 *outNeedClean);

private:
	void registerEventInfo(int eventId, const char *name, bool isEndEvent);
	void initEventTable();

	paf::map<int, CallbackMap> m_callbacks;
	paf::map<int, paf::string> m_eventNames;
	paf::set<int> m_endEvents;
	paf::map<int, int> m_reservedMap;
	bool m_syncConsoleInfo;
};

#endif /* VSH_APP_EMAIL_COMMON_EMAIL_ENGINE_CLIENT_H */
