/*
 * Sony CalendarCore account SQLite DAO implementation (tbl_calendar_account)
 * (0x810b6180..0x810b7710, compiled with -O0 by Sony).
 */
#include <std/stdio.h>
#include <std/string.h>

#include "calendar_db_types.h"
#include "cal_core_const.h"

static const char kAccountTable[] = "tbl_calendar_account";

AccountDaoImpl::AccountDaoImpl()
	: m_tablePrefix()
{
}

AccountDaoImpl::~AccountDaoImpl()
{
}

int AccountDaoImpl::InsertAccount(CalendarAccount *account)
{
	if (InsertAccountImpl(account) != 0)
		return (int)0x80108613;
	return 0;
}

int AccountDaoImpl::GetAllAccounts(paf::vector<CalendarAccount> *outAccounts)
{
	if (GetAllAccountsImpl(outAccounts) != 0)
		return (int)0x80108613;
	return 0;
}

int AccountDaoImpl::GetAccountById(int64_t accountId, CalendarAccount *outAccount)
{
	if (GetAccountByIdImpl(accountId, outAccount) != 0)
		return (int)0x80108613;
	return 0;
}

int AccountDaoImpl::UpdateAccountToken(int64_t accountId, const CalendarAccount *account)
{
	if (UpdateAccountTokenImpl(accountId, account) != 0)
		return (int)0x80108613;
	return 0;
}

int AccountDaoImpl::DeleteAccount(int64_t accountId)
{
	if (DeleteAccountImpl(accountId) != 0)
		return (int)0x80108613;
	return 0;
}

int AccountDaoImpl::EnsureTable(paf::common::SharedPtr<CalendarDbHandle> handle,
				const paf::string &tableName)
{
	paf::string sql("");
#ifdef CALENDAR_BG_BUILD
	sql += "CREATE TABLE IF NOT EXISTS ";
#else
	sql.append("CREATE TABLE IF NOT EXISTS ");
#endif
	sql.append(tableName);
	sql.append(" (");
	sql.append("id");
	sql.append(" INTEGER PRIMARY KEY AUTOINCREMENT, ");
	sql.append("provider_type");
	sql.append(" INTEGER, ");
	sql.append("path");
	sql.append(" TEXT, ");
	sql.append("user");
	sql.append(" TEXT, ");
	sql.append("domain");
	sql.append(" TEXT, ");
	sql.append("auth_token");
	sql.append(" BLOB) ");

	return handle->Execute(sql, NULL, NULL);
}

int AccountDaoImpl::GetAllAccountsImpl(paf::vector<CalendarAccount> *outAccounts)
{
	paf::common::SharedPtr<CalendarDbHandle> handle =
		CalendarDbConnectionPool::Instance()->AcquireHandle(1);

	paf::string tableName(kAccountTable);
	int ret = EnsureTable(handle, tableName);
	if (ret != 0)
		return ret;

	paf::string sql("");
	sql.append("SELECT * FROM ");
	sql.append(tableName);

	dbutil::RowidResult result;
	result.Prepare(sql, 0, NULL);
	ret = handle->Execute(sql, &result);
	if (ret == 0) {
		int count = result.GetRowCount();
		for (int i = 0; i < count; ++i) {
			paf::string cols("");
			cols.append("id");
			cols.append(", ");
			cols.append("provider_type");
			cols.append(", ");
			cols.append("path");
			cols.append(", ");
			cols.append("user");
			cols.append(", ");
			cols.append("domain");
			cols.append(", ");
			cols.append("auth_token");

			SceInt64 rowid = result.GetRowid(i);
			dbutil::RefPtr<dbutil::Record> rec;
			ret = result.OpenRecord(rowid, cols, &rec);
			if (rec.CheckNull() == 0) {
				dbutil::Value val;
				rec->GetValue(paf::string("id"), &val);
				int64_t id = val.data.integer;

				rec->GetValue(paf::string("provider_type"), &val);
				int32_t providerType = (int32_t)val.data.integer;

				rec->GetValue(paf::string("path"), &val);
				paf::string path(CalValidateStrLen(val.data.text, 1024));

				rec->GetValue(paf::string("user"), &val);
				paf::string user(CalValidateStrLen(val.data.text, 128));

				rec->GetValue(paf::string("domain"), &val);
				paf::string domain(CalValidateStrLen(val.data.text, 64));

				ret = rec->GetValue(paf::string("auth_token"), &val);
				paf::string token("");
				const void *blobPtr = CalValidateBlobLen(val.data.blob, val.size, 256);
				if (blobPtr != NULL) {
					AccountAuthBlob blob;
					sce_paf_memset(blob.data, 0, sizeof(blob.data));
					sce_paf_memcpy(blob.data, blobPtr, val.size);
					blob.len = (SceSize)val.size;
					if (DecryptAccountAuth(&blob, token)) {
						CalendarAccount acct(id, providerType, user,
								     domain, path, token);
						outAccounts->push_back(acct);
					}
				}
			}
		}
	}
	return ret;
}

int AccountDaoImpl::GetAccountByIdImpl(int64_t accountId, CalendarAccount *outAccount)
{
	paf::common::SharedPtr<CalendarDbHandle> handle =
		CalendarDbConnectionPool::Instance()->AcquireHandle(1);

	paf::string tableName(kAccountTable);
	int ret = EnsureTable(handle, tableName);
	if (ret != 0)
		return ret;

	char idBuf[64];
	sce_paf_snprintf(idBuf, sizeof(idBuf), "%lld", (long long)accountId);

	paf::string sql("");
	sql.append("SELECT * FROM ");
	sql.append(tableName);
	sql.append(" WHERE id = '");
	sql.append(paf::string(idBuf));
	sql.append("'");

	dbutil::RowidResult result;
	result.Prepare(sql, 0, NULL);
	ret = handle->Execute(sql, &result);
	if (ret == 0 && result.GetRowCount() > 0) {
		paf::string cols("");
		cols.append("id");
		cols.append(", ");
		cols.append("provider_type");
		cols.append(", ");
		cols.append("path");
		cols.append(", ");
		cols.append("user");
		cols.append(", ");
		cols.append("domain");
		cols.append(", ");
		cols.append("auth_token");

		SceInt64 rowid = result.GetRowid(0);
		dbutil::RefPtr<dbutil::Record> rec;
		ret = result.OpenRecord(rowid, cols, &rec);
		if (rec.CheckNull() == 0) {
			dbutil::Value val;
			rec->GetValue(paf::string("id"), &val);
			outAccount->SetAccountId(val.data.integer);

			rec->GetValue(paf::string("provider_type"), &val);
			outAccount->SetProviderType((int32_t)val.data.integer);

			rec->GetValue(paf::string("path"), &val);
			outAccount->SetPath(paf::string(CalValidateStrLen(val.data.text, 1024)));

			rec->GetValue(paf::string("user"), &val);
			outAccount->SetUser(paf::string(CalValidateStrLen(val.data.text, 128)));

			rec->GetValue(paf::string("domain"), &val);
			outAccount->SetDomain(paf::string(CalValidateStrLen(val.data.text, 64)));

			ret = rec->GetValue(paf::string("auth_token"), &val);
			paf::string token("");
			const void *blobPtr = CalValidateBlobLen(val.data.blob, val.size, 256);
			if (blobPtr != NULL) {
				AccountAuthBlob blob;
				sce_paf_memset(blob.data, 0, sizeof(blob.data));
				sce_paf_memcpy(blob.data, blobPtr, val.size);
				blob.len = (SceSize)val.size;
				if (DecryptAccountAuth(&blob, token)) {
					if (outAccount->GetProviderType() == 1) {
						paf::common::SharedPtr<ICalendarAuth> basic(
							new CalendarBasicAuth(token));
						outAccount->SetAuth(basic);
					} else if (outAccount->GetProviderType() == 3) {
						paf::common::SharedPtr<ICalendarAuth> oauth(
							new CalendarOAuth2Auth(token));
						outAccount->SetAuth(oauth);
					}
				}
			}
		}
	}
	return ret;
}

int AccountDaoImpl::InsertAccountImpl(CalendarAccount *account)
{
	paf::common::SharedPtr<CalendarDbHandle> handle =
		CalendarDbConnectionPool::Instance()->AcquireHandle(1);

	paf::string tableName(kAccountTable);
	int ret = EnsureTable(handle, tableName);
	if (ret != 0)
		return ret;

	paf::string sql("");
	sql.append("INSERT INTO ");
	sql.append(tableName);
	sql.append(" (");
	sql.append("provider_type");
	sql.append(", ");
	sql.append("path");
	sql.append(", ");
	sql.append("user");
	sql.append(", ");
	sql.append("domain");
	sql.append(", ");
	sql.append("auth_token");
	sql.append(") values (?,?,?,?,?)");

	int32_t providerType = account->GetProviderType();
	paf::string path = account->GetPath();
	paf::string user = account->GetUser();
	paf::string domain = account->GetDomain();

	AccountAuthBlob blob;
	if (EncryptAccountAuth(account, &blob)) {
		dbutil::Value values[5];
		values[0].type = SQLITE_INTEGER;
		values[0].data.integer = (SceInt64)providerType;

		values[1].type = SQLITE_TEXT;
		values[1].size = (int)path.size();
		values[1].data.text = path.c_str();

		values[2].type = SQLITE_TEXT;
		values[2].size = (int)user.size();
		values[2].data.text = user.c_str();

		values[3].type = SQLITE_TEXT;
		values[3].size = (int)domain.size();
		values[3].data.text = domain.c_str();

		values[4].type = SQLITE_BLOB;
		values[4].size = (int)blob.len;
		values[4].data.blob = blob.data;

		ret = handle->Execute(sql, 5, values, NULL, NULL, NULL);
		if (ret == 0) {
			handle->GetChanges();
			if (handle->GetChanges() != 0)
				account->SetAccountId(handle->GetLastInsertRowid());
			else
				ret = (int)0x80108618;
		}
	}
	return ret;
}

int AccountDaoImpl::DeleteAccountImpl(int64_t accountId)
{
	paf::common::SharedPtr<CalendarDbHandle> handle =
		CalendarDbConnectionPool::Instance()->AcquireHandle(1);

	paf::string tableName(kAccountTable);
	paf::string sql("");
	sql.append("DELETE FROM ");
	sql.append(tableName);
	sql.append(" WHERE ");
	sql.append("id");
	sql.append(" = ?");

	dbutil::Value val;
	val.type = SQLITE_INTEGER;
	val.data.integer = accountId;
	return handle->Execute(sql, 1, &val, NULL, NULL, NULL);
}

int AccountDaoImpl::UpdateAccountTokenImpl(int64_t accountId, const CalendarAccount *account)
{
	(void)account->GetProviderType();
	paf::string path = account->GetPath();
	paf::string user = account->GetUser();
	paf::string domain = account->GetDomain();

	int ret = 0;
	AccountAuthBlob blob;
	if (EncryptAccountAuth(account, &blob)) {
		paf::common::SharedPtr<CalendarDbHandle> handle =
			CalendarDbConnectionPool::Instance()->AcquireHandle(1);
		paf::string tableName(kAccountTable);
		ret = EnsureTable(handle, tableName);
		if (ret != 0)
			return ret;

		paf::string sql("");
		sql.append("UPDATE ");
		sql.append(tableName);
		sql.append(" SET ");
		sql.append("auth_token");
		sql.append(" = ? WHERE ");
		sql.append("id");
		sql.append(" = ?");

		dbutil::Value values[2];
		values[0].type = SQLITE_BLOB;
		values[0].size = (int)blob.len;
		values[0].data.blob = blob.data;

		values[1].type = SQLITE_INTEGER;
		values[1].data.integer = accountId;

		ret = handle->Execute(sql, 2, values, NULL, NULL, NULL);
	}
	return ret;
}

bool AccountDaoImpl::EncryptAccountAuth(const CalendarAccount *account,
					AccountAuthBlob *outBlob)
{
	paf::common::SharedPtr<ICalendarAuth> auth = account->GetAuth();
	paf::string token("");
	if (auth.CheckNull() != -1) {
		int authType = auth->GetAuthType();
		if (authType == 1) {
			CalendarBasicAuth *basic = static_cast<CalendarBasicAuth *>(auth.get());
			token = basic->GetPassword();
		} else if (authType == 2) {
			CalendarOAuth2Auth *oauth = static_cast<CalendarOAuth2Auth *>(auth.get());
			CalendarRefreshToken *refresh = oauth->GetRefreshToken();
			if (refresh != NULL)
				token = refresh->GetString();
		}
	}

	if (!token.empty())
		return CalEncryptString(token, sizeof(outBlob->data), outBlob->data,
					&outBlob->len, 0);
	outBlob->len = 0;
	return true;
}

bool AccountDaoImpl::DecryptAccountAuth(AccountAuthBlob *blob, paf::string &outToken)
{
	if (blob->len != 0)
		return CalDecryptString(blob->data, &blob->len, outToken, 0);
	return true;
}
