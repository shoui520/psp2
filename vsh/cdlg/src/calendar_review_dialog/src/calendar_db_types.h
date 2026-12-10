/*
 * Sony CalendarCore Wave 4A database core, account/auth, cipher, and DAO
 * class definitions reconstructed from vs0:sys/external/libcdlg_calendar_review.suprx.
 */
#ifndef CALENDAR_REVIEW_CALENDAR_DB_TYPES_H
#define CALENDAR_REVIEW_CALENDAR_DB_TYPES_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <common/shared_ptr.h>
#include <thread/thread.h>
#include <dbutil/connection.h>
#include <dbutil/rowid_result.h>
#include <dbutil/record.h>
#include <dbutil/value.h>

#include "calendar_core_types.h"
#include "calendar_sql_defs.h"

/* Concrete account/auth checker interface (calendar_app_auth_checker.cpp) */
class ICalendarAccountService {
public:
	virtual ~ICalendarAccountService() {}
	virtual int CheckAppAuthInfo() = 0;
};

/* ============================================================================
 * DB Core: CalendarDbConfig, CalendarDbHolder, CalendarDbPool,
 *          CalendarDbHandle, CalendarDbConnectionPool
 * ============================================================================ */

struct CalendarDbConfig {
	paf::string dbPath;		/* +0x00 (12B) */
	paf::string recoveryPath;	/* +0x0C (12B) */
	int32_t busyTimeoutMs;		/* +0x18 (4B) */
};

class CalendarDbHolder {
public:
	explicit CalendarDbHolder(const CalendarDbConfig &cfg);
	virtual ~CalendarDbHolder();

	static int Initialize(const CalendarDbConfig &cfg);
	static void Terminate();
	static dbutil::Connection *GetConnection(int mode);
	static void OnDbError(void *arg, int err);

	paf::string m_dbPath;			/* +0x04 (12B) */
	paf::string m_recoveryPath;		/* +0x10 (12B) */
	int32_t m_busyTimeoutMs;		/* +0x1C (4B) */
	dbutil::Connection m_connections[2];	/* +0x20 (2 * 184 = 368B) */

private:
	static CalendarDbHolder *s_instance;
	static paf::thread::RMutex s_lock;
};

class CalendarDbHandle {
public:
	explicit CalendarDbHandle(dbutil::Connection *conn);
	virtual ~CalendarDbHandle();

	virtual int Execute(const paf::string &sql, int count, const dbutil::Value *values,
			    dbutil::Result *result, SceInt64 *lastRowid, int *changes);

	int Execute(const paf::string &sql, SceInt64 *lastRowid, int *changes)
	{
		return Execute(sql, 0, NULL, NULL, lastRowid, changes);
	}
	int Execute(const paf::string &sql, dbutil::Result *result)
	{
		return Execute(sql, 0, NULL, result, NULL, NULL);
	}

	int GetChanges();
	SceInt64 GetLastInsertRowid();
	int Begin(int mode);
	int Commit();
	bool HasLowerPriorityWaiting();

	dbutil::Connection *m_conn;		/* +0x04 (4B) */
};

class CalendarDbPool {
public:
	struct ThreadConnEntry {
		SceUID thid;
		CalendarDbHandle *handle;
	};

	CalendarDbPool() {}
	virtual ~CalendarDbPool();

	static CalendarDbPool *Instance();
	static void DestroyInstance();

	bool CreateDefaultTables();
	int SetDbUserVersion(int version);
	bool EnsureDbFile(bool recreate);
	bool InitCalendarDb(bool recreate);
	bool Initialize(bool recreate);
	bool Terminate();

	CalendarDbHandle *FindHandle(SceUID thid);
	bool HasThreadHandle(SceUID thid);
	dbutil::Connection *GetConnection(int mode);
	void AddThreadHandle(SceUID thid, CalendarDbHandle *handle);
	bool RemoveThreadHandle(SceUID thid);
	bool HasLowerPriorityWaitingThread();

	paf::vector<ThreadConnEntry> m_entries;	/* +0x04 (16B) */

private:
	static CalendarDbPool *s_instance;
};

class CalendarDbConnectionPool {
public:
	CalendarDbConnectionPool();
	virtual ~CalendarDbConnectionPool();

	static CalendarDbConnectionPool *Instance();
	static void DestroyInstance();

	virtual paf::common::SharedPtr<CalendarDbHandle> AcquireHandle(int mode);
	virtual void ReleaseHandle(CalendarDbHandle *handle);

	paf::thread::Mutex m_mutex;		/* +0x08 (32B, 8-byte aligned) */

private:
	static CalendarDbConnectionPool *s_instance;
};

/* ============================================================================
 * Account & Authentication: CalendarAccountManager, ICalendarAuth,
 *   CalendarBasicAuth, CalendarOAuth2Auth, CalendarAuthToken, CalendarAccount
 * ============================================================================ */

class CalendarAuthCode {
public:
	explicit CalendarAuthCode(const paf::string &value);
	~CalendarAuthCode();

	const paf::string &GetString() const;

	paf::string m_value;
};

class CalendarAccessToken {
public:
	explicit CalendarAccessToken(const paf::string &value);
	~CalendarAccessToken() {}

	const paf::string &GetString() const;

	paf::string m_value;
};

class CalendarRefreshToken {
public:
	explicit CalendarRefreshToken(const paf::string &value);
	~CalendarRefreshToken() {}

	const paf::string &GetString() const;

	paf::string m_value;
};

class ICalendarAccountInit {
public:
	ICalendarAccountInit(const paf::string &user, const paf::string &domain,
			     int32_t providerType, const paf::string &path)
		: m_user(user)
		, m_domain(domain)
		, m_providerType(providerType)
		, m_path(path)
	{
	}
	virtual __attribute__((noinline)) ~ICalendarAccountInit() {}
	virtual const paf::string &GetUser() const { return m_user; }
	virtual const paf::string &GetDomain() const { return m_domain; }
	virtual const paf::string &GetPath() const { return m_path; }
	virtual int32_t GetProviderType() const { return m_providerType; }

	paf::string m_user;		/* +0x04 (12B) */
	paf::string m_domain;		/* +0x10 (12B) */
	int32_t m_providerType;		/* +0x1C (4B) */
	paf::string m_path;		/* +0x20 (12B) */
};

class CalendarBasicAccountInit : public ICalendarAccountInit {
public:
	CalendarBasicAccountInit(const paf::string &user, const paf::string &domain,
				 int32_t providerType, const paf::string &path,
				 const paf::string &password)
		: ICalendarAccountInit(user, domain, providerType, path)
		, m_password(password)
	{
	}
	virtual ~CalendarBasicAccountInit() {}

	paf::string m_password;		/* +0x2C (12B) */
};

class ICalendarAuth {
public:
	virtual ~ICalendarAuth() {}
	virtual int GetAuthType() const = 0;
};

class CalendarBasicAuth : public ICalendarAuth {
public:
	explicit CalendarBasicAuth(const paf::string &password);
	virtual ~CalendarBasicAuth() {}
	virtual int GetAuthType() const { return 1; }

	const paf::string &GetPassword() const { return m_password; }

	paf::string m_password;		/* +0x04 (12B) */
};

class CalendarOAuth2Auth : public ICalendarAuth {
public:
	CalendarOAuth2Auth(CalendarAccessToken *accessToken, CalendarRefreshToken *refreshToken);
	explicit CalendarOAuth2Auth(const paf::string &refreshToken);
	virtual ~CalendarOAuth2Auth();

	virtual int GetAuthType() const;
	virtual bool HasRefreshToken() const;

	void ClearTokens();
	void SetAccessToken(CalendarAccessToken *accessToken);
	CalendarAccessToken *GetAccessToken() const;
	CalendarRefreshToken *GetRefreshToken() const;
	const paf::string &GetClientId() const;
	paf::string GetClientSecret() const;
	void SetClientId(const paf::string &clientId);
	void SetClientSecret(const paf::string &clientSecret);

	CalendarAccessToken *m_accessToken;	/* +0x04 (4B) */
	CalendarRefreshToken *m_refreshToken;	/* +0x08 (4B) */
	paf::string m_clientId;			/* +0x0C (12B) */
	paf::string m_clientSecret;		/* +0x18 (12B) */
};

class CalendarAccount {
public:
	CalendarAccount();
	explicit CalendarAccount(const ICalendarAccountInit *init);
	CalendarAccount(const int64_t &accountId, const int32_t &providerType,
			const paf::string &user, const paf::string &domain,
			const paf::string &path, const paf::string &token);
	virtual ~CalendarAccount();

	int64_t GetAccountId() const { return m_accountId; }
	void SetAccountId(const int64_t &id) { m_accountId = id; }
	const int32_t &GetProviderType() const { return m_providerType; }
	void SetProviderType(int32_t type) { m_providerType = type; }
	const paf::string &GetPath() const { return m_path; }
	void SetPath(const paf::string &path) { m_path = path; }
	const paf::string &GetUser() const { return m_user; }
	void SetUser(const paf::string &user) { m_user = user; }
	const paf::string &GetDomain() const { return m_domain; }
	void SetDomain(const paf::string &domain) { m_domain = domain; }
	paf::common::SharedPtr<ICalendarAuth> GetAuth() const { return m_auth; }
	void SetAuth(const paf::common::SharedPtr<ICalendarAuth> &auth) { m_auth = auth; }

	int64_t m_accountId;				/* +0x08 (8B, 8-byte aligned) */
	paf::string m_user;				/* +0x10 (12B) */
	paf::string m_domain;				/* +0x1C (12B) */
	paf::string m_path;				/* +0x28 (12B) */
	int32_t m_providerType;				/* +0x34 (4B) */
	paf::common::SharedPtr<ICalendarAuth> m_auth;	/* +0x38 (8B) */
};

class CalendarAccountManager {
public:
	CalendarAccountManager() : m_service(NULL) {}
	virtual ~CalendarAccountManager();

	static CalendarAccountManager *Instance();
	static void DestroyInstance();

	ICalendarAccountService *GetAccountService();

	ICalendarAccountService *m_service;		/* +0x04 (4B) */

private:
	static CalendarAccountManager *s_instance;
};

/* ============================================================================
 * ValueCipher Wrappers (calendar_value_cipher.cpp)
 * ============================================================================ */

bool CalEncryptString(const paf::string &plain, SceSize outBufSize, void *outBuf,
		      SceSize *outLen, int cipherKind);
bool CalDecryptString(const void *encBuf, SceSize *encLen, paf::string &outPlain,
		      int cipherKind);

/* ============================================================================
 * Icon Image DAO (calendar_icon_image_dao.cpp)
 * ============================================================================ */

class IIconImageDao {
public:
	virtual ~IIconImageDao() {}
	virtual int InsertIcon(uint16_t calendarId, const void *data, SceSize size) = 0;
	virtual int FindIcon(uint16_t calendarId, void **outData, SceSize *outSize) = 0;
	virtual int DeleteIcon(uint16_t calendarId) = 0;
};

class IconImageDaoBase : public IIconImageDao {
public:
	IconImageDaoBase();
	virtual ~IconImageDaoBase();
	virtual int InsertIcon(uint16_t calendarId, const void *data, SceSize size) { return 0; }
	virtual int FindIcon(uint16_t calendarId, void **outData, SceSize *outSize) { return 0; }
	virtual int DeleteIcon(uint16_t calendarId) { return 0; }
};

class IIconImageDaoSql {
public:
	virtual ~IIconImageDaoSql() {}
	virtual int InsertIcon(uint16_t calendarId, const void *data, SceSize size) = 0;
	virtual int FindIcon(uint16_t calendarId, void **outData, SceSize *outSize) = 0;
	virtual int DeleteIcon(uint16_t calendarId) = 0;
};

class IconImageDaoSql : public IIconImageDaoSql {
public:
	IconImageDaoSql();
	virtual ~IconImageDaoSql();

	virtual int InsertIcon(uint16_t calendarId, const void *data, SceSize size);
	virtual int FindIcon(uint16_t calendarId, void **outData, SceSize *outSize);
	virtual int DeleteIcon(uint16_t calendarId);

private:
	int EnsureTable(const paf::string &tableName);
	int InsertIconImpl(uint16_t calendarId, const void *data, SceSize size);
	int FindIconImpl(uint16_t calendarId, void **outData, SceSize *outSize);
	int DeleteIconImpl(uint16_t calendarId);
};

class IconImageDaoProxy : public IconImageDaoBase {
public:
	IconImageDaoProxy();
	virtual ~IconImageDaoProxy();

	virtual int InsertIcon(uint16_t calendarId, const void *data, SceSize size);
	virtual int FindIcon(uint16_t calendarId, void **outData, SceSize *outSize);
	virtual int DeleteIcon(uint16_t calendarId);

	IIconImageDaoSql *m_impl;		/* +0x04 (4B) */
};

/* ============================================================================
 * Account DAO (calendar_account_dao.cpp)
 * ============================================================================ */

struct AccountAuthBlob {
	uint8_t data[1024];
	SceSize len;
};

class IAccountDao {
public:
	virtual ~IAccountDao() {}
	virtual int InsertAccount(CalendarAccount *account) = 0;
	virtual int GetAllAccounts(paf::vector<CalendarAccount> *outAccounts) = 0;
	virtual int GetAccountById(int64_t accountId, CalendarAccount *outAccount) = 0;
	virtual int UpdateAccountToken(int64_t accountId, const CalendarAccount *account) = 0;
	virtual int DeleteAccount(int64_t accountId) = 0;
};

class AccountDaoBase : public IAccountDao {
public:
	AccountDaoBase();
	virtual ~AccountDaoBase();

	virtual int InsertAccount(CalendarAccount *account);
	virtual int GetAllAccounts(paf::vector<CalendarAccount> *outAccounts);
	virtual int GetAccountById(int64_t accountId, CalendarAccount *outAccount);
	virtual int UpdateAccountToken(int64_t accountId, const CalendarAccount *account);
	virtual int DeleteAccount(int64_t accountId);
};

class AccountDaoImpl : public AccountDaoBase {
public:
	AccountDaoImpl();
	virtual ~AccountDaoImpl();

	virtual int InsertAccount(CalendarAccount *account);
	virtual int GetAllAccounts(paf::vector<CalendarAccount> *outAccounts);
	virtual int GetAccountById(int64_t accountId, CalendarAccount *outAccount);
	virtual int UpdateAccountToken(int64_t accountId, const CalendarAccount *account);
	virtual int DeleteAccount(int64_t accountId);

private:
	int EnsureTable(paf::common::SharedPtr<CalendarDbHandle> handle,
			const paf::string &tableName);
	int GetAllAccountsImpl(paf::vector<CalendarAccount> *outAccounts);
	int GetAccountByIdImpl(int64_t accountId, CalendarAccount *outAccount);
	int InsertAccountImpl(CalendarAccount *account);
	int DeleteAccountImpl(int64_t accountId);
	int UpdateAccountTokenImpl(int64_t accountId, const CalendarAccount *account);
	bool EncryptAccountAuth(const CalendarAccount *account, AccountAuthBlob *outBlob);
	bool DecryptAccountAuth(AccountAuthBlob *blob, paf::string &outToken);

	paf::string m_tablePrefix;		/* +0x04 (12B) */
};

class AccountDaoLocator {
public:
	AccountDaoLocator() : m_dao(NULL) {}
	virtual ~AccountDaoLocator();

	static AccountDaoLocator *Instance();
	static bool DestroyInstance();

	IAccountDao *GetDao();

	IAccountDao *m_dao;			/* +0x04 (4B) */

private:
	static AccountDaoLocator *s_instance;
};

/* ============================================================================
 * Calendar Collection / App State / App Auth DAO (calendar_collection_dao.cpp)
 * ============================================================================ */

struct CalendarAppState {
	int64_t id;				/* +0x00 (8B) */
	bool isInitFinished;			/* +0x08 (1B) */
	bool isOperatingRecommended;		/* +0x09 (1B) */
	bool isNotifiedRecommended;		/* +0x0A (1B) */
	bool existUnseenRecommended;		/* +0x0B (1B) */
};

struct CalendarAppAuthInfo {
	paf::string openPsid;			/* +0x00 (12B) */
	paf::string npAccountId;		/* +0x0C (12B) */
};

class ICalendarCollectionDao {
public:
	virtual ~ICalendarCollectionDao() {}
	virtual int InsertCollection(CalendarCollection *col) = 0;
	virtual int GetCollectionsByAccountId(int64_t accountId,
					      paf::vector<CalendarCollection> *outCols) = 0;
	virtual int GetCollectionsByFilter(CalendarFilter *filter,
					   paf::vector<CalendarCollection> *outCols) = 0;
	virtual int UpdateCollection(uint16_t calendarId, const CalendarCollection *col,
				     int updateKind) = 0;
	virtual int DeleteCollection(uint16_t calendarId) = 0;
	virtual int UnusedSlot() = 0;
	virtual int GetAppState(CalendarAppState *outState) = 0;
	virtual int InsertAppState(const CalendarAppState *state) = 0;
	virtual int UpdateAppStateFlag(const CalendarAppState *state, int flagIndex) = 0;
	virtual int GetAppAuthInfo(CalendarAppAuthInfo *outInfo) = 0;
	virtual int InsertAppAuthInfo(const CalendarAppAuthInfo *info) = 0;
	virtual int UpdateAppAuthInfo(const CalendarAppAuthInfo *info) = 0;
};

class CalendarCollectionDaoBase : public ICalendarCollectionDao {
public:
	CalendarCollectionDaoBase();
	virtual ~CalendarCollectionDaoBase();

	virtual int InsertCollection(CalendarCollection *col);
	virtual int GetCollectionsByAccountId(int64_t accountId,
					      paf::vector<CalendarCollection> *outCols);
	virtual int GetCollectionsByFilter(CalendarFilter *filter,
					   paf::vector<CalendarCollection> *outCols);
	virtual int UpdateCollection(uint16_t calendarId, const CalendarCollection *col,
				     int updateKind);
	virtual int DeleteCollection(uint16_t calendarId);
	virtual int UnusedSlot();
	virtual int GetAppState(CalendarAppState *outState);
	virtual int InsertAppState(const CalendarAppState *state);
	virtual int UpdateAppStateFlag(const CalendarAppState *state, int flagIndex);
	virtual int GetAppAuthInfo(CalendarAppAuthInfo *outInfo);
	virtual int InsertAppAuthInfo(const CalendarAppAuthInfo *info);
	virtual int UpdateAppAuthInfo(const CalendarAppAuthInfo *info);
};

class CalendarCollectionDaoImpl : public CalendarCollectionDaoBase {
public:
	CalendarCollectionDaoImpl();
	virtual ~CalendarCollectionDaoImpl();

	virtual int InsertCollection(CalendarCollection *col);
	virtual int GetCollectionsByAccountId(int64_t accountId,
					      paf::vector<CalendarCollection> *outCols);
	virtual int GetCollectionsByFilter(CalendarFilter *filter,
					   paf::vector<CalendarCollection> *outCols);
	virtual int UpdateCollection(uint16_t calendarId, const CalendarCollection *col,
				     int updateKind);
	virtual int DeleteCollection(uint16_t calendarId);
	virtual int GetAppState(CalendarAppState *outState);
	virtual int InsertAppState(const CalendarAppState *state);
	virtual int UpdateAppStateFlag(const CalendarAppState *state, int flagIndex);
	virtual int GetAppAuthInfo(CalendarAppAuthInfo *outInfo);
	virtual int InsertAppAuthInfo(const CalendarAppAuthInfo *info);
	virtual int UpdateAppAuthInfo(const CalendarAppAuthInfo *info);

private:
	paf::string FormatCollectionTextCol(int colId, const CalendarCollection *col);
	int64_t GetCollectionIntCol(int colId, const CalendarCollection *col);
	int BuildInsertCollectionSql(paf::string &sql, dbutil::Value *values,
				     paf::string *textBufs, const paf::string &tableName,
				     const CalendarCollection *col, const int32_t *colIds,
				     int colCount);
	int InsertCollectionImpl(CalendarCollection *col);
	int SetCollectionField(const dbutil::Value *val, int colId, CalendarCollection *col);
	int ReadCollectionRecord(dbutil::RefPtr<dbutil::Record> &rec, const int32_t *colIds,
				 unsigned int colCount, CalendarCollection *col);
	int ReadCollectionResults(dbutil::RowidResult &result, const int32_t *colIds,
				  unsigned int colCount,
				  paf::vector<CalendarCollection> *outCols);
	int AppendOrderByAsc(const paf::string &colName, paf::string &sql);
	int AppendAccountIdWhere(const paf::vector<int64_t> &accountIds, paf::string &sql);
	int BuildSelectSql(paf::string &sql, const paf::string &tableName,
			   const int32_t *colIds, int colCount);
	int GetCollectionsByAccountIdImpl(int64_t accountId,
					  paf::vector<CalendarCollection> *outCols);
	int AppendFilterWhere(CalendarFilter *filter, paf::string &sql);
	int GetCollectionsByFilterImpl(CalendarFilter *filter,
				       paf::vector<CalendarCollection> *outCols);
	int AppendCalendarIdWhere(const uint16_t &calendarId, paf::string &sql);
	int BuildUpdateCollectionSql(paf::string &sql, dbutil::Value *values,
				     paf::string *textBufs, const paf::string &tableName,
				     const CalendarCollection *col, const int32_t *colIds,
				     int colCount);
	int UpdateCollectionImpl(uint16_t calendarId, const CalendarCollection *col,
				 int updateKind);
	int DeleteCollectionImpl(uint16_t calendarId);

	int GetAppStateImpl(CalendarAppState *outState);
	int BindAppStateValue(dbutil::Value *val, const CalendarAppState *state, int colId);
	int BuildInsertAppStateSql(paf::string &sql, dbutil::Value *values,
				   const paf::string &tableName,
				   const CalendarAppState *state, const int32_t *colIds,
				   int colCount);
	int InsertAppStateImpl(const CalendarAppState *state);
	int BuildUpdateAppStateSql(paf::string &sql, dbutil::Value *val,
				   const paf::string &tableName,
				   const CalendarAppState *state, int colId);
	int UpdateAppStateFlagImpl(const CalendarAppState *state, int flagIndex);

	int GetAppAuthInfoImpl(CalendarAppAuthInfo *outInfo);
	int BindAppAuthValue(dbutil::Value *val, paf::string *textBuf, void *encBuf,
			     const CalendarAppAuthInfo *info, int colId);
	int BuildInsertAppAuthSql(paf::string &sql, dbutil::Value *values,
				  paf::string *textBufs, void *encBuf,
				  const paf::string &tableName,
				  const CalendarAppAuthInfo *info, const int32_t *colIds,
				  int colCount);
	int InsertAppAuthInfoImpl(const CalendarAppAuthInfo *info);
	int BuildUpdateAppAuthSql(paf::string &sql, dbutil::Value *values,
				  paf::string *textBufs, void *encBuf,
				  const paf::string &tableName,
				  const CalendarAppAuthInfo *info, const int32_t *colIds,
				  int colCount);
	int UpdateAppAuthInfoImpl(const CalendarAppAuthInfo *info);

	paf::string m_name;			/* +0x04 (12B) */
};

/* ============================================================================
 * Log Temp DAO & Locator (calendar_log_tmp_dao.cpp / calendar_value_cipher.cpp)
 * ============================================================================ */

class ICalendarLogPayload {
public:
	virtual ~ICalendarLogPayload() {}
	virtual paf::string GetPayload() const = 0;
	virtual void SetPayload(const paf::string &data) = 0;
};

class CalendarLogPayload : public ICalendarLogPayload {
public:
	CalendarLogPayload() : m_data("") {}
	virtual ~CalendarLogPayload() {}
	virtual paf::string GetPayload() const { return m_data; }
	virtual void SetPayload(const paf::string &data) { m_data = data; }

	paf::string m_data;			/* +0x04 (12B) */
};

class ICalendarLogDest {
public:
	virtual ~ICalendarLogDest() {}
	virtual int32_t GetType() const = 0;
	virtual paf::string GetDest() const = 0;
	virtual bool IsValid() const = 0;
	virtual void SetType(const int32_t &type) = 0;
	virtual void SetDest(const paf::string &dest) = 0;
};

class CalendarLogDest : public ICalendarLogDest {
public:
	CalendarLogDest() : m_type(0), m_dest(""), m_valid(true) {}
	CalendarLogDest(const int32_t &type, const paf::string &dest, bool valid)
		: m_type(type)
		, m_dest(dest)
		, m_valid(valid)
	{
	}
	virtual ~CalendarLogDest() {}
	virtual int32_t GetType() const { return m_type; }
	virtual paf::string GetDest() const { return m_dest; }
	virtual bool IsValid() const { return m_valid; }
	virtual void SetType(const int32_t &type) { m_type = type; }
	virtual void SetDest(const paf::string &dest) { m_dest = dest; }

	int32_t m_type;				/* +0x04 (4B) */
	paf::string m_dest;			/* +0x08 (12B) */
	bool m_valid;				/* +0x14 (1B) */
};

struct CalendarLogTmpEntry {
	CalendarLogTmpEntry() : id(0) {}

	paf::common::SharedPtr<CalendarLogPayload> payload;	/* +0x00 (8B) */
	paf::common::SharedPtr<CalendarLogDest> dest;		/* +0x08 (8B) */
	paf::string timestamp;					/* +0x10 (12B) */
	int64_t id;						/* +0x20 (8B, aligned 8) */
};
PAF_VECTOR_NOINLINE_PUSH_BACK(CalendarLogTmpEntry, paf::allocator<CalendarLogTmpEntry>)

struct CalendarLogInsertRow {
	int32_t type;				/* +0x00 (4B) */
	paf::string dest;			/* +0x04 (12B) */
	paf::string timestamp;			/* +0x10 (12B) */
	paf::string data;			/* +0x1C (12B) */
};

class ILogTmpDao {
public:
	virtual ~ILogTmpDao() {}
	virtual int SaveLog(paf::common::SharedPtr<CalendarLogPayload> payload,
			    paf::common::SharedPtr<CalendarLogDest> dest) = 0;
	virtual int GetAllLogs(paf::vector<CalendarLogTmpEntry> *outEntries) = 0;
	virtual int DeleteLogById(const int64_t &id) = 0;
};

class LogTmpDaoBase : public ILogTmpDao {
public:
	LogTmpDaoBase();
	virtual ~LogTmpDaoBase();

	virtual int GetAllLogs(paf::vector<CalendarLogTmpEntry> *outEntries) { return 0; }
	virtual int DeleteLogById(const int64_t &id) { return 0; }
};

class LogTmpDaoImpl : public LogTmpDaoBase {
public:
	LogTmpDaoImpl();
	virtual ~LogTmpDaoImpl();

	virtual int SaveLog(paf::common::SharedPtr<CalendarLogPayload> payload,
			    paf::common::SharedPtr<CalendarLogDest> dest);
	virtual int GetAllLogs(paf::vector<CalendarLogTmpEntry> *outEntries);
	virtual int DeleteLogById(const int64_t &id);

private:
	paf::string FormatLogField(int colId, const CalendarLogInsertRow &row);
	void BuildInsertLogSql(const paf::string &tableName, const int32_t *colIds,
			       int colCount, const CalendarLogInsertRow &row,
			       paf::string &outSql);
	int InsertLogRecord(paf::common::SharedPtr<CalendarLogPayload> payload,
			    paf::common::SharedPtr<CalendarLogDest> dest,
			    const paf::string &sqlTimestamp);
	int SetEntryField(const dbutil::Value *val, int colId, CalendarLogTmpEntry *entry);
	int ReadLogRecord(dbutil::RefPtr<dbutil::Record> &rec, const int32_t *colIds,
			  unsigned int colCount, CalendarLogTmpEntry *entry);
	int ReadLogRow(dbutil::RowidResult &result, const int32_t *colIds, int colCount,
		       int rowIndex, CalendarLogTmpEntry *entry);
	void BuildSelectLogSql(const paf::string &tableName, const int32_t *colIds,
			       int colCount, paf::string &outSql);
	int GetAllLogsImpl(paf::vector<CalendarLogTmpEntry> *outEntries);
	void BuildDeleteLogSql(const paf::string &tableName, const int64_t &id,
			       paf::string &outSql);
	int DeleteLogByIdImpl(const int64_t &id);
};

class CalendarLogDaoLocator {
public:
	CalendarLogDaoLocator() : m_logSenderDao(NULL), m_logTmpDao(NULL) {}
	virtual ~CalendarLogDaoLocator();

	static CalendarLogDaoLocator *Instance();
	static void DestroyInstance();

	ILogTmpDao *GetDao(const int32_t &kind);

	ILogTmpDao *m_logSenderDao;		/* +0x04 (4B) */
	ILogTmpDao *m_logTmpDao;		/* +0x08 (4B) */

private:
	static CalendarLogDaoLocator *s_instance;
};

/* Layout verification checks against Sony's 3.650.011-CEX binary */
typedef char CalendarDbPoolSizeCheck[sizeof(CalendarDbPool) == 20 ? 1 : -1];
typedef char CalendarDbHolderSizeCheck[sizeof(CalendarDbHolder) == 400 ? 1 : -1];
typedef char CalendarDbHandleSizeCheck[sizeof(CalendarDbHandle) == 8 ? 1 : -1];
typedef char CalendarDbConnPoolSizeCheck[sizeof(CalendarDbConnectionPool) == 40 ? 1 : -1];
typedef char CalendarAccountSizeCheck[sizeof(CalendarAccount) == 64 ? 1 : -1];
typedef char CalendarBasicAuthSizeCheck[sizeof(CalendarBasicAuth) == 16 ? 1 : -1];
typedef char CalendarOAuth2AuthSizeCheck[sizeof(CalendarOAuth2Auth) == 36 ? 1 : -1];
typedef char CalendarLogPayloadSizeCheck[sizeof(CalendarLogPayload) == 16 ? 1 : -1];
typedef char CalendarLogDestSizeCheck[sizeof(CalendarLogDest) == 24 ? 1 : -1];
typedef char CalendarLogTmpEntrySizeCheck[sizeof(CalendarLogTmpEntry) == 40 ? 1 : -1];
typedef char CalendarAppStateSizeCheck[sizeof(CalendarAppState) == 16 ? 1 : -1];
typedef char CalendarAppAuthInfoSizeCheck[sizeof(CalendarAppAuthInfo) == 24 ? 1 : -1];

#endif /* CALENDAR_REVIEW_CALENDAR_DB_TYPES_H */
