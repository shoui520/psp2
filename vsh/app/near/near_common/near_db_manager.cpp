/*
 * Shared Near database manager (the schema migrator and the core DB event listener are in
 * near_db_migrator.cpp)
 */
#include "near_db_manager.h"
#include "near_common.h"
#include "near_common_ext.h"
#include "near_db_helpers.h"

#include <std/string.h>
#include <vsh/app/common/src/dbsetup/dbsetup.h>
#include <vsh/app/common/src/dbutil/dcn_client.h>
#include <vsh/app/common/src/dbutil/rowid_result.h>

namespace near_common {

NearDbManager *NearDbManager::s_instance = NULL;

static NearCoreDbEventListener s_coreDbEventListener;

NearDbInitParam::NearDbInitParam()
	: timeoutMs(30000)
{
}

NearDbManager::NearDbManager()
	: m_dbName("main")
	, m_conn(NULL)
	, m_dbPath()
	, m_reserved(0)
{
	m_dbPath.clear();
}

NearDbManager *NearDbManager::GetInstance()
{
	if (s_instance == NULL)
		s_instance = new NearDbManager();
	return s_instance;
}

NearDbManager::~NearDbManager()
{
	s_instance = NULL;
}

int NearDbManager::OpenConnection(int mode, dbutil::Connection **outConn)
{
	if (mode >= 17)
		return NEAR_COMMON_ERROR_INVALID_ARG;

	if (m_conn != NULL) {
		*outConn = m_conn;
		return 0;
	}

	int ret = 0;
	m_conn = new dbutil::Connection();
	if (m_conn != NULL) {
		*outConn = m_conn;
		paf::string dbPath;
		ret = AppDataMount::GetInstance()->GetMountPoint(&dbPath);
		if (ret == 0) {
			dbPath += "db/near.db";
			ret = m_conn->Open(dbPath, 0x10000006);
			if (ret == 0)
				ret = m_conn->SetBusyTimeout(10000);
		}
		if (ret == 0)
			return 0;
	} else {
		ret = NEAR_COMMON_ERROR_OUT_OF_MEMORY;
	}

	if (m_conn != NULL) {
		delete m_conn;
		m_conn = NULL;
	}
	*outConn = NULL;
	return ret;
}

const char *NearDbManager::GetDbPath()
{
	if (m_dbPath.empty()) {
		if (AppDataMount::GetInstance()->GetMountPoint(&m_dbPath) != 0)
			return NULL;
		m_dbPath += "db/near.db";
	}
	return m_dbPath.c_str();
}

int NearDbManager::SetupAndMigrate()
{
	DbSetupParam param;
	param.id = 0;
	param.path = NULL;
	param.initialPath = NULL;
	param.copyFlags = 6;
	param.dirMode = 262;
	param.alignPad = 0;
	param.optionalParam = 0;
	param.optionalFlags = 0;
	param.tailPad = 0;
	param.option = 0;

	paf::string dbPath(GetDbPath());
	param.path = dbPath.c_str();
	param.initialPath = "vs0:vsh/common/mms/db_template/near.db";

	int ret = 0;
	DbSetupResult result;
	for (int elapsed = 0; m_timeoutMs < 0 || elapsed < m_timeoutMs; elapsed += 200) {
		ret = SceDbSetup_C148251E(&param, &result);
		if (ret == 0)
			return 0;
		if (ret == SQLITE_BUSY) {
			ret = NEAR_DB_ERROR_BUSY;
			paf::thread::Sleep(200);
		} else if (ret == (int)0x80105D05) {
			NearDbMigrator migrator;
			NearDbMigrateParam migParam;
			migParam.dbPath = dbPath;
			migParam.currentVersion = result.version;
			ret = migrator.Migrate(migParam);
			if (ret != 0)
				ret = NEAR_DB_ERROR_MIGRATE_FAILED;
			return ret;
		} else {
			return ret;
		}
	}
	return ret;
}

int NearDbManager::Initialize(const NearDbInitParam *param)
{
	m_timeoutMs = param->timeoutMs;

	paf::string dbPath(GetDbPath());
	int ret = SetupAndMigrate();
	if (ret != 0)
		return ret;

	ret = dbutil::DCNClient::Initialize(NULL);
	if (ret != 0)
		return ret;

	dbutil::Connection *conn = NULL;
	ret = OpenConnection(1, &conn);
	if (ret != 0)
		return ret;

	return conn->AddListener(&s_coreDbEventListener);
}

int NearDbManager::Finalize()
{
	if (m_conn != NULL) {
		m_conn->RemoveListener(&s_coreDbEventListener);
		m_conn->Close();
		delete m_conn;
		m_conn = NULL;
	}
	return dbutil::DCNClient::Finalize(false);
}

} /* namespace near_common */
