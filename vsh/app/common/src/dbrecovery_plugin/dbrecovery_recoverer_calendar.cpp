/*
 * SceDbRecoveryPlugin: the recoverer of the calendar's database.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <std/string>
#include <std/vector>
#include <sqlite3.h>
#include <rtc/rtc.h>
#include <std/stdlib.h>
#include <regmgr/regmgr.h>
#include <dbutil/connection.h>
#include <dbutil/statement.h>
#include <dbutil/record.h>
#include <dbutil/rowid_result.h>
#include "dbrecovery_recoverer.h"
#include "value_cipher.h"

/* the versions the tables changed at */
#define DB_CALENDAR_VERSION_1		1
#define DB_CALENDAR_VERSION_2		2

#define DB_CALENDAR_UPGRADE_1_COUNT	3
#define DB_CALENDAR_UPGRADE_2_COUNT	3

/* the tables made again with other columns, and their columns */
static const paf::string s_friendInfoTable("tbl_calendar_friend_info");
static const paf::string s_friendInfoId("id");
static const paf::string s_friendInfoOnlineId("online_id");
static const paf::string s_serviceCountryTable("tbl_operating_calendar_service_country");
static const paf::string s_serviceCountryId("id");
static const paf::string s_serviceCountryCode("country_code");
static const paf::string s_serviceCountryNotification("notification");
static const paf::string s_authInfoTable("tbl_app_authentication_info");
static const paf::string s_authInfoId("id");
static const paf::string s_authInfoOpenPsid("open_psid");
static const paf::string s_authInfoNpAccountId("np_account_id");

/* version 1 */
static const char *s_calendarUpgrade1[DB_CALENDAR_UPGRADE_1_COUNT] = {
	"ALTER TABLE tbl_app_authentication_info ADD COLUMN np_account_id TEXT",
	"ALTER TABLE tbl_application_state ADD COLUMN is_operating_recommended_calendar INTEGER",
	"ALTER TABLE tbl_application_state ADD COLUMN is_notified_recommended_calendar INTEGER",
};

/* version 2 */
static const char *s_calendarUpgrade2[DB_CALENDAR_UPGRADE_2_COUNT] = {
	"ALTER TABLE tbl_application_state ADD COLUMN exist_unseen_recommended_calendar INTEGER",
	"UPDATE tbl_application_state SET exist_unseen_recommended_calendar = '0'",
	"CREATE TABLE IF NOT EXISTS tbl_log_tmp (id INTEGER PRIMARY KEY AUTOINCREMENT UNIQUE, type "
	"INTEGER, destination TEXT, time_stamp TEXT, data TEXT)",
};

/* the calendar application, whose key the values kept enciphered are under */
static char s_calendarTitleId[] = "NPXS10091_00001";

/* the longest online ID and country code kept */
#define DB_CALENDAR_ONLINE_ID_MAX	128
#define DB_CALENDAR_COUNTRY_CODE_MAX	6

/* a row of tbl_calendar_friend_info */
struct DbCalendarFriend {
	inline __attribute__((always_inline)) ~DbCalendarFriend()
	{
	}

	SceInt64 id;
	paf::string onlineId;
};

/* a row of tbl_operating_calendar_service_country */
struct DbCalendarCountry {
	inline __attribute__((always_inline)) ~DbCalendarCountry()
	{
	}

	SceInt64 id;
	paf::string countryCode;
	SceInt64 notification;
};

/* the row of tbl_app_authentication_info */
struct DbCalendarAuthInfo {
	inline __attribute__((always_inline)) ~DbCalendarAuthInfo()
	{
	}

	SceInt64 id;
	paf::string openPsid;
	paf::string npAccountId;
};

/* a column of a table to make */
struct DbCalendarColumn {
	DbCalendarColumn(const paf::string &columnName, const paf::string &columnType, bool isPrimaryKey,
			 bool isUnique)
		: name(columnName), type(columnType), primaryKey(isPrimaryKey), unique(isUnique)
	{
	}

	inline __attribute__((always_inline)) ~DbCalendarColumn()
	{
	}

	paf::string name;
	paf::string type;
	bool primaryKey;
	bool unique;
};

/* Sony's build keeps the column list's members out of line */
namespace paf {
template<> __attribute__((noinline)) vector<DbCalendarColumn, allocator<DbCalendarColumn> >::~vector()
{
	typedef DbCalendarColumn _Elem;
	PAF_VECTOR_DESTROY_ALL
}
}
PAF_VECTOR_NOINLINE_COPY(DbCalendarColumn)
PAF_VECTOR_NOINLINE_PUSH_BACK(DbCalendarColumn, paf::allocator<DbCalendarColumn>)
PAF_VECTOR_INLINE_DTOR(DbCalendarFriend)
PAF_VECTOR_INLINE_DTOR(paf::string)
PAF_VECTOR_INLINE_DTOR(DbCalendarCountry)
PAF_VECTOR_NOINLINE_PUSH_BACK(DbCalendarFriend, paf::allocator<DbCalendarFriend>)
PAF_VECTOR_NOINLINE_PUSH_BACK(DbCalendarCountry, paf::allocator<DbCalendarCountry>)

int dbCalendarConvertFriendTables(dbutil::Connection *connection);
int dbCalendarConvertSyncTables(dbutil::Connection *connection);

extern "C" int SceNpManager_CFAEB050(void *sessionId);

/* reads the friends the calendar knows */
int dbCalendarLoadFriends(dbutil::Connection *connection, paf::vector<DbCalendarFriend> *friends)
{
	int ret = 0;
	paf::string sql("SELECT id, online_id FROM tbl_calendar_friend_info");
	dbutil::RowidResult result;

	result.Prepare(sql, 0, NULL);

	int err = connection->Execute(sql, 0, NULL, &result, NULL, NULL);

	if (err != 0) {
		ret = err;
	} else {
		int count = result.m_rowCount;

		for (int i = 0; i < count; i++) {
			paf::string columns("");

			columns.append(s_friendInfoId);
			columns += ", ";
			columns.append(s_friendInfoOnlineId);

			SceInt64 rowid = result.GetRowid(i);
			dbutil::RefPtr<dbutil::Record> record;

			err = result.OpenRecord(rowid, columns, &record);
			if (err == 0 && record.Get() != NULL) {
				DbCalendarFriend friendInfo;
				dbutil::Value value;

				err = record->GetValue(s_friendInfoId, &value);
				if (err != 0 || value.type != SQLITE_INTEGER) {
					ret = err;
					break;
				}
				friendInfo.id = value.data.integer;
				err = record->GetValue(s_friendInfoOnlineId, &value);
				if (err != 0 || value.type != SQLITE_TEXT) {
					ret = err;
					break;
				}
				if (sce_paf_strlen(value.data.text) <= DB_CALENDAR_ONLINE_ID_MAX)
					friendInfo.onlineId = value.data.text;
				friends->push_back(friendInfo);
			} else {
				ret = err;
				break;
			}
		}
	}
	return ret;
}

/* reads the countries the calendar's service runs in */
int dbCalendarLoadCountries(dbutil::Connection *connection, paf::vector<DbCalendarCountry> *countries)
{
	int ret = 0;
	paf::string idColumn("id");
	paf::string countryCodeColumn("country_code");
	paf::string notificationColumn("notification");
	paf::string sql("SELECT * FROM tbl_operating_calendar_service_country");
	dbutil::RowidResult result;

	result.Prepare(sql, 0, NULL);

	int err = connection->Execute(sql, 0, NULL, &result, NULL, NULL);

	if (err != 0) {
		ret = err;
	} else {
		int count = result.m_rowCount;

		for (int i = 0; i < count; i++) {
			paf::string columns("");

			columns.append(idColumn);
			columns += ", ";
			columns.append(countryCodeColumn);
			columns += ", ";
			columns.append(notificationColumn);

			SceInt64 rowid = result.GetRowid(i);
			dbutil::RefPtr<dbutil::Record> record;

			err = result.OpenRecord(rowid, columns, &record);
			if (err == 0 && record.Get() != NULL) {
				DbCalendarCountry country;
				dbutil::Value value;

				err = record->GetValue(idColumn, &value);
				if (err != 0 || value.type != SQLITE_INTEGER) {
					ret = err;
					break;
				}
				country.id = value.data.integer;
				err = record->GetValue(countryCodeColumn, &value);
				if (err != 0 || value.type != SQLITE_TEXT) {
					ret = err;
					break;
				}
				if (sce_paf_strlen(value.data.text) <= DB_CALENDAR_COUNTRY_CODE_MAX)
					country.countryCode = value.data.text;
				err = record->GetValue(notificationColumn, &value);
				if (err != 0 || value.type != SQLITE_INTEGER) {
					ret = err;
					break;
				}
				country.notification = value.data.integer;
				countries->push_back(country);
			} else {
				ret = err;
				break;
			}
		}
	}
	return ret;
}

#define DB_CALENDAR_VALUE_SIZE		0x400

/* An enciphered column's value in the clear: at most a buffer's worth less the terminator. */
__attribute__((noinline)) bool dbCalendarDecodeValue(const paf::string &value, const char *seed,
						       SceSize seedSize, void *data, SceSize *dataSize)
{
	ValueCipher cipher(seed, seedSize, VALUE_CIPHER_AES_CHAIN);
	bool decoded = cipher.Decode(value, paf::string(seed));

	if (decoded) {
		SceSize size;
		const unsigned char *clear = cipher.GetData(&size);

		if (size != 0 && size < DB_CALENDAR_VALUE_SIZE - 1) {
			sce_paf_memset(data, 0, DB_CALENDAR_VALUE_SIZE);
			sce_paf_memcpy(data, clear, size);
			*dataSize = size;
		}
	}
	return decoded;
}

int dbCalendarDropTable(dbutil::Connection *connection, const paf::string &table)
{
	return connection->Execute("DROP TABLE " + table, 0, NULL, NULL, NULL, NULL);
}

/* makes a table of the columns given, unless it is there */
int dbCalendarCreateTable(dbutil::Connection *connection, const paf::string &table,
			  paf::vector<DbCalendarColumn> columns)
{
	paf::string sql("CREATE TABLE IF NOT EXISTS " + table + " (");

	for (paf::vector<DbCalendarColumn>::iterator it = columns.begin(); it != columns.end(); ++it) {
		if (it != columns.begin())
			sql += ", ";
		sql.append(it->name);
		sql += " ";
		sql.append(it->type);
		if (it->primaryKey)
			sql += " PRIMARY KEY AUTOINCREMENT";
		if (it->unique)
			sql += " UNIQUE";
	}
	sql += ")";
	return connection->Execute(sql, 0, NULL, NULL, NULL, NULL);
}

/* the online ID goes in as it is kept from now on: enciphered */
int dbCalendarInsertFriend(dbutil::Connection *connection, SceInt64 id, const void *onlineId,
			   int size)
{
	paf::string sql("INSERT INTO " + s_friendInfoTable + " (id, online_id) VALUES (?,?)");
	dbutil::Value values[2];

	values[0].type = SQLITE_INTEGER;
	values[0].data.integer = id;
	values[1].type = SQLITE_BLOB;
	values[1].data.blob = onlineId;
	values[1].size = size;
	return connection->Execute(sql, 2, values, NULL, NULL, NULL);
}

/* makes a table anew of the columns given */
static inline int dbCalendarRemakeTable(dbutil::Connection *connection, const paf::string &table,
					paf::vector<DbCalendarColumn> columns)
{
	int ret = dbCalendarDropTable(connection, table);

	if (ret == 0)
		ret = dbCalendarCreateTable(connection, table, columns);
	return ret;
}

/*
 * Version 1 keeps the friends' online IDs as the calendar application's key enciphers them,
 * and the countries the service runs in as two flags of the application's state.
 */
int dbCalendarConvertFriendTables(dbutil::Connection *connection)
{
	paf::vector<DbCalendarFriend> friends;
	int ret = dbCalendarLoadFriends(connection, &friends);

	if (ret == 0) {
		paf::vector<DbCalendarColumn> columns;

		columns.push_back(DbCalendarColumn("id", "INTEGER", true, false));
		columns.push_back(DbCalendarColumn("online_id", "BLOB", false, true));
		ret = dbCalendarRemakeTable(connection, s_friendInfoTable, columns);
		if (ret == 0) {
			for (paf::vector<DbCalendarFriend>::iterator it = friends.begin(); it != friends.end();
			     ++it) {
				unsigned char onlineId[DB_CALENDAR_VALUE_SIZE];
				SceSize size;

				sce_paf_memset(onlineId, 0, sizeof(onlineId));
				size = 0;
				if (dbCalendarDecodeValue(it->onlineId, s_calendarTitleId, sizeof(s_calendarTitleId),
							  onlineId, &size)
				    && dbCalendarInsertFriend(connection, it->id, onlineId, size) != 0)
					break;
			}
		}
	}

	paf::vector<DbCalendarCountry> countries;

	ret = dbCalendarLoadCountries(connection, &countries);
	if (ret == 0) {
		ret = dbCalendarDropTable(connection, paf::string("tbl_operating_calendar_service_country"));
		if (ret == 0) {
			paf::string country("");
			char code[3] = { 0, 0, 0 };

			ret = sceRegMgrGetKeyStr("/CONFIG/NP", "country", code, sizeof(code));
			if (ret != 0)
				sce_paf_printf_dummy();
			else
				country = code;
			if (ret == 0) {
				int notified = 0;
				int operating = 0;

				for (paf::vector<DbCalendarCountry>::iterator it = countries.begin();
				     it != countries.end(); ++it) {
					if (it->notification > 0)
						notified = (int)it->notification;
					if (sce_paf_strcmp(it->countryCode.c_str(), country.c_str()) == 0)
						operating = 1;
				}

				paf::string sql("UPDATE tbl_application_state SET is_operating_recommended_calendar = ?, "
						"is_notified_recommended_calendar = ?");
				dbutil::Value values[2];

				values[0].type = SQLITE_INTEGER;
				values[0].data.integer = operating;
				values[1].type = SQLITE_INTEGER;
				values[1].data.integer = notified;
				ret = connection->Execute(sql, 2, values, NULL, NULL, NULL);
			}
		}
	}
	return ret;
}

/* reads the material IDs of the calendars kept in step with the server */
int dbCalendarLoadSyncMaterialIds(dbutil::Connection *connection, paf::vector<paf::string> *materialIds)
{
	int ret = 0;
	paf::string sql("SELECT id, mtrl_id FROM tbl_calendar_calendar_collection WHERE is_sync = '1' AND "
			"account_id = '2'");
	paf::string materialIdColumn("mtrl_id");
	dbutil::RowidResult result;
	int err = connection->Execute(sql, 0, NULL, &result, NULL, NULL);

	if (err != 0) {
		ret = err;
	} else {
		int count = result.m_rowCount;

		for (int i = 0; i < count; i++) {
			paf::string columns("");

			columns.append(materialIdColumn);

			SceInt64 rowid = result.GetRowid(i);
			dbutil::RefPtr<dbutil::Record> record;

			err = result.OpenRecord(rowid, columns, &record);
			if (err == 0 && record.Get() != NULL) {
				dbutil::Value value;

				err = record->GetValue(materialIdColumn, &value);
				if (err != 0 || value.type != SQLITE_TEXT) {
					ret = err;
					break;
				}
				materialIds->push_back(paf::string(value.data.text));
			} else {
				ret = err;
				break;
			}
		}
	}
	return ret;
}

#define DB_CALENDAR_SESSION_ID_SIZE	32

/* what SceNpManager gives for the session with the server */
struct DbCalendarSessionId {
	unsigned char data[DB_CALENDAR_SESSION_ID_SIZE];
};

/* the query that tells the server a calendar is no longer kept in step */
int dbCalendarMakeUnsyncQuery(const paf::string &materialId, paf::string *query)
{
	paf::string country("");
	char countryCode[3] = { 0, 0, 0 };
	int ret = sceRegMgrGetKeyStr("/CONFIG/NP", "country", countryCode, sizeof(countryCode));

	if (ret != 0) {
		sce_paf_printf_dummy();
		return ret;
	}
	country = countryCode;

	paf::string language("");
	char languageCode[6] = { 0, 0, 0, 0, 0, 0 };

	ret = sceRegMgrGetKeyStr("/CONFIG/NP", "lang", languageCode, sizeof(languageCode));
	if (ret != 0) {
		sce_paf_printf_dummy();
		return ret;
	}
	language = languageCode;

	paf::string session("");
	DbCalendarSessionId sessionId;

	ret = SceNpManager_CFAEB050(&sessionId);
	if (ret < 0) {
		sce_paf_printf_dummy();
		return ret;
	}

	char sessionText[DB_CALENDAR_SESSION_ID_SIZE * 2 + 1];

	for (int i = 0; i < DB_CALENDAR_SESSION_ID_SIZE; i++)
		sce_paf_snprintf(&sessionText[i * 2], 3, "%02X", sessionId.data[i]);
	sessionText[sizeof(sessionText) - 1] = '\0';
	session = sessionText;
	*query = "c=" + country + "&l=" + language + "&sid=" + session + "&matid=" + materialId
		 + "&e=40001";
	return ret;
}

/* keeps a request to the calendar's server for the calendar application to send */
int dbCalendarInsertLog(dbutil::Connection *connection, SceInt64 type, const paf::string &destination,
			const paf::string &timeStamp, const paf::string &data)
{
	paf::string sql("INSERT INTO tbl_log_tmp (type, destination, time_stamp, data) VALUES (?,?,?,?)");
	dbutil::Value values[4];

	values[0].data.integer = type;
	values[0].type = SQLITE_INTEGER;
	values[1].type = SQLITE_TEXT;
	values[1].data.text = destination.c_str();
	values[1].size = destination.size();
	values[2].type = SQLITE_TEXT;
	values[2].data.text = timeStamp.c_str();
	values[2].size = timeStamp.size();
	values[3].type = SQLITE_TEXT;
	values[3].data.text = data.c_str();
	values[3].size = data.size();
	return connection->Execute(sql, 4, values, NULL, NULL, NULL);
}

#define DB_CALENDAR_LOG_UNSYNC		1
#define DB_CALENDAR_TIME_TEXT_SIZE	24

static inline paf::string dbCalendarFormatTime(const char *format, int value)
{
	char text[DB_CALENDAR_TIME_TEXT_SIZE];

	sce_paf_snprintf(text, sizeof(text), format, value);
	return paf::string(text);
}

/* keeps the request that tells the server a calendar is no longer kept in step */
int dbCalendarLogUnsync(dbutil::Connection *connection, const paf::string &query)
{
	paf::string destination("http://psp2-e.np.dl.playstation.net/nsx-e/psp2");
	paf::string timeStamp("");
	paf::rtc::Tick tick;
	paf::rtc::DateTime now;

	if (paf::rtc::GetCurrentTick(&tick) == 0 && paf::rtc::ConvertTickToDateTime(&tick, &now, NULL) == 0) {
		timeStamp.append(dbCalendarFormatTime("%04d", now.year));
		timeStamp.append(dbCalendarFormatTime("%02d", now.month));
		timeStamp.append(dbCalendarFormatTime("%02d", now.day));
		timeStamp.append(dbCalendarFormatTime("%02d", now.hour));
		timeStamp.append(dbCalendarFormatTime("%02d", now.minute));
		timeStamp.append(dbCalendarFormatTime("%02d", now.second));
	}
	return dbCalendarInsertLog(connection, DB_CALENDAR_LOG_UNSYNC, destination, timeStamp, query);
}

/* reads the account the calendar application is signed in with */
int dbCalendarLoadAuthInfo(dbutil::Connection *connection, DbCalendarAuthInfo *info, int *count)
{
	int ret = 0;
	paf::string sql("SELECT * FROM " + s_authInfoTable);
	dbutil::RowidResult result;

	result.Prepare(sql, 0, NULL);

	int err = connection->Execute(sql, 0, NULL, &result, NULL, NULL);

	if (err != 0) {
		ret = err;
	} else {
		*count = result.m_rowCount;
		for (int i = 0; i < *count; i++) {
			paf::string columns("");

			columns.append(s_authInfoId);
			columns += ", ";
			columns.append(s_authInfoOpenPsid);
			columns += ", ";
			columns.append(s_authInfoNpAccountId);

			SceInt64 rowid = result.GetRowid(i);
			dbutil::RefPtr<dbutil::Record> record;

			err = result.OpenRecord(rowid, columns, &record);
			if (err == 0 && record.Get() != NULL) {
				dbutil::Value value;

				err = record->GetValue(s_authInfoId, &value);
				if (err != 0 || value.type != SQLITE_INTEGER) {
					ret = err;
					break;
				}
				info->id = value.data.integer;
				err = record->GetValue(s_authInfoOpenPsid, &value);
				if (err != 0 || value.type != SQLITE_TEXT) {
					ret = err;
					break;
				}
				info->openPsid = value.data.text;
				err = record->GetValue(s_authInfoNpAccountId, &value);
				if (err != 0 || value.type != SQLITE_TEXT) {
					ret = err;
					break;
				}
				info->npAccountId = value.data.text;
			} else {
				ret = err;
				break;
			}
		}
	}
	return ret;
}

/* the account ID goes in as it is kept from now on: enciphered */
int dbCalendarInsertAuthInfo(dbutil::Connection *connection, const SceInt64 *id, const paf::string &openPsid,
			     const void *npAccountId, int size)
{
	paf::string sql("INSERT INTO " + s_authInfoTable + " (" + s_authInfoId + ", " + s_authInfoOpenPsid + ", "
			+ s_authInfoNpAccountId + ") VALUES (?,?,?)");
	dbutil::Value values[3];

	values[0].type = SQLITE_INTEGER;
	values[0].data.integer = *id;
	values[1].type = SQLITE_TEXT;
	values[1].data.text = openPsid.c_str();
	values[1].size = openPsid.size();
	values[2].type = SQLITE_BLOB;
	values[2].data.blob = npAccountId;
	values[2].size = size;
	return connection->Execute(sql, 3, values, NULL, NULL, NULL);
}

/*
 * Version 2 tells the server, when the calendar application next runs, that no calendar is
 * kept in step any more, and keeps the account ID as the application's key enciphers it.
 */
int dbCalendarConvertSyncTables(dbutil::Connection *connection)
{
	paf::vector<paf::string> materialIds;

	if (dbCalendarLoadSyncMaterialIds(connection, &materialIds) == 0) {
		for (paf::vector<paf::string>::iterator it = materialIds.begin(); it != materialIds.end(); ++it) {
			paf::string query("");

			if (dbCalendarMakeUnsyncQuery(*it, &query) == 0)
				dbCalendarLogUnsync(connection, query);
		}
	}

	DbCalendarAuthInfo info;
	int count = 0;
	int ret = dbCalendarLoadAuthInfo(connection, &info, &count);

	if (ret == 0) {
		paf::vector<DbCalendarColumn> columns;

		columns.push_back(DbCalendarColumn(s_authInfoId, "INTEGER", true, true));
		columns.push_back(DbCalendarColumn(s_authInfoOpenPsid, "TEXT", false, false));
		columns.push_back(DbCalendarColumn(s_authInfoNpAccountId, "BLOB", false, false));
		ret = dbCalendarRemakeTable(connection, s_authInfoTable, columns);
		if (ret == 0 && count > 0) {
			unsigned char npAccountId[DB_CALENDAR_VALUE_SIZE];
			SceSize size;

			sce_paf_memset(npAccountId, 0, sizeof(npAccountId));
			size = 0;
			if (dbCalendarDecodeValue(info.npAccountId, s_calendarTitleId, sizeof(s_calendarTitleId),
						  npAccountId, &size))
				ret = dbCalendarInsertAuthInfo(connection, &info.id, info.openPsid, npAccountId, size);
		}
	}
	return ret;
}

/* nothing is counted: the database is not made again from files */
int DbCalendarRecoverer::Count(int *outCount, int *outTotal)
{
	if (outCount != NULL)
		*outCount = 0;
	if (outTotal != NULL)
		*outTotal = 0;
	return 0;
}

int DbCalendarRecoverer::Rebuild(int count, int total)
{
	return 0;
}

DbCalendarRecoverer::~DbCalendarRecoverer()
{
}

int DbCalendarRecoverer::Migrate(dbutil::Connection *connection, int fromVersion, int toVersion)
{
	int total = 0;
	int done = 0;

	if (fromVersion < DB_CALENDAR_VERSION_1)
		total = DB_CALENDAR_UPGRADE_1_COUNT;
	if (fromVersion < DB_CALENDAR_VERSION_2)
		total += DB_CALENDAR_UPGRADE_2_COUNT;
	if (fromVersion < DB_CALENDAR_VERSION_1) {
		for (SceUInt32 i = 0; i < DB_CALENDAR_UPGRADE_1_COUNT; i++) {
			int err;

			if ((err = connection->Execute(paf::string(s_calendarUpgrade1[i]), 0, NULL, NULL, NULL,
						       NULL)) != 0)
				return err;
			done++;
			dbRecoverySetStepProgress(done, total);
		}

		int err = dbCalendarConvertFriendTables(connection);

		if (err != 0)
			return err;
		done++;
		dbRecoverySetStepProgress(done, total);
	}
	if (fromVersion < DB_CALENDAR_VERSION_2) {
		for (SceUInt32 i = 0; i < DB_CALENDAR_UPGRADE_2_COUNT; i++) {
			int err;

			if ((err = connection->Execute(paf::string(s_calendarUpgrade2[i]), 0, NULL, NULL, NULL,
						       NULL)) != 0)
				return err;
			done++;
			dbRecoverySetStepProgress(done, total);
		}

		int err = dbCalendarConvertSyncTables(connection);

		if (err != 0)
			return err;
		done++;
		dbRecoverySetStepProgress(done, total);
	}
	return 0;
}
