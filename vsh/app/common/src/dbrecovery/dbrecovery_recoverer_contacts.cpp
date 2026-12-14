/*
 * SceDbRecoveryPlugin: the recoverers of the friends' and the address book's databases.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <std/string>
#include <sqlite3.h>
#include <dbutil/connection.h>
#include "dbrecovery_recoverer.h"

#define DBRECOVERY_ERR_BAD_VERSION	-2146411004	/* 0x80105E04 */

#define DB_ADDRESSBOOK_UPGRADE_2_COUNT	7

/* what makes the friends' tables of version 0 those of version 1 */
static const char *s_friendsUpgrade1[] = {
	"ALTER TABLE tbl_game_psn_players ADD COLUMN msg_flg integer;",
};

/* what makes the address book's tables of version 1 those of version 2 */
static const char *s_addressbookUpgrade2[DB_ADDRESSBOOK_UPGRADE_2_COUNT] = {
	"ALTER TABLE tbl_contacts_master ADD COLUMN tbl_contacts_account_account_id INTEGER;",
	"ALTER TABLE tbl_contacts_master ADD COLUMN etag TEXT;",
	"ALTER TABLE tbl_contacts_master ADD COLUMN uri TEXT;",
	"ALTER TABLE tbl_contacts_master ADD COLUMN content_name TEXT;",
	"ALTER TABLE tbl_contacts_master ADD COLUMN original_data TEXT;",
	"ALTER TABLE tbl_contacts_master ADD COLUMN synchronization_state INTEGER;",
	"CREATE TABLE tbl_contacts_account ("
	"       account_id INTEGER NOT NULL PRIMARY KEY,"
	"       user_id TEXT NULL,"
	"       password TEXT NULL,"
	"       authorization TEXT NULL,"
	"       entry_uri TEXT NULL,"
	"       root_uri TEXT NULL,"
	"       primary_account INTEGER NULL"
	"       );",
};

int DbTableRecoverer::Count(int *outCount, int *outTotal)
{
	if (outCount != NULL)
		*outCount = 0;
	if (outTotal != NULL)
		*outTotal = 0;
	return 0;
}

int DbTableRecoverer::Rebuild(int count, int total)
{
	return 0;
}

DbFriendsRecoverer::~DbFriendsRecoverer()
{
}

int DbFriendsRecoverer::Migrate(dbutil::Connection *connection, int fromVersion, int toVersion)
{
	int done = 0;
	int total = 0;
	int ret = 0;

	if (fromVersion < 1)
		total += sizeof(s_friendsUpgrade1) / sizeof(s_friendsUpgrade1[0]);
	if (fromVersion < 1) {
		for (unsigned int i = 0;
		     i < sizeof(s_friendsUpgrade1) / sizeof(s_friendsUpgrade1[0]); i++) {
			int err;

			if ((err = connection->Execute(paf::string(s_friendsUpgrade1[i]), 0, NULL, NULL, NULL,
						       NULL)) != 0)
				return err;
			done++;
			dbRecoverySetStepProgress(done, total);
		}
	}
	return ret;
}

DbAddressbookRecoverer::~DbAddressbookRecoverer()
{
}

int DbAddressbookRecoverer::Migrate(dbutil::Connection *connection, int fromVersion,
				    int toVersion)
{
	if (fromVersion == 0)
		return DBRECOVERY_ERR_BAD_VERSION;

	int total = 0;
	int done = 0;
	int ret = 0;

	if (fromVersion < 2)
		total = DB_ADDRESSBOOK_UPGRADE_2_COUNT;
	if (fromVersion < 2) {
		for (int i = 0; i < DB_ADDRESSBOOK_UPGRADE_2_COUNT; i++) {
			int err;

			if ((err = connection->Execute(paf::string(s_addressbookUpgrade2[i]), 0, NULL, NULL, NULL,
						       NULL)) != 0)
				return err;
			done++;
			dbRecoverySetStepProgress(done, total);
		}
	}
	return ret;
}
