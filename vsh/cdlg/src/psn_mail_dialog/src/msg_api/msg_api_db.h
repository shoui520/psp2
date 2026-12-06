/*
 * SQLite database query layer for msg_api (groups, messages, counts,
 * attachments, thumbnails, and row-id lookups).
 */
#ifndef MSG_API_DB_H
#define MSG_API_DB_H

#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include <std/map>
#include "msg_api_types.h"
#include "msg_api_util.h"

namespace msg_api {

class MsgApiCore;

class MsgApiDb {
public:
	MsgApiDb();
	~MsgApiDb();

	SceInt32 Open(MsgApiCore *core);
	void Close();

	static SceInt32 MapDbMessageKind(SceUInt32 dbKind);

	SceInt32 GetGroups(SceInt32 limit, SceUInt64 filterFlags, MsgApiCallbackData *cbData);
	SceInt32 GetMessagesRegular(SceInt64 groupId, SceInt32 offset, SceInt32 limit,
				    SceInt32 filterFlags, SceUInt32 stateMask,
				    MsgApiCallbackData *cbData);
	SceInt32 GetMessagesSpecial(SceInt64 groupId, SceInt32 offset, SceInt32 limit,
				    SceInt32 filterFlags, SceUInt32 stateMask,
				    const char *npCommId, MsgApiCallbackData *cbData);
	SceInt32 GetMessageById(SceInt64 groupId, SceInt64 msgId, MsgApiMessageInfo *outInfo);
	SceInt32 GetMessageCount(SceInt64 groupId, SceInt32 filterFlags, SceUInt32 stateMask,
				 const char *npCommId, SceInt32 *outTotal, SceInt32 *outUnseen);

	SceInt32 OpenLocalExtBlob(SceInt64 localId, IntrusivePtr<IStream> &outStream);
	SceInt32 OpenAttachment(SceInt64 groupId, SceInt64 msgId, const char *partName,
				IntrusivePtr<IStream> &outStream, SceInt32 *outAttachType);
	bool HasThumbnail(SceInt64 groupId, SceInt64 msgId);
	SceInt32 OpenThumbnail(SceInt64 groupId, SceInt64 msgId, IntrusivePtr<IStream> &outStream);

	SceInt32 FindRowIdBySentMsgId(const char *sentMsgId, SceInt64 *outRowId);
	SceInt32 FindGroupAndFakeUidBySentMsgId(const char *sentMsgId, SceInt64 *outGroupId,
						SceInt64 *outFakeUid);
	SceInt32 FindFakeUidByGroupAndUid(SceInt64 groupId, SceInt64 uid, SceInt64 *outFakeUid);
	SceInt32 FindInviteRowId(const char *inviteId, SceInt64 *outRowId);
	SceInt32 GenerateUniqueFakeUid(SceInt64 *ioFakeUid);

	bool FindSmapsGroupName(SceInt64 groupId, paf::string &outName);

private:
	typedef void (*ExtRowParser)(IntrusivePtr<SqliteResult> &res, MsgApiMessageInfo *info);

	class DbErrorGuard {
	public:
		DbErrorGuard(MsgApiDb *owner, IntrusivePtr<SqliteDb> db)
			: m_owner(owner), m_db(db) {}
		__attribute__((always_inline)) inline ~DbErrorGuard();
	private:
		MsgApiDb *m_owner;
		IntrusivePtr<SqliteDb> m_db;
	};

	SceInt32 ReadMessageRows(IntrusivePtr<SqliteStmt> &stmt, MsgApiCallbackData *cbData,
				 ExtRowParser extParser);
	paf::string BuildFilterWhereClause(SceInt64 groupId, SceInt32 filterFlags,
					   SceUInt32 stateMask, const char *npCommId,
					   paf::string *outBindCommId);

	static void ParseOfferExt(IntrusivePtr<SqliteResult> &res, MsgApiMessageInfo *info);
	static void ParseInviteExt(IntrusivePtr<SqliteResult> &res, MsgApiMessageInfo *info);
	static void ParseSmapsExt(IntrusivePtr<SqliteResult> &res, MsgApiMessageInfo *info);
	static void ParseSimpleExt(IntrusivePtr<SqliteResult> &res, MsgApiMessageInfo *info);
	static void ParseSentExt(IntrusivePtr<SqliteResult> &res, MsgApiMessageInfo *info);
	static void ParseLocalExt(IntrusivePtr<SqliteResult> &res, MsgApiMessageInfo *info);

	IntrusivePtr<SqliteDb> m_db;                    /* +0x00 */
	MsgApiCore *m_core;                             /* +0x04 */
	bool m_valid;                                   /* +0x08 */
	paf::map<paf::string, SceInt64> m_smapsGroups;  /* +0x0C */
	SceInt64 m_nextSmapsSeq;                        /* +0x18 */
};

} /* namespace msg_api */

#endif
