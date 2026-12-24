/*
 * SQLite database query layer for msg_api (groups, messages, counts,
 * attachments, thumbnails, and row-id lookups).
 */
#ifndef MSG_API_DB_H
#define MSG_API_DB_H

#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include <std/list>
#include <std/map>
#include "msg_api_types.h"
#include "msg_api_util.h"

namespace msg_api {

class MsgApiCore;

class MsgApiDb {
public:
	explicit MsgApiDb(MsgApiCore *core);
	~MsgApiDb();

	SceInt32 Open();
	SceInt32 Close();

	SceInt32 GetGroups(SceInt32 limit, SceUInt64 filterFlags, MsgApiCallbackData *cbData);
	SceInt32 GetMessagesRegular(SceInt64 groupId, SceUInt64 filterFlags, const char *npCommId,
				    SceInt32 limit, SceInt32 offset, MsgApiCallbackData *cbData);
	SceInt32 GetMessageById(SceInt64 groupId, SceInt64 rowId, MsgApiMessageInfo *outInfo);
	SceInt32 GetMessageCount(SceInt64 groupId, SceUInt64 filterFlags, const char *npCommId,
				 SceInt32 *outTotal, SceInt32 *outUnseen);
	SceInt32 OpenLocalExtBlob(SceInt64 localId, IntrusivePtr<IStream> &outStream,
				  const char *columnName);
	SceInt32 OpenAttachment(SceInt64 groupId, SceInt64 msgId, const char *partName,
				IntrusivePtr<IStream> &outStream, SceInt32 *outFileType);
	SceInt32 HasThumbnail(SceInt64 groupId, SceInt64 msgId);
	SceInt32 OpenThumbnail(SceInt64 groupId, SceInt64 msgId, IntrusivePtr<IStream> &outStream,
			       SceInt32 *outFileType);
	SceInt32 GetMessagesSpecial(SceInt64 groupId, SceUInt64 filterFlags, const char *npCommId,
				    SceInt32 limit, SceInt32 offset, MsgApiCallbackData *cbData);
	SceInt32 FindRowIdBySentMsgId(const char *sentMsgId, SceInt64 *outRowId);
	SceInt32 FindGroupAndFakeUidBySentMsgId(const char *sentMsgId, SceInt64 *outGroupId,
						SceInt64 *outFakeUid);
	SceInt32 FindFakeUidByGroupAndUid(SceInt64 groupId, SceInt64 uid, SceInt64 *outFakeUid);
	SceInt32 FindInviteRowId(const char *inviteId, SceInt64 *outRowId);
	SceInt32 GenerateUniqueFakeUid(SceUInt64 *outFakeUid);

private:
	typedef void (*ExtRowParser)(IntrusivePtr<SqliteResult> res, MsgApiMessageInfo *info);

	/* Keeps the database open for one query and reports a corrupt file afterwards */
	class QueryScope {
	public:
		QueryScope(MsgApiDb *owner, IntrusivePtr<SqliteDb> db, MsgApiCore *core)
			: m_owner(owner)
			, m_db(db)
			, m_core(core)
		{
		}
		inline ~QueryScope();

	private:
		MsgApiDb *m_owner;
		IntrusivePtr<SqliteDb> m_db;
		MsgApiCore *m_core;
	};

	SceInt32 ReadMessageRows(IntrusivePtr<SqliteStmt> stmt, MsgApiCallbackData *cbData,
				 ExtRowParser extParser);
	static SceInt32 ToApiMessageKind(SceUInt32 dbKind);
	static paf::string BuildFilterClause(SceInt64 groupId, SceUInt64 filterFlags,
					     const char *npCommId, paf::list<paf::string> *bindTexts);
	static void ParseMessageExt(IntrusivePtr<SqliteResult> res, MsgApiMessageInfo *info);
	static void ParseInviteExt(IntrusivePtr<SqliteResult> res, MsgApiMessageInfo *info);
	static void ParseOfferExt(IntrusivePtr<SqliteResult> res, MsgApiMessageInfo *info);
	static void ParseLocalExt(IntrusivePtr<SqliteResult> res, MsgApiMessageInfo *info);
	static void ParseSentExt(IntrusivePtr<SqliteResult> res, MsgApiMessageInfo *info);
	static void ParseSmapsExt(IntrusivePtr<SqliteResult> res, MsgApiMessageInfo *info);
	static __attribute__((always_inline)) inline void ReadMessageRow(const IntrusivePtr<SqliteResult> &res,
					  MsgApiMessageInfo *info, ExtRowParser extParser);
	paf::string FindSmapsGroupName(SceInt64 groupId);

	IntrusivePtr<SqliteDb> m_db;                    /* +0x00 */
	MsgApiCore *m_core;                             /* +0x04 */
	bool m_valid;                                   /* +0x08 */
	paf::map<paf::string, SceInt64> m_smapsGroups;  /* +0x0C */
	SceInt64 m_smapsGroupCount;                     /* +0x18 */
};

} /* namespace msg_api */

#endif
