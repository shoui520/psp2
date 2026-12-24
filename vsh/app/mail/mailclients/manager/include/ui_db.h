/*
 * UiDb: local SQLite cache (/grpmsg/database/grpmsgui.db, tbl_avatar_info)
 * and friends DB (tbl_game_psn_players) lookup (0x810377F4..0x8103A140).
 */
#ifndef VSH_APP_MAIL_MAILCLIENTS_MANAGER_UI_DB_H
#define VSH_APP_MAIL_MAILCLIENTS_MANAGER_UI_DB_H

#include <stdint.h>
#include <std/string>
#include <std/vector>
#include <std/memory>
#include <common/ref_obj.h>
#include "dbutil/connection.h"
#include "dbutil/statement.h"
#include "dbutil/result.h"
#include "dbutil/rowid_result.h"
#include "dbutil/record.h"
#include "common/include/mail_types.h"

namespace mail {

class UiDb : public paf::common::RefObj {
public:
	UiDb();
	virtual ~UiDb();

	int32_t Open(const paf::string &path, int32_t flags);
	int32_t Close();
	int32_t Begin();
	int32_t Prepare(const paf::string &sql, dbutil::RefPtr<dbutil::Statement> *outStmt);
	int32_t Execute(const paf::string &sql, int32_t valueCount,
			const dbutil::Value *values, dbutil::Result *result);
	int32_t Commit();
	int32_t Rollback();

	int32_t SetIntValue(dbutil::Value *values, int32_t index, uint32_t val);
	int32_t SetTextValue(dbutil::Value *values, int32_t index, const char *str, int32_t len);
	int32_t SetBlobValue(dbutil::Value *values, int32_t index, const void *data, int32_t len);

	int32_t InsertAvatarInfo(paf::intrusive_ptr<Address> addr);
	int32_t UpdateAvatarInfo(paf::intrusive_ptr<Address> addr);
	int32_t DeleteOldAvatarInfo();
	int32_t PruneAvatarInfoIfNeeded();
	int32_t QueryAvatarRowid(paf::intrusive_ptr<Address> addr, dbutil::RowidResult *result);
	static int32_t QueryFriendsPlayerRowid(paf::intrusive_ptr<Address> addr,
					       dbutil::RowidResult *result);
	int32_t UpsertAvatarInfo(paf::intrusive_ptr<Address> addr);

	static int32_t ReadNpIdFromRecord(paf::intrusive_ptr<Address> addr,
					  dbutil::RefPtr<dbutil::Record> record,
					  bool fromFriendsDb);
	static int32_t ReadBgColorFromRecord(paf::intrusive_ptr<Address> addr,
					     dbutil::RefPtr<dbutil::Record> record,
					     bool *changed, bool fromFriendsDb);
	static int32_t ReadAvatarIconUrlFromRecord(paf::intrusive_ptr<Address> addr,
						   dbutil::RefPtr<dbutil::Record> record,
						   bool *changed, bool fromFriendsDb);
	static int32_t ReadAvatarPanelUrlFromRecord(paf::intrusive_ptr<Address> addr,
						    dbutil::RefPtr<dbutil::Record> record,
						    bool *changed, bool fromFriendsDb);
	static int32_t ReadPlusFromRecord(paf::intrusive_ptr<Address> addr,
					  dbutil::RefPtr<dbutil::Record> record,
					  bool *changed, bool fromFriendsDb);

	static paf::string GetUiDbPath();
	static int32_t CloseDefault(UiDb *uiDb);
	static int32_t OpenDefault(UiDb *uiDb);
	static int32_t SaveAddressList(UiDb *uiDb, paf::vector<paf::intrusive_ptr<Address> > &addrs);
	static int32_t SaveAddress(UiDb *uiDb, paf::intrusive_ptr<Address> addr);
	static int32_t LoadAddressInfo(UiDb *uiDb, paf::intrusive_ptr<Address> addr,
				       bool *fromFriendsDb);

	static void OnDbError(void *userData, int32_t errCode);

	uint32_t m_objectId;			/* +0x08 */
	dbutil::Connection *m_conn;		/* +0x0C */
	bool m_isError;				/* +0x10 */
};

} /* namespace mail */

#endif /* VSH_APP_MAIL_MAILCLIENTS_MANAGER_UI_DB_H */
