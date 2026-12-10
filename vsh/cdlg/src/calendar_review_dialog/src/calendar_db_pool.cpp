/*
 * Sony CalendarCore database pool (0x81052e38..0x81053802).
 */
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <dir/dir.h>
#include <file/localfile.h>
#include <kernel/threadmgr.h>

#include "calendar_db_types.h"
#include "cal_sql_const.h"

static const int32_t kSchedTableCols[2] = { 0, 1 };
static const int32_t kRecSchedCols[25] = {
	2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 14, 13, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26
};
static const int32_t kAlarmTriggerCols[8] = { 27, 28, 29, 30, 31, 32, 33, 34 };
static const int32_t kFriendLinkCols[4] = { 35, 36, 37, 38 };
static const int32_t kFavSearchCols[4] = { 41, 42, 43, 44 };
static const int32_t kNewSearchCols[5] = { 45, 46, 47, 48, 49 };
static const int32_t kEventImageCols[5] = { 50, 51, 52, 53, 54 };
static const int32_t kStrideMultiDaysCols[5] = { 55, 56, 57, 58, 59 };
static const int32_t kSchedOpTmpCols[5] = { 60, 61, 62, 63, 64 };
static const int32_t kCalCollectionCols[19] = {
	65, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79, 80, 81, 82, 83
};
static const int32_t kAppStateTableCols[5] = { 84, 85, 86, 87, 88 };
static const int32_t kAppAuthTableCols[3] = { 89, 90, 91 };

struct DefaultTableSpec {
	const char *name;
	const int32_t *colIds;
	int colCount;
};

CalendarDbPool *CalendarDbPool::s_instance = NULL;

CalendarDbPool::~CalendarDbPool()
{
}

CalendarDbPool *CalendarDbPool::Instance()
{
	if (s_instance == NULL)
		s_instance = new CalendarDbPool();
	return s_instance;
}

void CalendarDbPool::DestroyInstance()
{
	if (s_instance != NULL) {
		delete s_instance;
		s_instance = NULL;
	}
}

bool CalendarDbPool::CreateDefaultTables()
{
	paf::common::SharedPtr<CalendarDbHandle> handle =
		CalendarDbConnectionPool::Instance()->AcquireHandle(1);

	DefaultTableSpec specs[13] = {
		{ "tbl_calendar_recurrence_schedule", kRecSchedCols,        25 },
		{ "tbl_calendar_favorite_search",     kFavSearchCols,        4 },
		{ "tbl_calendar_new_search",          kNewSearchCols,        5 },
		{ "tbl_stride_multi_days",            kStrideMultiDaysCols,  5 },
		{ "tbl_calendar_alarm_trigger",       kAlarmTriggerCols,     8 },
		{ "tbl_calendar_friend_link",         kFriendLinkCols,       4 },
		{ "tbl_event_image",                  kEventImageCols,       5 },
		{ "tbl_schedule_operation_tmp",       kSchedOpTmpCols,       5 },
		{ "tbl_schedule_table",               kSchedTableCols,       2 },
		{ "tbl_calendar_calendar_collection", kCalCollectionCols,   19 },
		{ "tbl_app_authentication_info",      kAppAuthTableCols,     3 },
		{ "tbl_application_state",            kAppStateTableCols,    5 },
		{ NULL,                               NULL,                  0 }
	};

	for (int i = 0; specs[i].name != NULL; ++i) {
		paf::string tableName(specs[i].name);
		CalSqlCreateTable(handle, tableName, specs[i].colIds, specs[i].colCount);
	}
	return true;
}

int CalendarDbPool::SetDbUserVersion(int version)
{
	char pragmaBuf[64];
	sce_paf_snprintf(pragmaBuf, sizeof(pragmaBuf), "PRAGMA user_version = %d", version);

	dbutil::Connection conn;
	int ret = conn.Open(paf::string("ux0:/calendar/calendar.db"), 6);
	if (ret != 0)
		return (int)0x80108601;

	int execRet = conn.Execute(paf::string(pragmaBuf), 0, NULL, NULL, NULL, NULL);
	sce_paf_printf_dummy();
	int outRet = (execRet != 0) ? (int)0x80108601 : 0;
	conn.Close();
	return outRet;
}

bool CalendarDbPool::EnsureDbFile(bool recreate)
{
	const char *paths[1] = { "ux0:/calendar/calendar.db" };
	int err = 0;

	for (int i = 0; i < 1; ++i) {
		const char *path = paths[i];
		bool isFile = paf::LocalFile::IsFile(path);
		if (recreate && isFile)
			paf::LocalFile::RemoveFile(path);
		else if (isFile)
			continue;

		int32_t openErr = 0;
		paf::common::SharedPtr<paf::File> f =
			paf::LocalFile::Open(path, 514, 6, &openErr);
		err = openErr;
		if (openErr >= 0)
			err = SetDbUserVersion(2);
	}
	return err == 0;
}

bool CalendarDbPool::InitCalendarDb(bool recreate)
{
	const char *dirs[1] = { "ux0:/calendar" };
	bool ok = true;

	for (int i = 0; i < 1; ++i) {
		const char *dir = dirs[i];
		if (!paf::Dir::IsExist(dir) && paf::Dir::Create(dir, 6) != 0)
			ok = false;
	}
	if (!ok)
		return false;

	if (!EnsureDbFile(recreate))
		return false;

	paf::string dbPath("ux0:/calendar/calendar.db");
	paf::string recoveryPath("ux0:/calendar/calendar.db");
	CalendarDbConfig cfg;
	cfg.dbPath = dbPath;
	cfg.recoveryPath = recoveryPath;
	cfg.busyTimeoutMs = 30000;
	CalendarDbHolder::Initialize(cfg);
	return true;
}

bool CalendarDbPool::Initialize(bool recreate)
{
	return InitCalendarDb(recreate) && !CreateDefaultTables();
}

bool CalendarDbPool::Terminate()
{
	CalendarDbConnectionPool::DestroyInstance();
	CalendarDbHolder::Terminate();
	return true;
}

CalendarDbHandle *CalendarDbPool::FindHandle(SceUID thid)
{
	for (paf::vector<ThreadConnEntry>::iterator it = m_entries.begin();
	     it != m_entries.end(); ++it) {
		if (it->thid == thid)
			return it->handle;
	}
	return NULL;
}

bool CalendarDbPool::HasThreadHandle(SceUID thid)
{
	for (paf::vector<ThreadConnEntry>::iterator it = m_entries.begin();
	     it != m_entries.end(); ++it) {
		if (it->thid == thid)
			return it->handle != NULL;
	}
	return false;
}

dbutil::Connection *CalendarDbPool::GetConnection(int mode)
{
	return CalendarDbHolder::GetConnection(mode);
}

void CalendarDbPool::AddThreadHandle(SceUID thid, CalendarDbHandle *handle)
{
	ThreadConnEntry entry;
	entry.thid = thid;
	entry.handle = handle;
	m_entries.push_back(entry);
}

bool CalendarDbPool::RemoveThreadHandle(SceUID thid)
{
	for (paf::vector<ThreadConnEntry>::iterator it = m_entries.begin();
	     it != m_entries.end(); ++it) {
		if (it->thid == thid) {
			paf::vector<ThreadConnEntry>::iterator next = it;
			++next;
			m_entries.erase(it, next);
			return true;
		}
	}
	return false;
}

bool CalendarDbPool::HasLowerPriorityWaitingThread()
{
	if (m_entries.size() == 1)
		return false;

	SceUID selfId = sceKernelGetThreadId();
	SceKernelThreadInfo selfInfo;
	selfInfo.size = sizeof(selfInfo);
	if (sceKernelGetThreadInfo(selfId, &selfInfo) != 0)
		return false;

	SceInt32 selfPrio = selfInfo.currentPriority;
	for (paf::vector<ThreadConnEntry>::iterator it = m_entries.begin();
	     it != m_entries.end(); ++it) {
		if (it->thid != selfId) {
			SceKernelThreadInfo otherInfo;
			otherInfo.size = sizeof(otherInfo);
			if (sceKernelGetThreadInfo(it->thid, &otherInfo) != 0)
				return false;
			if (otherInfo.currentPriority > selfPrio)
				return true;
		}
	}
	return false;
}
