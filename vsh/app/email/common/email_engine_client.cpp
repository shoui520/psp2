/*
 * SceEmailEngine client wrapper, event dispatcher, account metadata, and
 * console information counter reporting (shared by SceEmailBg and SceEmail).
 */
#include "email_engine_client.h"

#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <common/shared_ptr.h>
#include "../../common/src/console_info/console_info.h"

struct SceEmailEngineEvent {
	virtual ~SceEmailEngineEvent() {}
};

struct SceEmailEngineInitParam {
	paf::memory::HeapAllocator *allocator;
	const char *workDir;
	SceUInt32 reserved08;
	SceUInt32 reserved0c;
	SceUInt32 syncMessageCount;	/* engine default 50 */
	SceUInt32 moreMessageCount;	/* RequestMoreMessageList fetch step */
	SceUInt32 maxMessageCount;	/* bound to :MaxMessageCount */
	SceUInt32 maxListMessageCount;	/* cap RequestMoreMessageList keeps */
	SceUInt32 reserved20;
	SceUInt32 reserved24;
	SceUInt32 reserved28;
	SceUInt32 reserved2c;
	SceUInt32 maxCacheSize;
	const char *defaultThreadName;
	SceSize defaultThreadStackSize;
	SceInt32 defaultThreadPriority;
	SceInt32 defaultThreadCpuMask;
	SceUInt8 workerEnabled;
	const char *workerThreadName;
	SceSize workerThreadStackSize;
	SceInt32 workerThreadPriority;
	SceInt32 workerThreadCpuMask;
	SceUInt8 requestEnabled;
	const char *requestThreadName;
	SceSize requestThreadStackSize;
	SceInt32 requestThreadPriority;
	SceInt32 requestThreadCpuMask;
	SceUInt8 receiveEnabled;
	const char *receiveThreadName;
	SceSize receiveThreadStackSize;
	SceInt32 receiveThreadPriority;
	SceInt32 receiveThreadCpuMask;
	SceUInt8 taskEnabled;
	const char *taskThreadName;
	SceSize taskThreadStackSize;
	SceInt32 taskThreadPriority;
	SceInt32 taskThreadCpuMask;
};

struct SceEmailEngineCore;

extern "C" {
void SceEmailEngine_D9BEFA1E(SceEmailEngineInitParam *param, const char *workDir,
			     int basePriority, SceSize size);
int SceEmailEngine_B5D1D32D(const SceEmailEngineInitParam *param);
int SceEmailEngine_15922ECF(void);
SceEmailEngineCore *SceEmailEngine_2163858E(void);
SceEmailEngineEvent *SceEmailEngine_F4871458(SceEmailEngineCore *core);
int SceEmailEngine_F31AAD03(SceEmailEngineCore *core);
SceEmailEngineEvent *SceEmailEngine_BE440F9F(SceEmailEngineCore *core, SceUInt32 reqId,
					     bool includeDeleted);
SceEmailEngineEvent *SceEmailEngine_03569354(SceEmailEngineCore *core, SceUInt32 reqId,
					     SceInt32 accountId, SceInt32 folderId, bool flag);
SceEmailEngineEvent *SceEmailEngine_893DE2FB(SceEmailEngineCore *core, SceUInt32 reqId,
					     SceInt32 accountId);
SceEmailEngineEvent *SceEmailEngine_6B8D4F7E(SceEmailEngineCore *core, SceUInt32 reqId);
SceEmailEngineEvent *SceEmailEngine_F4152974(SceEmailEngineCore *core, SceUInt32 reqId);

/* Account list entry accessors */
SceUInt32 SceEmailEngine_0E3C96C1(void *accountList);
void *SceEmailEngine_4C3B10C4(void *accountList, SceUInt32 index);
SceInt32 SceEmailEngine_D4476660(void *account);
SceInt32 SceEmailEngine_E1DC4A2F(void *account);
SceInt32 SceEmailEngine_3C529DB1(void *account);
void *SceEmailEngine_972944A5(void *account);
void *SceEmailEngine_B38BC5FB(void *account);
void *SceEmailEngine_BD00A9F1(void *account);
void *SceEmailEngine_04BD344B(void *account);
void *SceEmailEngine_246C1BD5(void *account);
void *SceEmailEngine_4B69C62C(void *account);
void *SceEmailEngine_FE3B8BA8(void *account);
const char *SceEmailEngine_350598E0(void *strObj);
SceInt32 SceEmailEngine_8D7D8D85(void *account);
SceInt32 SceEmailEngine_4F4F2193(void *account);
SceInt32 SceEmailEngine_2E77130B(void *account);
SceInt32 SceEmailEngine_01C6A0FE(void *account);
SceInt32 SceEmailEngine_4B3D6CEC(void *account);
SceInt32 SceEmailEngine_32FC88E4(void *account);
SceInt32 SceEmailEngine_5D97FFED(void *account);
}

/* Sony keeps the account list's push_back out of line */
PAF_VECTOR_NOINLINE_PUSH_BACK(EmailAccountInfo, paf::allocator<EmailAccountInfo>)

static EmailEngineClient *s_engineClientInstance = NULL;
static volatile SceUInt32 s_nextRequestId = 0;

static SceUInt32 allocRequestId()
{
	return __sync_fetch_and_add(&s_nextRequestId, 1u);
}

static const char *getEngineStringOrNull(void *strObj)
{
	if (strObj != NULL)
		return SceEmailEngine_350598E0(strObj);
	return NULL;
}

EmailEngineClient *EmailEngineClient::GetInstance()
{
	return s_engineClientInstance;
}

void EmailEngineClient::registerEventInfo(int eventId, const char *name, bool isEndEvent)
{
	paf::string s(name);
	m_eventNames.insert(paf::pair<int, paf::string>(eventId, s));
	if (isEndEvent)
		m_endEvents.insert(eventId);
}

void EmailEngineClient::initEventTable()
{
	registerEventInfo(0, "EV_UNKNOWN", false);
	registerEventInfo(100, "EV_CHECK_INCOMING_SERVER_START", false);
	registerEventInfo(101, "EV_CHECK_INCOMING_SERVER_INPUT_CHECK", false);
	registerEventInfo(102, "EV_CHECK_INCOMING_SERVER_CONNECT", false);
	registerEventInfo(103, "EV_CHECK_INCOMING_SERVER_GET_HOST_BY_NAME", false);
	registerEventInfo(104, "EV_CHECK_INCOMING_SERVER_GREETING", false);
	registerEventInfo(105, "EV_CHECK_INCOMING_SERVER_AUTHENTICATION", false);
	registerEventInfo(106, "EV_CHECK_INCOMING_SERVER_END", true);
	registerEventInfo(110, "EV_FIND_INCOMING_SERVER_START", false);
	registerEventInfo(111, "EV_FIND_INCOMING_SERVER_INPUT_CHECK", false);
	registerEventInfo(112, "EV_FIND_INCOMING_SERVER_CONNECT", false);
	registerEventInfo(113, "EV_FIND_INCOMING_SERVER_GET_HOST_BY_NAME", false);
	registerEventInfo(114, "EV_FIND_INCOMING_SERVER_GREETING", false);
	registerEventInfo(115, "EV_FIND_INCOMING_SERVER_AUTHENTICATION", false);
	registerEventInfo(116, "EV_FIND_INCOMING_SERVER_END", true);
	registerEventInfo(120, "EV_CHECK_OUTGOING_SERVER_START", false);
	registerEventInfo(121, "EV_CHECK_OUTGOING_SERVER_INPUT_CHECK", false);
	registerEventInfo(122, "EV_CHECK_OUTGOING_SERVER_CONNECT", false);
	registerEventInfo(123, "EV_CHECK_OUTGOING_SERVER_GET_HOST_BY_NAME", false);
	registerEventInfo(124, "EV_CHECK_OUTGOING_SERVER_GREETING", false);
	registerEventInfo(125, "EV_CHECK_OUTGOING_SERVER_AUTHENTICATION", false);
	registerEventInfo(126, "EV_CHECK_OUTGOING_SERVER_END", true);
	registerEventInfo(127, "EV_CHECK_OUTGOING_SERVER_BEFORE_SMTP_CONNECT", false);
	registerEventInfo(130, "EV_FIND_OUTGOING_SERVER", false);
	registerEventInfo(131, "EV_FIND_OUTGOING_SERVER_START", false);
	registerEventInfo(132, "EV_FIND_OUTGOING_SERVER_INPUT_CHECK", false);
	registerEventInfo(133, "EV_FIND_OUTGOING_SERVER_CONNECT", false);
	registerEventInfo(134, "EV_FIND_OUTGOING_SERVER_GET_HOST_BY_NAME", false);
	registerEventInfo(135, "EV_FIND_OUTGOING_SERVER_GREETING", false);
	registerEventInfo(136, "EV_FIND_OUTGOING_SERVER_AUTHENTICATION", false);
	registerEventInfo(137, "EV_FIND_OUTGOING_SERVER_END", true);
	registerEventInfo(138, "EV_FIND_OUTGOING_SERVER_BEFORE_SMTP_CONNECT", false);
	registerEventInfo(200, "EV_ACCOUNT_REGIST", false);
	registerEventInfo(210, "EV_ACCOUNT_INFO", false);
	registerEventInfo(220, "EV_ACCOUNT_UPDATE", false);
	registerEventInfo(230, "EV_SMTP_REGIST", false);
	registerEventInfo(240, "EV_SMTP_INFO", false);
	registerEventInfo(250, "EV_SMTP_UPDATE", false);
	registerEventInfo(300, "EV_ACCOUNT_DELETE_START", false);
	registerEventInfo(301, "EV_ACCOUNT_DELETE_DB_PRE_PROCESS_FINISHED", false);
	registerEventInfo(302, "EV_ACCOUNT_DELETE_MESSAGE_DELETED", false);
	registerEventInfo(303, "EV_ACCOUNT_DELETE_END", true);
	registerEventInfo(310, "EV_ACCOUNT_LIST", false);
	registerEventInfo(320, "EV_VIEWORDER_UPDATE", false);
	registerEventInfo(400, "EV_FOLDER_INIT", false);
	registerEventInfo(410, "EV_LOCAL_FOLDER_LIST", false);
	registerEventInfo(430, "EV_LEAVE_MESSAGE_FLAG_UPDATE", false);
	registerEventInfo(440, "EV_FOLDER_LIST_UPDATE_START", false);
	registerEventInfo(441, "EV_FOLDER_LIST_UPDATE_CONNECT", false);
	registerEventInfo(442, "EV_FOLDER_LIST_UPDATE_GET_HOST_BY_NAME", false);
	registerEventInfo(443, "EV_FOLDER_LIST_UPDATE_GREETING", false);
	registerEventInfo(444, "EV_FOLDER_LIST_UPDATE_AUTHENTICATION", false);
	registerEventInfo(445, "EV_FOLDER_LIST_UPDATE_RECEIVE", false);
	registerEventInfo(446, "EV_FOLDER_LIST_UPDATE_END", true);
	registerEventInfo(450, "EV_SPECIAL_FOLDER_CHANGE_START", false);
	registerEventInfo(451, "EV_SPECIAL_FOLDER_CHANGE_END", true);
	registerEventInfo(500, "EV_CLEAN_RECYCLE_BIN_START", false);
	registerEventInfo(501, "EV_CLEAN_RECYCLE_BIN_INPUT_CHECK", false);
	registerEventInfo(502, "EV_CLEAN_RECYCLE_BIN_CONNECT", false);
	registerEventInfo(503, "EV_CLEAN_RECYCLE_BIN_GET_HOST_BY_NAME", false);
	registerEventInfo(504, "EV_CLEAN_RECYCLE_BIN_GREETING", false);
	registerEventInfo(505, "EV_CLEAN_RECYCLE_BIN_AUTHENTICATION", false);
	registerEventInfo(506, "EV_CLEAN_RECYCLE_BIN_RECEIVE", false);
	registerEventInfo(507, "EV_CLEAN_RECYCLE_BIN_END", true);
	registerEventInfo(1000, "EV_SETTING_INIT", false);
	registerEventInfo(1001, "EV_BASE_SETTING", false);
	registerEventInfo(1002, "EV_SIGNATURE", false);
	registerEventInfo(1003, "EV_TEMPLATE", false);
	registerEventInfo(1004, "EV_AUTO_FETCH_UPDATE", false);
	registerEventInfo(1005, "EV_SIGNATURE_UPDATE", false);
	registerEventInfo(1006, "EV_BCC_ME_UPDATE", false);
	registerEventInfo(1007, "EV_DEFAULT_ACCOUNT_UPDATE", false);
	registerEventInfo(1008, "EV_TEMPLATE_UPDATE", false);
	registerEventInfo(1009, "EV_UNREAD_COUNT_DISPLAY_FLAG_UPDATE", false);
	registerEventInfo(1015, "EV_APPEND_FILE", false);
	registerEventInfo(1090, "EV_MESSAGE_LIST_INIT_START", false);
	registerEventInfo(1091, "EV_MESSAGE_LIST_INIT_END", true);
	registerEventInfo(1100, "EV_NEW_MESSAGE_LIST_START", false);
	registerEventInfo(1101, "EV_NEW_MESSAGE_LIST_INPUT_CHECK", false);
	registerEventInfo(1102, "EV_NEW_MESSAGE_LIST_CONNECT", false);
	registerEventInfo(1103, "EV_NEW_MESSAGE_LIST_GET_HOST_BY_NAME", false);
	registerEventInfo(1104, "EV_NEW_MESSAGE_LIST_GREETING", false);
	registerEventInfo(1105, "EV_NEW_MESSAGE_LIST_AUTHENTICATION", false);
	registerEventInfo(1106, "EV_NEW_MESSAGE_LIST_RECEIVE", false);
	registerEventInfo(1107, "EV_NEW_MESSAGE_LIST_END", true);
	registerEventInfo(1108, "EV_NEW_MESSAGE_LIST_UNSEEN", false);
	registerEventInfo(1110, "EV_MORE_MESSAGE_LIST_START", false);
	registerEventInfo(1111, "EV_MORE_MESSAGE_LIST_INPUT_CHECK", false);
	registerEventInfo(1112, "EV_MORE_MESSAGE_LIST_CONNECT", false);
	registerEventInfo(1113, "EV_MORE_MESSAGE_LIST_GET_HOST_BY_NAME", false);
	registerEventInfo(1114, "EV_MORE_MESSAGE_LIST_GREETING", false);
	registerEventInfo(1115, "EV_MORE_MESSAGE_LIST_AUTHENTICATION", false);
	registerEventInfo(1116, "EV_MORE_MESSAGE_LIST_RECEIVE", false);
	registerEventInfo(1117, "EV_MORE_MESSAGE_LIST_END", true);
	registerEventInfo(1118, "EV_MORE_MESSAGE_LIST_UNSEEN", false);
	registerEventInfo(1120, "EV_NEW_MESSAGE_EDIT", false);
	registerEventInfo(1130, "EV_REPLY_MESSAGE_EDIT", false);
	registerEventInfo(1140, "EV_MESSAGE_EDIT", false);
	registerEventInfo(1146, "EV_MESSAGE_EDIT_CANCEL", false);
	registerEventInfo(1160, "EV_ATTACHMENT_ADD", false);
	registerEventInfo(1170, "EV_ATTACHMENT_DELETE", false);
	registerEventInfo(1200, "", false);
	registerEventInfo(1211, "EV_MESSAGE_LIST", false);
	registerEventInfo(1214, "EV_MESSAGE_BODY_DIVIDE", false);
	registerEventInfo(1215, "EV_MESSAGE_BODY_LINE", false);
	registerEventInfo(1216, "EV_MESSAGE_MOVE_TRASH_START", false);
	registerEventInfo(1217, "EV_MESSAGE_MOVE_TRASH_RECEIVE", false);
	registerEventInfo(1218, "EV_MESSAGE_MOVE_TRASH_END", true);
	registerEventInfo(1231, "EV_MESSAGE_BUFFER_ID_LIST", false);
	registerEventInfo(1240, "EV_MESSAGE_PART_LIST", false);
	registerEventInfo(1250, "EV_MESSAGE_RETRY_START", false);
	registerEventInfo(1252, "EV_MESSAGE_RETRY_CONNECT", false);
	registerEventInfo(1253, "EV_MESSAGE_RETRY_GET_HOST_BY_NAME", false);
	registerEventInfo(1254, "EV_MESSAGE_RETRY_GREETING", false);
	registerEventInfo(1255, "EV_MESSAGE_RETRY_AUTHENTICATION", false);
	registerEventInfo(1256, "EV_MESSAGE_RETRY_RECEIVE", false);
	registerEventInfo(1257, "EV_MESSAGE_RETRY_END", true);
	registerEventInfo(1260, "EV_MESSAGE_PART_FILE_DOWNLOAD_START", false);
	registerEventInfo(1262, "EV_MESSAGE_PART_FILE_DOWNLOAD_CONNECT", false);
	registerEventInfo(1263, "EV_MESSAGE_PART_FILE_DOWNLOAD_GET_HOST_BY_NAME", false);
	registerEventInfo(1264, "EV_MESSAGE_PART_FILE_DOWNLOAD_GREETING", false);
	registerEventInfo(1265, "EV_MESSAGE_PART_FILE_DOWNLOAD_AUTHENTICATION", false);
	registerEventInfo(1267, "EV_MESSAGE_PART_FILE_DOWNLOAD_END", true);
	registerEventInfo(1271, "EV_MESSAGE_MOVE_START", false);
	registerEventInfo(1276, "EV_MESSAGE_MOVE_RECEIVE", false);
	registerEventInfo(1277, "EV_MESSAGE_MOVE_END", true);
	registerEventInfo(1300, "EV_SWITCH_SEEN_START", false);
	registerEventInfo(1301, "EV_SWITCH_SEEN_MODIFIED", false);
	registerEventInfo(1302, "EV_SWITCH_SEEN_END", true);
	registerEventInfo(1320, "EV_MESSAGE_DRAFT", false);
	registerEventInfo(1330, "EV_MESSAGE_SAVE", false);
	registerEventInfo(1340, "EV_MESSAGE_APPEND_START", false);
	registerEventInfo(1341, "EV_MESSAGE_APPEND_END", true);
	registerEventInfo(1350, "EV_UPDATE_FLAG_START", false);
	registerEventInfo(1351, "EV_UPDATE_FLAG_END", true);
	registerEventInfo(1401, "EV_GET_UPDATE_DATE", false);
	registerEventInfo(1402, "EV_RECORD_UPDATE_DATE", true);
	registerEventInfo(1500, "EV_TASK_START", false);
	registerEventInfo(1507, "EV_TASK_END", true);
	registerEventInfo(1501, "EV_MESSAGE_MOVE_TASK_START", false);
	registerEventInfo(1502, "EV_MESSAGE_MOVE_TASK_END", true);
	registerEventInfo(1503, "EV_CLEAN_RECYCLE_BIN_TASK_START", false);
	registerEventInfo(1504, "EV_CLEAN_RECYCLE_BIN_TASK_END", true);
	registerEventInfo(1505, "EV_UPDATE_FLAG_TASK_START", false);
	registerEventInfo(1506, "EV_UPDATE_FLAG_TASK_END", true);
	registerEventInfo(1508, "EV_MESSAGE_APPEND_TASK_START", false);
	registerEventInfo(1509, "EV_MESSAGE_APPEND_TASK_END", true);
	registerEventInfo(1600, "EV_RECEIVED_UID_LIST_DELETE", false);
	registerEventInfo(1620, "EV_BG_NEW_MESSAGE_LIST_START", false);
	registerEventInfo(1621, "EV_BG_NEW_MESSAGE_LIST_INPUT_CHECK", false);
	registerEventInfo(1622, "EV_BG_NEW_MESSAGE_LIST_CONNECT", false);
	registerEventInfo(1623, "EV_BG_NEW_MESSAGE_LIST_GET_HOST_BY_NAME", false);
	registerEventInfo(1624, "EV_BG_NEW_MESSAGE_LIST_GREETING", false);
	registerEventInfo(1625, "EV_BG_NEW_MESSAGE_LIST_AUTHENTICATION", false);
	registerEventInfo(1626, "EV_BG_NEW_MESSAGE_LIST_RECEIVE", false);
	registerEventInfo(1627, "EV_BG_NEW_MESSAGE_LIST_UNSEEN", false);
	registerEventInfo(1629, "EV_BG_NEW_MESSAGE_LIST_END", true);
	registerEventInfo(1630, "EV_MESSAGE_SEND_START", false);
	registerEventInfo(1631, "EV_MESSAGE_SEND_CONNECT", false);
	registerEventInfo(1632, "EV_MESSAGE_SEND_GET_HOST_BY_NAME", false);
	registerEventInfo(1633, "EV_MESSAGE_SEND_GREETING", false);
	registerEventInfo(1634, "EV_MESSAGE_SEND_AUTHENTICATION", false);
	registerEventInfo(1635, "EV_MESSAGE_SEND_PROGRESS", false);
	registerEventInfo(1636, "EV_MESSAGE_SEND_MOVE", false);
	registerEventInfo(1639, "EV_MESSAGE_SEND_END", true);
	registerEventInfo(1640, "EV_CLEAN_START", false);
	registerEventInfo(1641, "EV_CLEAN_DB_PRE_PROCESS_FINISHED", false);
	registerEventInfo(1642, "EV_CLEAN_MESSAGE_DELETED", false);
	registerEventInfo(1643, "EV_CLEAN_END", true);
	registerEventInfo(1660, "EV_MESSAGE_LIST_SEARCH_START", false);
	registerEventInfo(1661, "EV_MESSAGE_LIST_SEARCH_HIT", false);
	registerEventInfo(1662, "EV_MESSAGE_LIST_SEARCH_END", true);
	registerEventInfo(1670, "EV_MORE_MESSAGE_LIST_SEARCH_START", false);
	registerEventInfo(1671, "EV_MORE_MESSAGE_LIST_SEARCH_HIT", false);
	registerEventInfo(1672, "EV_MORE_MESSAGE_LIST_SEARCH_END", true);
}

EmailEngineClient::EmailEngineClient()
	: m_callbacks()
	, m_eventNames()
	, m_endEvents()
	, m_reservedMap()
	, m_syncConsoleInfo(false)
{
	initEventTable();
}

EmailEngineClient::~EmailEngineClient()
{
}

int EmailEngineClient::Initialize(paf::memory::HeapAllocator *heap, const char *workDir,
				  int basePriority, SceInt32 cpuMask, bool syncConsoleInfo)
{
	SceEmailEngineInitParam param;
	SceEmailEngine_D9BEFA1E(&param, workDir, basePriority, 184);
	param.allocator = heap;
	param.workDir = workDir;
	param.syncMessageCount = 25;
	param.moreMessageCount = 25;
	param.maxMessageCount = 1000;
	param.maxListMessageCount = 1000;
	param.maxCacheSize = 0x200000;
	param.defaultThreadName = "SceEmailEngineDefaultThr";
	param.defaultThreadStackSize = 0x4000;
	param.defaultThreadPriority = basePriority;
	param.defaultThreadCpuMask = cpuMask;
	param.workerEnabled = 1;
	param.workerThreadName = "SceEmailEngineWorkerThread";
	param.workerThreadStackSize = 0x4000;
	param.workerThreadPriority = basePriority + 1;
	param.workerThreadCpuMask = cpuMask;
	param.requestEnabled = 1;
	param.requestThreadName = "SceEmailEngineRequestThread";
	param.requestThreadStackSize = 0x8000;
	param.requestThreadPriority = basePriority + 3;
	param.requestThreadCpuMask = cpuMask;
	param.receiveEnabled = 1;
	param.receiveThreadName = "SceEmailEngineReceiveThread";
	param.receiveThreadStackSize = 0x2000;
	param.receiveThreadPriority = basePriority + 2;
	param.receiveThreadCpuMask = cpuMask;
	param.taskEnabled = 1;
	param.taskThreadName = "SceEmailEngineTaskThread";
	param.taskThreadStackSize = 0x4000;
	param.taskThreadPriority = basePriority + 4;
	param.taskThreadCpuMask = cpuMask;

	int ret = SceEmailEngine_B5D1D32D(&param);
	if (ret >= 0) {
		if (s_engineClientInstance == NULL)
			s_engineClientInstance = new EmailEngineClient();
		if (s_engineClientInstance != NULL)
			s_engineClientInstance->m_syncConsoleInfo = syncConsoleInfo;
		else
			ret = -1;
	}
	return ret;
}

int EmailEngineClient::Finalize()
{
	if (s_engineClientInstance != NULL) {
		delete s_engineClientInstance;
		s_engineClientInstance = NULL;
	}
	return SceEmailEngine_15922ECF();
}

int EmailEngineClient::RegisterEventCallback(int eventId, EmailEventCallback cb, void *userArg)
{
	paf::map<int, CallbackMap>::iterator it = m_callbacks.find(eventId);
	if (it == m_callbacks.end()) {
		CallbackMap cbMap;
		cbMap.insert(paf::pair<EmailEventCallback, void *>(cb, userArg));
		m_callbacks.insert(paf::pair<int, CallbackMap>(eventId, cbMap));
		return 0;
	}

	CallbackMap &cbMap = it->second;
	if (cbMap.find(cb) != cbMap.end())
		return -1;

	cbMap.insert(paf::pair<EmailEventCallback, void *>(cb, userArg));
	return 0;
}

int EmailEngineClient::UnregisterEventCallback(int eventId, EmailEventCallback cb)
{
	paf::map<int, CallbackMap>::iterator it = m_callbacks.find(eventId);
	if (it == m_callbacks.end())
		return -1;

	CallbackMap &cbMap = it->second;
	CallbackMap::iterator cbIt = cbMap.find(cb);
	if (cbIt == cbMap.end())
		return -1;

	cbMap.erase(cbIt);
	if (cbMap.size() == 0)
		m_callbacks.erase(it);
	return 0;
}

void EmailEngineClient::ReportConsoleInfo(SceEmailEngineEvent *event)
{
	if (event == NULL)
		return;
	if (SceEmailEngine_504F4211(event) == 0)
		return;

	void *stats = SceEmailEngine_6D662F64(event);
	if (stats == NULL)
		return;

	int kind = SceEmailEngine_C98F6B4A(stats);
	if (kind == 5) {
		int *vals = SceEmailEngine_4E62EF1C(stats);
		if (vals != NULL) {
			if (m_syncConsoleInfo)
				consoleInfoWriteInt(188, (SceUInt32)vals[0], CONSOLE_INFO_WRITE_ONCE);
			else
				consoleInfoWriteIntAsync(188, (SceUInt32)vals[0]);
		}
	} else if (kind == 4) {
		int *vals = SceEmailEngine_4E62EF1C(stats);
		if (vals != NULL) {
			for (int i = 0; i < 4; ++i) {
				if (m_syncConsoleInfo)
					consoleInfoWriteInt(184 + i, (SceUInt32)vals[i],
							    CONSOLE_INFO_WRITE_ONCE);
				else
					consoleInfoWriteIntAsync(184 + i, (SceUInt32)vals[i]);
			}
		}
	} else if (kind == 2) {
		int *vals = SceEmailEngine_4E62EF1C(stats);
		if (vals != NULL) {
			for (int i = 0; i < 3; ++i) {
				if (vals[i] > 0) {
					if (m_syncConsoleInfo)
						consoleInfoAddInt(180 + i, (SceUInt32)vals[i],
								  CONSOLE_INFO_WRITE_ONCE);
					else
						consoleInfoAddIntAsync(180 + i, (SceUInt32)vals[i]);
				}
			}
		}
	} else if (kind == 1) {
		int *vals = SceEmailEngine_4E62EF1C(stats);
		if (vals != NULL && vals[0] > 0) {
			if (m_syncConsoleInfo)
				consoleInfoAddInt(179, (SceUInt32)vals[0], CONSOLE_INFO_WRITE_ONCE);
			else
				consoleInfoAddIntAsync(179, (SceUInt32)vals[0]);
		}
	}
}

void EmailEngineClient::DispatchEventCallbacks(int eventId, SceUInt32 requestId,
					       SceEmailEngineEvent *event)
{
	paf::map<int, CallbackMap>::iterator it = m_callbacks.find(eventId);
	if (it == m_callbacks.end())
		return;

	CallbackMap &cbMap = it->second;
	for (CallbackMap::iterator cbIt = cbMap.begin(); cbIt != cbMap.end(); ++cbIt)
		cbIt->first(cbIt->second, requestId, event);
}

int EmailEngineClient::PollEvents()
{
	if (SceEmailEngine_2163858E() == NULL)
		return 0;

	SceEmailEngineEvent *ev;
	while ((ev = SceEmailEngine_F4871458(SceEmailEngine_2163858E())) != NULL) {
		int eventId = SceEmailEngine_FA5D426F(ev);
		SceUInt32 reqId = SceEmailEngine_E496AA91(ev);
		DispatchEventCallbacks(eventId, reqId, ev);
		if (SceEmailEngine_41E65FEE(ev) < 0)
			SceEmailEngine_CB66C2F0(ev);
		ReportConsoleInfo(ev);
		delete ev;
	}
	return 0;
}

int EmailEngineClient::CancelAll()
{
	if (SceEmailEngine_2163858E() == NULL)
		return 0;
	return SceEmailEngine_F31AAD03(SceEmailEngine_2163858E());
}

int EmailEngineClient::GetAccountList(paf::vector<EmailAccountInfo> *outAccounts,
				      SceUInt32 *outReqId, bool includeDeleted)
{
	if (SceEmailEngine_2163858E() == NULL)
		return -1;

	*outReqId = allocRequestId();
	paf::common::SharedPtr<SceEmailEngineEvent> ev(
		SceEmailEngine_BE440F9F(SceEmailEngine_2163858E(), *outReqId, includeDeleted));

	ReportConsoleInfo(ev.get());
	if (ev.get() == NULL)
		return -1;

	int err = SceEmailEngine_41E65FEE(ev.get());
	if (err < 0)
		return err;

	void *listObj = SceEmailEngine_D4411D62(ev.get());
	if (listObj != NULL) {
		SceUInt32 count = SceEmailEngine_0E3C96C1(listObj);
		for (SceUInt32 i = 0; i < count; ++i) {
			void *acct = SceEmailEngine_4C3B10C4(listObj, i);
			EmailAccountInfo info;
			info.accountId = SceEmailEngine_D4476660(acct);
			info.accountType = SceEmailEngine_E1DC4A2F(acct);
			info.viewOrder = SceEmailEngine_3C529DB1(acct);
			info.accountName = getEngineStringOrNull(SceEmailEngine_972944A5(acct));
			info.address = getEngineStringOrNull(SceEmailEngine_B38BC5FB(acct));
			info.displayName = getEngineStringOrNull(SceEmailEngine_BD00A9F1(acct));
			info.userId = getEngineStringOrNull(SceEmailEngine_04BD344B(acct));
			info.password = getEngineStringOrNull(SceEmailEngine_246C1BD5(acct));
			info.incomingHost = getEngineStringOrNull(SceEmailEngine_4B69C62C(acct));
			info.incomingPort = SceEmailEngine_8D7D8D85(acct);
			info.incomingSsl = SceEmailEngine_4F4F2193(acct);
			info.incomingAuth = SceEmailEngine_2E77130B(acct);
			info.protocol = SceEmailEngine_01C6A0FE(acct);
			info.unreadCount = SceEmailEngine_4B3D6CEC(acct);
			info.fetchLimit = SceEmailEngine_32FC88E4(acct);
			info.flags = SceEmailEngine_5D97FFED(acct);
			info.outgoingHost = getEngineStringOrNull(SceEmailEngine_FE3B8BA8(acct));
			outAccounts->push_back(info);
		}
	}
	return 0;
}

int EmailEngineClient::FetchNewMessages(SceUInt32 *outReqId, SceInt32 accountId,
					SceInt32 folderId, bool flag)
{
	if (SceEmailEngine_2163858E() == NULL)
		return -1;

	*outReqId = allocRequestId();
	paf::common::SharedPtr<SceEmailEngineEvent> ev(
		SceEmailEngine_03569354(SceEmailEngine_2163858E(), *outReqId, accountId,
					folderId, flag));

	if (ev.get() == NULL)
		return 0;

	int err = SceEmailEngine_41E65FEE(ev.get());
	return (err < 0) ? err : 0;
}

int EmailEngineClient::SendPendingMessages(SceUInt32 *outReqId, SceInt32 accountId)
{
	if (SceEmailEngine_2163858E() == NULL)
		return -1;

	*outReqId = allocRequestId();
	paf::common::SharedPtr<SceEmailEngineEvent> ev(
		SceEmailEngine_893DE2FB(SceEmailEngine_2163858E(), *outReqId, accountId));

	if (ev.get() == NULL)
		return 0;

	int err = SceEmailEngine_41E65FEE(ev.get());
	return (err < 0) ? err : 0;
}

int EmailEngineClient::CleanMessages(SceUInt32 *outReqId)
{
	if (SceEmailEngine_2163858E() == NULL)
		return -1;

	*outReqId = allocRequestId();
	paf::common::SharedPtr<SceEmailEngineEvent> ev(
		SceEmailEngine_6B8D4F7E(SceEmailEngine_2163858E(), *outReqId));

	if (ev.get() == NULL)
		return 0;

	int err = SceEmailEngine_41E65FEE(ev.get());
	return (err < 0) ? err : 0;
}

int EmailEngineClient::CheckCleanNeeded(SceUInt32 *outReqId, SceInt32 *outNeedClean)
{
	if (SceEmailEngine_2163858E() == NULL)
		return -1;

	*outReqId = allocRequestId();
	paf::common::SharedPtr<SceEmailEngineEvent> ev(
		SceEmailEngine_F4152974(SceEmailEngine_2163858E(), *outReqId));

	ReportConsoleInfo(ev.get());
	if (ev.get() == NULL)
		return -1;

	int err = SceEmailEngine_41E65FEE(ev.get());
	if (err < 0)
		return err;

	void *payload = SceEmailEngine_D4411D62(ev.get());
	if (payload != NULL)
		*outNeedClean = SceEmailEngine_17D538BC(payload);
	return 0;
}
