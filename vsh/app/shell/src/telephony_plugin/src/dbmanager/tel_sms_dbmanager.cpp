/*
 * tel_sms_dbmanager.cpp: SQLite SMS database manager and factory.
 * 3.650.011-CEX: 0x813E8984..0x813ED8B7, vtable 0x81541678.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <common/string_util.h>
#include <dbutil/connection.h>
#include <dbutil/statement.h>
#include "tel_sms_dbmanager.h"

extern "C" void *_ZnwjPN3paf6memory13HeapAllocatorE(size_t size, void *allocator);

namespace telephony {

namespace {

static const int kTelErrDbAllocFailed = -2146424831;   /* 0x80102801 */
static const int kTelErrDbNotFound = -2146424829;      /* 0x80102803 */
static const int kTelErrDbNotOpen = -2146424827;       /* 0x80102805 */
static const int kTelErrDbInvalidType = -2146424822;   /* 0x8010280A */
static const int kTelErrDbAlreadyOpen = -2146424820;   /* 0x8010280C */

static void trimTrailingComma(paf::string *str)
{
	size_t pos = str->rfind(", ", paf::string::npos, 2);
	if (pos != paf::string::npos)
		str->erase(pos, 2);
}

static inline __attribute__((always_inline)) paf::string buildPhoneNumberInClause(const paf::vector<TelSmsAddress> &addresses)
{
	paf::string list;
	for (size_t i = 0; i < addresses.size(); ++i) {
		paf::string part = telFormatString(
			"'%s', ", addresses[i].GetNumber().GetDigits());
		list.append(part.c_str());
	}
	trimTrailingComma(&list);
	return list;
}

static paf::string buildIdInClause(const paf::vector<TelSmsMessageId> &ids)
{
	paf::string list;
	for (size_t i = 0; i < ids.size(); ++i) {
		paf::string part = telFormatString(
			"%llu, ", static_cast<unsigned long long>(ids[i].GetValue()));
		list.append(part.c_str());
	}
	trimTrailingComma(&list);
	return list;
}

static paf::string buildPeerIdInClause(const paf::vector<SceInt64, TelAllocator<SceInt64> > &peerIds)
{
	paf::string list;
	for (size_t i = 0; i < peerIds.size(); ++i) {
		paf::string part = telFormatString(
			"%llu, ", static_cast<unsigned long long>(peerIds[i]));
		list.append(part.c_str());
	}
	trimTrailingComma(&list);
	return list;
}

} /* anonymous namespace */

/* 0x813E8984 */
TelephonyResult TelSmsDbManagerFactory::Create(int managerType,
					       TelSmsDbManager **outManager,
					       const paf::string &dbPath)
{
	if (managerType != TEL_SMS_DBMANAGER_SQLITE)
		return TelephonyResult(kTelErrDbInvalidType);

	void *mem = _ZnwjPN3paf6memory13HeapAllocatorE(sizeof(TelSmsDbManager), telGetAllocator());
	TelSmsDbManager *mgr = mem ? new (mem) TelSmsDbManager(dbPath) : NULL;
	*outManager = mgr;
	return TelephonyResult(TEL_OK);
}

/* 0x813E89CC */
TelephonyResult TelSmsDbManagerFactory::Destroy(TelSmsDbManager *manager)
{
	if (manager != NULL)
		delete manager;
	return TelephonyResult(TEL_OK);
}

/* 0x813E89E4 */
TelSmsDbManager::TelSmsDbManager(const paf::string &dbPath)
	: TelObservable("SceTelDbMgrInterface"),
	  m_connection(NULL),
	  m_dbPath(dbPath)
{
}

/* 0x813E8A4E / 0x813E8AB0 */
TelSmsDbManager::~TelSmsDbManager()
{
}

/* 0x813E8AC0 */
TelephonyResult TelSmsDbManager::Open()
{
	TelephonyResult res;
	if (m_connection != NULL) {
		res.SetCode(kTelErrDbAlreadyOpen);
		return res;
	}

	void *mem = _ZnwjPN3paf6memory13HeapAllocatorE(sizeof(dbutil::Connection), telGetAllocator());
	m_connection = mem ? new (mem) dbutil::Connection() : NULL;
	if (m_connection == NULL) {
		res.SetCode(kTelErrDbAllocFailed);
		return res;
	}

	int err = m_connection->Open(m_dbPath, 0x10000002);
	if (err != 0) {
		delete m_connection;
		m_connection = NULL;
		res.SetCode(err);
		return res;
	}

	err = m_connection->SetBusyTimeout(10000);
	if (err != 0) {
		m_connection->Close();
		delete m_connection;
		m_connection = NULL;
		res.SetCode(err);
		return res;
	}
	return res;
}

/* 0x813E8B62 */
TelephonyResult TelSmsDbManager::Close()
{
	TelephonyResult res;
	if (m_connection != NULL) {
		m_connection->Close();
		delete m_connection;
		m_connection = NULL;
	}
	return res;
}

/* 0x813E8B82 */
TelephonyResult TelSmsDbManager::GetDbPath(paf::string *outPath)
{
	TelephonyResult res;
	*outPath = m_dbPath;
	return res;
}

/* 0x813E8B98 */
TelephonyResult TelSmsDbManager::Interrupt()
{
	TelephonyResult res;
	if (m_connection == NULL) {
		res.SetCode(kTelErrDbNotOpen);
		return res;
	}

	m_connection->Interrupt();
	return res;
}

/* 0x813E8BBC */
TelephonyResult TelSmsDbManager::UpdateFilterForPeers(
	const paf::vector<SceInt64, TelAllocator<SceInt64> > &peerIds,
	const TelSmsMessageId &messageId,
	const int *status,
	bool isNewMessage)
{
	if (m_connection == NULL)
		return TelephonyResult(kTelErrDbNotOpen);

	paf::string inList = buildPeerIdInClause(peerIds);
	paf::string whereClause = telFormatString("WHERE PeerID IN (%s)", inList.c_str());
	paf::string selectSql = telFormatString(
		"SELECT FilterID, Count(FilterPeerID) AS peerCnt FROM FilterPeerTbl %s GROUP BY FilterID; ",
		whereClause.c_str());

	dbutil::RefPtr<dbutil::Statement> stmt;
	int err = m_connection->Prepare(selectSql, &stmt);
	if (err != 0)
		return TelephonyResult(err);

	SceInt64 matchedFilterId = -1;
	while (stmt->Step(1) == 0) {
		dbutil::Value valFilterId, valPeerCnt;
		stmt->GetValue(0, &valFilterId);
		stmt->GetValue(1, &valPeerCnt);
		if (static_cast<size_t>(valPeerCnt.data.integer) == peerIds.size()) {
			matchedFilterId = valFilterId.data.integer;
			break;
		}
	}
	stmt->Finalize();

	unsigned long long msgIdVal = static_cast<unsigned long long>(messageId.GetValue());
	if (matchedFilterId >= 0) {
		paf::string setClause;
		if (isNewMessage && status != NULL && *status == 7) {
			setClause = telFormatString(
				"LatestMessageID = %llu, MessageCount = MessageCount + 1, UnreadCount = UnreadCount + 1, ",
				msgIdVal);
		} else if (isNewMessage) {
			setClause = telFormatString(
				"LatestMessageID = %llu, MessageCount = MessageCount + 1, ",
				msgIdVal);
		} else if (status != NULL && *status == 6) {
			setClause = telFormatString(
				"LatestMessageID = %llu, UnreadCount = UnreadCount - 1, ",
				msgIdVal);
		} else {
			setClause = telFormatString("LatestMessageID = %llu, ", msgIdVal);
		}
		int filterType = (peerIds.size() == 1) ? 2 : 1;
		paf::string updateSql = telFormatString(
			"UPDATE FilterTbl SET %s LastUpdateTime = datetime('now') WHERE FilterType = %d AND FilterID = %llu ;",
			setClause.c_str(),
			filterType,
			static_cast<unsigned long long>(matchedFilterId));
		err = m_connection->Execute(updateSql, 0, NULL, NULL, NULL, NULL);
		return TelephonyResult(err);
	}

	int unreadInit = (status != NULL && *status == 7) ? 1 : 0;
	paf::string insertFilterSql = telFormatString(
		"INSERT INTO FilterTbl(FilterType, LatestMessageID, MessageCount, UnreadCount, CreatedTime, LastUpdateTime) VALUES(0, %llu, 1, %d, datetime('now'), datetime('now'));",
		msgIdVal, unreadInit);
	err = m_connection->Execute(insertFilterSql, 0, NULL, NULL, NULL, NULL);
	if (err != 0)
		return TelephonyResult(err);

	SceInt64 newFilterId = m_connection->GetLastInsertRowid();
	for (size_t i = 0; i < peerIds.size(); ++i) {
		paf::string insertPeerSql = telFormatString(
			"INSERT INTO FilterPeerTbl(FilterID, PeerID, CreatedTime, LastUpdateTime) VALUES(%llu, %llu, datetime('now'), datetime('now'));",
			static_cast<unsigned long long>(newFilterId),
			static_cast<unsigned long long>(peerIds[i]));
		err = m_connection->Execute(insertPeerSql, 0, NULL, NULL, NULL, NULL);
		if (err != 0)
			return TelephonyResult(err);
	}
	return TelephonyResult(TEL_OK);
}

/* 0x813E93DE */
TelephonyResult TelSmsDbManager::ResolveOrInsertPeer(const TelPhoneNumber &phoneNumber,
						     SceInt64 *outPeerId)
{
	paf::string selectSql = telFormatString(
		"SELECT PeerID FROM PeerTbl WHERE PhoneNumber = '%s';",
		phoneNumber.GetDigits());

	dbutil::RefPtr<dbutil::Statement> stmt;
	int err = m_connection->Prepare(selectSql, &stmt);
	if (err != 0)
		return TelephonyResult(err);

	if (stmt->Step(1) == 0) {
		dbutil::Value valPeerId;
		stmt->GetValue(0, &valPeerId);
		*outPeerId = valPeerId.data.integer;
		stmt->Step(1);
		stmt->Finalize();
		return TelephonyResult(TEL_OK);
	}

	stmt->Finalize();
	paf::string insertSql = telFormatString(
		"INSERT INTO PeerTbl(PhoneNumber, CreatedTime, LastUpdateTime) VALUES('%s', datetime('now'), datetime('now'));",
		phoneNumber.GetDigits());

	err = m_connection->Execute(insertSql, 0, NULL, NULL, NULL, NULL);
	if (err != 0) {
		m_connection->Rollback();
		return TelephonyResult(err);
	}

	*outPeerId = m_connection->GetLastInsertRowid();
	return TelephonyResult(TEL_OK);
}

/* 0x813E958C */
TelephonyResult TelSmsDbManager::InsertMessage(TelSmsMessage *message)
{
	if (m_connection == NULL)
		return TelephonyResult(kTelErrDbNotOpen);

	int err = m_connection->Begin(0);
	if (err != 0)
		return TelephonyResult(err);

	int status = message->GetFirstPeer().GetStatus();
	paf::string deliverTime = message->GetDeliverTime().FormatIsoString();
	paf::string insertSql = telFormatString(
		"INSERT INTO SmsMessageTbl(MessageKind, MessageType, HistoryTime, CreatedTime, LastUpdateTime, DeliverTime )VALUES(%d, %d, julianday('now'), datetime('now'), datetime('now'), '%s');",
		0, 1, deliverTime.c_str());

	err = m_connection->Execute(insertSql, 0, NULL, NULL, NULL, NULL);
	if (err != 0) {
		m_connection->Rollback();
		return TelephonyResult(err);
	}

	SceInt64 msgId = m_connection->GetLastInsertRowid();
	TelSmsMessageId smsMsgId(static_cast<SceUInt64>(msgId));
	message->SetMessageId(smsMsgId);

	paf::string updateBodySql = telFormatString(
		"UPDATE SmsMessageTbl SET Message = ? WHERE rowid = %llu;",
		static_cast<unsigned long long>(msgId));
	dbutil::RefPtr<dbutil::Statement> stmt;
	err = m_connection->Prepare(updateBodySql, &stmt);
	if (err != 0) {
		m_connection->Rollback();
		return TelephonyResult(err);
	}

	paf::common::String bodyStr(message->GetBody());
	paf::string bodyUtf8 = bodyStr.GetString();
	dbutil::Value val;
	sce_paf_memset(&val, 0, sizeof(val));
	val.type = 4;
	val.data.text = bodyUtf8.c_str();
	val.size = static_cast<int>(sce_paf_strlen(val.data.text));
	stmt->Bind(1, &val, false);
	stmt->Step(1);
	stmt->Finalize();

	paf::vector<SceInt64, TelAllocator<SceInt64> > peerIds;
	SceInt64 peerId = 0;
	TelephonyResult res = ResolveOrInsertPeer(
		message->GetFirstPeer().GetAddress().GetNumber(), &peerId);
	if (res.GetCode() != 0)
		return res;

	peerIds.push_back(peerId);
	paf::string histSql = telFormatString(
		"INSERT INTO SmsHistoryTbl(MessageID, PeerID, Status, CreatedTime, LastUpdateTime) VALUES(%llu, %llu, %d, datetime('now'), datetime('now'));",
		static_cast<unsigned long long>(msgId),
		static_cast<unsigned long long>(peerId),
		status);
	err = m_connection->Execute(histSql, 0, NULL, NULL, NULL, NULL);
	if (err != 0) {
		m_connection->Rollback();
		return TelephonyResult(err);
	}

	UpdateFilterForPeers(peerIds, smsMsgId, &status, true);

	err = m_connection->Commit();
	if (err != 0) {
		m_connection->Rollback();
		return TelephonyResult(err);
	}

	TelSmsDbMessageIdEvent ev(TEL_SMS_DB_EVENT_MESSAGE_INSERTED, status, -1, smsMsgId);
	NotifyObservers(ev);
	return TelephonyResult(TEL_OK);
}

/* 0x813ED092 */
TelephonyResult TelSmsDbManager::GetMessageStatus(const TelSmsMessageId &messageId,
						  int *outStatus)
{
	if (m_connection == NULL)
		return TelephonyResult(kTelErrDbNotOpen);

	paf::string sql = telFormatString(
		"SELECT SmsHistoryTbl.Status FROM SmsHistoryTbl WHERE MessageID = %llu;",
		static_cast<unsigned long long>(messageId.GetValue()));

	dbutil::RefPtr<dbutil::Statement> stmt;
	int err = m_connection->Prepare(sql, &stmt);
	if (err != 0)
		return TelephonyResult(err);

	if (stmt->Step(1) != 0)
		return TelephonyResult(kTelErrDbNotFound);

	dbutil::Value val;
	stmt->GetValue(0, &val);
	*outStatus = static_cast<int>(val.data.integer);
	stmt->Finalize();
	return TelephonyResult(TEL_OK);
}

/* 0x813EA01A */
TelephonyResult TelSmsDbManager::UpdateMessageStatus(const TelSmsMessageId &messageId,
						     const int *status)
{
	if (m_connection == NULL)
		return TelephonyResult(kTelErrDbNotOpen);

	paf::string sql = telFormatString(
		"UPDATE SmsHistoryTbl SET Status = %d, LastUpdateTime = datetime('now') WHERE MessageID = %llu;",
		*status,
		static_cast<unsigned long long>(messageId.GetValue()));

	int err = m_connection->Begin(0);
	if (err != 0)
		return TelephonyResult(err);

	err = m_connection->Execute(sql, 0, NULL, NULL, NULL, NULL);
	if (err != 0) {
		m_connection->Rollback();
		return TelephonyResult(err);
	}

	err = m_connection->Commit();
	if (err != 0) {
		m_connection->Rollback();
		return TelephonyResult(err);
	}

	TelSmsDbMessageIdEvent ev(TEL_SMS_DB_EVENT_STATUS_UPDATED, *status, -1, messageId);
	NotifyObservers(ev);
	return TelephonyResult(TEL_OK);
}

/* 0x813EA17C */
TelephonyResult TelSmsDbManager::UpdateMessageStatusForPeer(
	const TelSmsMessageId &messageId,
	const TelPhoneNumber &phoneNumber,
	const int *status)
{
	if (m_connection == NULL)
		return TelephonyResult(kTelErrDbNotOpen);

	int err = m_connection->Begin(0);
	if (err != 0)
		return TelephonyResult(err);

	SceInt64 peerId = 0;
	TelephonyResult res = ResolveOrInsertPeer(phoneNumber, &peerId);
	if (res.GetCode() != 0)
		return res;

	paf::string sql = telFormatString(
		"UPDATE SmsHistoryTbl SET Status = %d, LastUpdateTime = datetime('now') WHERE MessageID = %llu AND PeerID = %llu;",
		*status,
		static_cast<unsigned long long>(messageId.GetValue()),
		static_cast<unsigned long long>(peerId));

	err = m_connection->Execute(sql, 0, NULL, NULL, NULL, NULL);
	if (err != 0) {
		m_connection->Rollback();
		return TelephonyResult(err);
	}

	paf::vector<SceInt64, TelAllocator<SceInt64> > peerIds;
	peerIds.push_back(peerId);
	UpdateFilterForPeers(peerIds, messageId, status, false);

	err = m_connection->Commit();
	if (err != 0) {
		m_connection->Rollback();
		return TelephonyResult(err);
	}

	TelSmsDbMessageIdEvent ev(TEL_SMS_DB_EVENT_STATUS_UPDATED, *status, -1, messageId);
	NotifyObservers(ev);
	return TelephonyResult(TEL_OK);
}

/* 0x813EA496 */
TelephonyResult TelSmsDbManager::DeleteMessages(
	const paf::vector<TelSmsMessageId> &messageIds)
{
	if (m_connection == NULL)
		return TelephonyResult(kTelErrDbNotOpen);

	int err = m_connection->Begin(0);
	if (err != 0)
		return TelephonyResult(err);

	for (size_t i = 0; i < messageIds.size(); ++i) {
		paf::string sql = telFormatString(
			"DELETE FROM SmsMessageTbl WHERE MessageID = %llu;",
			static_cast<unsigned long long>(messageIds[i].GetValue()));
		err = m_connection->Execute(sql, 0, NULL, NULL, NULL, NULL);
		if (err != 0) {
			m_connection->Rollback();
			return TelephonyResult(err);
		}
	}

	err = m_connection->Commit();
	if (err != 0) {
		m_connection->Rollback();
		return TelephonyResult(err);
	}

	for (size_t i = 0; i < messageIds.size(); ++i) {
		TelSmsDbMessageIdEvent ev(TEL_SMS_DB_EVENT_MESSAGE_DELETED, -1, -1, messageIds[i]);
		NotifyObservers(ev);
	}
	return TelephonyResult(TEL_OK);
}

/* 0x813EA672 */
TelephonyResult TelSmsDbManager::DeleteAllMessages()
{
	if (m_connection == NULL)
		return TelephonyResult(kTelErrDbNotOpen);

	static const char *const kTables[] = {
		"DELETE FROM SmsMessageTbl;",
		"DELETE FROM SmsPduTbl;",
		"DELETE FROM PeerTbl;",
		"DELETE FROM SmsHistoryTbl;"
	};

	int err = m_connection->Begin(0);
	if (err != 0)
		return TelephonyResult(err);

	for (size_t i = 0; i < 4; ++i) {
		paf::string sql = telFormatString(kTables[i]);
		err = m_connection->Execute(sql, 0, NULL, NULL, NULL, NULL);
		if (err != 0) {
			m_connection->Rollback();
			return TelephonyResult(err);
		}
	}

	err = m_connection->Commit();
	if (err != 0) {
		m_connection->Rollback();
		return TelephonyResult(err);
	}

	TelEventInfo ev(TEL_SMS_DB_EVENT_ALL_DELETED, -1, -1);
	NotifyObservers(ev);
	return TelephonyResult(TEL_OK);
}

/* 0x813EA8D0 */
TelephonyResult TelSmsDbManager::FindMessageIdsByFilter(
	const TelSmsFilter &filter,
	paf::vector<TelSmsMessageId> *outIds)
{
	paf::string whereClause;
	if (!filter.GetAddresses().empty()) {
		paf::string inList = buildPhoneNumberInClause(filter.GetAddresses());
		whereClause = telFormatString("WHERE PeerTbl.PhoneNumber IN (%s)", inList.c_str());
	}

	paf::string sql = telFormatString(
		"SELECT DISTINCT SmsMessageTbl.MessageID FROM SmsMessageTbl INNER JOIN SmsHistoryTbl ON SmsMessageTbl.MessageID = SmsHistoryTbl.MessageID INNER JOIN PeerTbl ON SmsHistoryTbl.PeerID = PeerTbl.PeerID %s;",
		whereClause.c_str());

	dbutil::RefPtr<dbutil::Statement> stmt;
	int err = m_connection->Prepare(sql, &stmt);
	if (err != 0)
		return TelephonyResult(err);

	while (stmt->Step(1) == 0) {
		dbutil::Value val;
		stmt->GetValue(0, &val);
		outIds->push_back(TelSmsMessageId(static_cast<SceUInt64>(val.data.integer)));
	}
	stmt->Finalize();
	return TelephonyResult(TEL_OK);
}

/* 0x813EAC8A */
TelephonyResult TelSmsDbManager::DeleteMessagesByFilter(const TelSmsFilter &filter)
{
	if (m_connection == NULL)
		return TelephonyResult(kTelErrDbNotOpen);

	paf::string whereClause;
	if (filter.IsOutgoingOnly()) {
		whereClause = "WHERE MessageType = 1";
	} else if (filter.IsIncomingOnly()) {
		whereClause = "WHERE MessageType = 2";
	} else {
		paf::vector<TelSmsMessageId> ids;
		TelephonyResult res = FindMessageIdsByFilter(filter, &ids);
		if (res.GetCode() != 0)
			return res;
		if (ids.empty())
			return TelephonyResult(TEL_OK);
		paf::string inList = buildIdInClause(ids);
		whereClause = telFormatString("WHERE MessageID IN (%s)", inList.c_str());
	}

	paf::string sql = telFormatString("DELETE FROM SmsMessageTbl %s ;", whereClause.c_str());
	int err = m_connection->Begin(0);
	if (err != 0)
		return TelephonyResult(err);

	err = m_connection->Execute(sql, 0, NULL, NULL, NULL, NULL);
	if (err != 0) {
		m_connection->Rollback();
		return TelephonyResult(err);
	}

	err = m_connection->Commit();
	if (err != 0) {
		m_connection->Rollback();
		return TelephonyResult(err);
	}
	return TelephonyResult(TEL_OK);
}

/* 0x813EB05E */
TelephonyResult TelSmsDbManager::GetMessageById(const TelSmsMessageId &messageId,
						TelSmsMessage *outMessage)
{
	TelephonyResult res;
	if (m_connection == NULL) {
		res.SetCode(kTelErrDbNotOpen);
		return res;
	}
	if (!messageId.IsValid()) {
		res.SetCode(kTelErrDbInvalidType);
		return res;
	}

	paf::string sql = telFormatString(
		"SELECT SmsMessageTbl.MessageID, SmsMessageTbl.MessageKind, SmsMessageTbl.MessageType, strftime('%%Y-%%m-%%d %%H:%%M:%%f', HistoryTime, 'localtime'), PeerTbl.PhoneNumber, SmsHistoryTbl.Status, SmsMessageTbl.Message, strftime('%%Y-%%m-%%d %%H:%%M:%%f', DeliverTime, 'localtime') FROM SmsMessageTbl INNER JOIN SmsHistoryTbl ON SmsMessageTbl.MessageID = SmsHistoryTbl.MessageID INNER JOIN PeerTbl ON PeerTbl.PeerID = SmsHistoryTbl.PeerID WHERE SmsMessageTbl.MessageID = %llu ;",
		static_cast<unsigned long long>(messageId.GetValue()));

	dbutil::RefPtr<dbutil::Statement> stmt;
	int err = m_connection->Prepare(sql, &stmt);
	if (err != 0) {
		res.SetCode(err);
		return res;
	}

	if (stmt->Step(1) != 0) {
		res.SetCode(kTelErrDbNotFound);
		return res;
	}

	TelObjectList<TelSmsPeerInfo> peers;
	do {
		dbutil::Value valId, valKind, valType, valHistTime;
		dbutil::Value valPhone, valStatus, valBody, valDelivTime;
		stmt->GetValue(0, &valId);
		stmt->GetValue(1, &valKind);
		stmt->GetValue(2, &valType);
		stmt->GetValue(3, &valHistTime);
		stmt->GetValue(4, &valPhone);
		stmt->GetValue(5, &valStatus);
		stmt->GetValue(6, &valBody);
		stmt->GetValue(7, &valDelivTime);

		TelSmsMessageId id(static_cast<SceUInt64>(valId.data.integer));
		TelSmsAddress addr;
		addr.CopyFrom(TelPhoneNumber(valPhone.data.text), "");
		int status = static_cast<int>(valStatus.data.integer);
		int deliveryResult = 4;
		TelSmsPeerInfo peer(addr, status, false, 0, deliveryResult);
		peers.GetItems().push_back(peer);

		paf::string bodyUtf8;
		bodyUtf8.assign(valBody.data.text, static_cast<SceSize>(valBody.size));
		paf::common::String bodyStr(bodyUtf8);
		paf::wstring bodyW = bodyStr.GetWString();

		paf::string histStr;
		if (valHistTime.data.text != NULL)
			histStr.assign(valHistTime.data.text, sce_paf_strlen(valHistTime.data.text));
		TelDateTime historyTime;
		historyTime.ParseIsoString(histStr);

		paf::string delivStr;
		if (valDelivTime.data.text != NULL)
			delivStr.assign(valDelivTime.data.text, sce_paf_strlen(valDelivTime.data.text));
		TelDateTime deliverTime;
		deliverTime.ParseIsoString(delivStr);

		outMessage->SetMessageId(id);
		outMessage->SetBody(bodyW);
		outMessage->SetHistoryTime(historyTime);
		outMessage->SetDeliverTime(deliverTime);
	} while (stmt->Step(1) == 0);

	outMessage->SetPeers(peers.GetItems());
	stmt->Finalize();
	return res;
}

/* 0x813EB40A */
paf::string TelSmsDbManager::FormatTimeModifier(TelSmsTimeUnit timeUnit,
						int timeOffset) const
{
	paf::string result;

	switch (timeUnit) {
	case TEL_SMS_TIME_SECONDS:
		result = telFormatString("%d seconds", timeOffset);
		break;
	case TEL_SMS_TIME_MINUTES:
		result = telFormatString("%d minutes", timeOffset);
		break;
	case TEL_SMS_TIME_HOURS:
		result = telFormatString("%d hours", timeOffset);
		break;
	case TEL_SMS_TIME_DAYS:
		result = telFormatString("%d days", timeOffset);
		break;
	case TEL_SMS_TIME_MONTHS:
		result = telFormatString("%d months", timeOffset);
		break;
	case TEL_SMS_TIME_YEARS:
		result = telFormatString("%d years", timeOffset);
		break;
	default:
		break;
	}
	return result;
}

/* 0x813EB55C */
TelephonyResult TelSmsDbManager::FindConcatenatedMessage(
	TelSmsTimeUnit timeUnit, int timeOffset,
	const TelSmsAddress &sender, int csmsReferenceNumber,
	const int *status, TelSmsMessage *outMessage)
{
	if (m_connection == NULL)
		return TelephonyResult(kTelErrDbNotOpen);

	paf::string mod = FormatTimeModifier(timeUnit, timeOffset);
	paf::string sql = telFormatString(
		"SELECT SmsMessageTbl.MessageID, SmsMessageTbl.MessageKind, SmsMessageTbl.MessageType, strftime('%%Y-%%m-%%d %%H:%%M:%%f', HistoryTime, 'localtime'), SmsMessageTbl.Message FROM SmsMessageTbl INNER JOIN SmsPduTbl ON SmsMessageTbl.MessageID = SmsPduTbl.MessageID INNER JOIN PeerTbl ON SmsPduTbl.PeerID = PeerTbl.PeerID INNER JOIN SmsHistoryTbl ON SmsMessageTbl.MessageID = SmsHistoryTbl.MessageID WHERE PeerTbl.PhoneNumber = '%s' AND SmsPduTbl.CsmsReferenceNumber = %d AND datetime('now', '%s') < SmsPduTbl.LastUpdateTime AND SmsHistoryTbl.Status = %d;",
		sender.GetNumber().GetDigits(),
		csmsReferenceNumber,
		mod.c_str(),
		*status);

	dbutil::RefPtr<dbutil::Statement> stmt;
	int err = m_connection->Prepare(sql, &stmt);
	if (err != 0)
		return TelephonyResult(err);

	if (stmt->Step(1) != 0)
		return TelephonyResult(kTelErrDbNotFound);

	dbutil::Value valId;
	stmt->GetValue(0, &valId);
	outMessage->SetMessageId(TelSmsMessageId(static_cast<SceUInt64>(valId.data.integer)));
	stmt->Finalize();
	return TelephonyResult(TEL_OK);
}

/* 0x813EB8FE */
TelephonyResult TelSmsDbManager::GetTotalMessageCount(int *outCount)
{
	TelephonyResult res;
	if (m_connection == NULL) {
		res.SetCode(kTelErrDbNotOpen);
		return res;
	}

	paf::string sql = telFormatString("SELECT COUNT(*) FROM SmsMessageTbl;");
	dbutil::RefPtr<dbutil::Statement> stmt;
	int err = m_connection->Prepare(sql, &stmt);
	if (err != 0) {
		res.SetCode(err);
		return res;
	}

	*outCount = 0;
	while (stmt->Step(1) == 0) {
		dbutil::Value val;
		stmt->GetValue(0, &val);
		*outCount = static_cast<int>(val.data.integer);
	}
	stmt->Finalize();
	return res;
}

/* 0x813EB9CC */
void TelSmsDbManager::ReadMessageList(dbutil::RefPtr<dbutil::Statement> *statement,
				      paf::vector<TelSmsMessage> *outMessages,
				      bool appendOrder)
{
	outMessages->clear();

	TelSmsMessageId msgId;
	TelSmsAddress addr;
	paf::wstring body;
	TelSmsMessage msg;

	while ((*statement)->Step(1) == 0) {
		dbutil::Value valId;
		dbutil::Value valStatus;
		(*statement)->GetValue(0, &valId);
		(*statement)->GetValue(1, &valStatus);

		msgId.SetValue(static_cast<SceUInt64>(valId.data.integer));
		int status = static_cast<int>(valStatus.data.integer);
		paf::common::String bodyStr;
		body = bodyStr.GetWString();
		TelDateTime dt;
		TelSmsPeerInfo peer(addr, status, false, 0, 4);
		msg.SetReceivedData(msgId, peer, body, dt);

		if (appendOrder)
			outMessages->push_back(msg);
		else
			outMessages->insert(outMessages->begin(), msg);
	}
	(*statement)->Finalize();
}

/* 0x813EBBC2 */
TelephonyResult TelSmsDbManager::GetMessagesPaged(int offset, int limit,
						  paf::vector<TelSmsMessage> *outMessages)
{
	if (m_connection == NULL)
		return TelephonyResult(kTelErrDbNotOpen);

	paf::string sql = telFormatString(
		"SELECT MessageID, DataType, strftime('%%Y-%%m-%%d %%H:%%M:%%f', HistoryTime, 'localtime'), Peer, Message FROM SmsMessageTbl LIMIT %d OFFSET %d;",
		limit, offset);
	dbutil::RefPtr<dbutil::Statement> stmt;
	int err = m_connection->Prepare(sql, &stmt);
	if (err != 0)
		return TelephonyResult(err);

	ReadMessageList(&stmt, outMessages, true);
	return TelephonyResult(TEL_OK);
}

/* 0x813EBC82 */
TelephonyResult TelSmsDbManager::GetLatestMessageStatuses(
	int limit, paf::vector<TelSmsMessage> *outMessages)
{
	TelephonyResult res;
	if (m_connection == NULL) {
		res.SetCode(kTelErrDbNotOpen);
		return res;
	}

	paf::string sql = telFormatString(
		"SELECT MessageID, Status FROM SmsHistoryTbl LIMIT %d;", limit);
	dbutil::RefPtr<dbutil::Statement> stmt;
	int err = m_connection->Prepare(sql, &stmt);
	if (err != 0) {
		res.SetCode(err);
		return res;
	}

	ReadMessageList(&stmt, outMessages, true);
	return res;
}

/* 0x813EBD3C */
TelephonyResult TelSmsDbManager::GetMessagesBefore(const TelSmsMessageId &cursorId,
						   int limit,
						   paf::vector<TelSmsMessage> *outMessages)
{
	if (m_connection == NULL)
		return TelephonyResult(kTelErrDbNotOpen);

	paf::string sql = telFormatString(
		"SELECT SmsMessageTbl.MessageID, SmsMessageTbl.MessageType, strftime('%%Y-%%m-%%d %%H:%%M:%%f', HistoryTime, 'localtime') FROM SmsMessageTbl WHERE SmsMessageTbl.MessageID < %llu ORDER BY SmsMessageTbl.MessageID DESC LIMIT %d;",
		static_cast<unsigned long long>(cursorId.GetValue()), limit);
	dbutil::RefPtr<dbutil::Statement> stmt;
	int err = m_connection->Prepare(sql, &stmt);
	if (err != 0)
		return TelephonyResult(err);

	ReadMessageList(&stmt, outMessages, true);
	return TelephonyResult(TEL_OK);
}

/* 0x813EBE08 */
TelephonyResult TelSmsDbManager::GetMessagesAfter(const TelSmsMessageId &cursorId,
						  int limit,
						  paf::vector<TelSmsMessage> *outMessages)
{
	if (m_connection == NULL)
		return TelephonyResult(kTelErrDbNotOpen);

	paf::string sql = telFormatString(
		"SELECT SmsMessageTbl.MessageID, SmsMessageTbl.MessageType, strftime('%%Y-%%m-%%d %%H:%%M:%%f', HistoryTime, 'localtime') FROM SmsMessageTbl WHERE SmsMessageTbl.MessageID > %llu ORDER BY SmsMessageTbl.MessageID ASC LIMIT %d;",
		static_cast<unsigned long long>(cursorId.GetValue()), limit);
	dbutil::RefPtr<dbutil::Statement> stmt;
	int err = m_connection->Prepare(sql, &stmt);
	if (err != 0)
		return TelephonyResult(err);

	ReadMessageList(&stmt, outMessages, false);
	return TelephonyResult(TEL_OK);
}

/* 0x813EBED4 */
TelephonyResult TelSmsDbManager::GetMessagesBetween(
	const TelSmsMessageId &upperId,
	const TelSmsMessageId &lowerId,
	int limit,
	paf::vector<TelSmsMessage> *outMessages)
{
	if (m_connection == NULL)
		return TelephonyResult(kTelErrDbNotOpen);

	paf::string sql = telFormatString(
		"SELECT SmsMessageTbl.MessageID, SmsMessageTbl.MessageType, strftime('%%Y-%%m-%%d %%H:%%M:%%f', HistoryTime, 'localtime') FROM SmsMessageTbl WHERE SmsMessageTbl.MessageID < %llu AND SmsMessageTbl.MessageID > %llu ORDER BY SmsMessageTbl.MessageID DESC LIMIT %d;",
		static_cast<unsigned long long>(upperId.GetValue()),
		static_cast<unsigned long long>(lowerId.GetValue()),
		limit);
	dbutil::RefPtr<dbutil::Statement> stmt;
	int err = m_connection->Prepare(sql, &stmt);
	if (err != 0)
		return TelephonyResult(err);

	ReadMessageList(&stmt, outMessages, true);
	return TelephonyResult(TEL_OK);
}

/* 0x813EBFBE */
TelephonyResult TelSmsDbManager::GetConnection(dbutil::Connection **outConnection)
{
	TelephonyResult res;
	if (m_connection == NULL) {
		res.SetCode(kTelErrDbNotOpen);
		return res;
	}

	*outConnection = m_connection;
	return res;
}

/* 0x813EBFE2 */
TelephonyResult TelSmsDbManager::BuildFilterQueries(const TelSmsFilter &filter,
						    paf::string *outCountSql,
						    paf::string *outSelectSql)
{
	TelephonyResult res;
	paf::string whereClause;
	if (filter.IsOutgoingOnly()) {
		whereClause = "WHERE SmsMessageTbl.MessageType = 1";
	} else if (filter.IsIncomingOnly()) {
		whereClause = "WHERE SmsMessageTbl.MessageType = 2";
	} else if (filter.IsAllMessages()) {
		/* no WHERE clause */
	} else if (!filter.GetAddresses().empty()) {
		paf::string inList = buildPhoneNumberInClause(filter.GetAddresses());
		whereClause = telFormatString(
			"WHERE SmsMessageTbl.MessageID IN ( SELECT SmsHistoryTbl.MessageID FROM SmsHistoryTbl WHERE SmsHistoryTbl.PeerID IN ( SELECT PeerTbl.PeerID FROM PeerTbl WHERE PeerTbl.PhoneNumber IN (%s) ) )",
			inList.c_str());
	} else {
		res.SetCode(kTelErrDbInvalidType);
		return res;
	}

	*outSelectSql = telFormatString(
		"SELECT DISTINCT SmsMessageTbl.MessageID, SmsMessageTbl.MessageType, strftime('%%Y-%%m-%%d %%H:%%M:%%f', HistoryTime, 'localtime'), SmsMessageTbl.Message, datetime(SmsMessageTbl.CreatedTime, 'localtime'), datetime(SmsMessageTbl.LastUpdateTime, 'localtime'), datetime(SmsMessageTbl.DeliverTime, 'localtime') FROM SmsMessageTbl %s ORDER BY SmsMessageTbl.MessageID DESC;",
		whereClause.c_str());
	*outCountSql = telFormatString(
		"SELECT DISTINCT COUNT(*) FROM SmsMessageTbl %s ORDER BY SmsMessageTbl.MessageID DESC;",
		whereClause.c_str());
	return res;
}

/* 0x813EC264 */
TelephonyResult TelSmsDbManager::BuildFilterListQueries(const int *sortKey,
							paf::string *outCountSql,
							paf::string *outSelectSql)
{
	const char *orderCol = (*sortKey == TEL_SMS_SORT_MESSAGE_COUNT)
		? "MessageCount"
		: "LastUpdateTime";
	*outCountSql = "SELECT COUNT(*) FROM FilterTbl;";
	*outSelectSql = telFormatString(
		"SELECT FilterID, FilterType, LatestMessageID, MessageCount, UnreadCount, datetime(CreatedTime, 'localtime'), datetime(LastUpdateTime, 'localtime') FROM FilterTbl ORDER BY %s DESC;",
		orderCol);
	return TelephonyResult(TEL_OK);
}

/* 0x813EC38A */
TelephonyResult TelSmsDbManager::LoadFilterPeers(TelSmsFilter *filter)
{
	if (m_connection == NULL)
		return TelephonyResult(kTelErrDbNotOpen);

	paf::string sql = telFormatString(
		"SELECT PeerTbl.PhoneNumber FROM PeerTbl INNER JOIN FilterPeerTbl ON PeerTbl.PeerID = FilterPeerTbl.PeerID WHERE FilterPeerTbl.FilterID = %llu;",
		static_cast<unsigned long long>(filter->GetFilterId().GetValue()));

	dbutil::RefPtr<dbutil::Statement> stmt;
	int err = m_connection->Prepare(sql, &stmt);
	if (err != 0)
		return TelephonyResult(err);

	TelObjectList<TelSmsAddress> addrs;
	while (stmt->Step(1) == 0) {
		dbutil::Value val;
		stmt->GetValue(0, &val);
		TelSmsAddress addr;
		addr.CopyFrom(TelPhoneNumber(val.data.text), "");
		addrs.push_back(addr);
	}
	stmt->Finalize();
	filter->SetAddresses(addrs.GetItems());
	return TelephonyResult(TEL_OK);
}

/* 0x813EC53C */
TelephonyResult TelSmsDbManager::FindMessageIdsByStatus(
	const int *status, paf::vector<TelSmsMessageId> *outIds)
{
	if (m_connection == NULL)
		return TelephonyResult(kTelErrDbNotOpen);

	paf::string sql = telFormatString(
		"SELECT SmsHistoryTbl.MessageID FROM SmsHistoryTbl WHERE SmsHistoryTbl.Status = %d ;",
		*status);

	dbutil::RefPtr<dbutil::Statement> stmt;
	int err = m_connection->Prepare(sql, &stmt);
	if (err != 0)
		return TelephonyResult(err);

	while (stmt->Step(1) == 0) {
		dbutil::Value val;
		stmt->GetValue(0, &val);
		outIds->push_back(TelSmsMessageId(static_cast<SceUInt64>(val.data.integer)));
	}
	stmt->Finalize();
	return TelephonyResult(TEL_OK);
}

/* 0x813EC6D6 */
TelephonyResult TelSmsDbManager::GetConcatenatedPduStatus(
	const TelSmsMessageId &messageId,
	TelSmsAddress *outSender,
	int *outReferenceNumber,
	int *outTotalNumber,
	int *outReceivedCount)
{
	if (m_connection == NULL)
		return TelephonyResult(kTelErrDbNotOpen);

	unsigned long long msgIdVal = static_cast<unsigned long long>(messageId.GetValue());
	paf::string sql = telFormatString(
		"SELECT PeerTbl.PhoneNumber, SmsPduTbl.CsmsReferenceNumber, SmsPduTbl.TotalNumber FROM SmsPduTbl INNER JOIN SmsHistoryTbl ON SmsPduTbl.MessageID = SmsHistoryTbl.MessageID INNER JOIN PeerTbl ON PeerTbl.PeerID = SmsHistoryTbl.PeerID WHERE SmsPduTbl.MessageID = %llu ;",
		msgIdVal);

	dbutil::RefPtr<dbutil::Statement> stmt;
	int err = m_connection->Prepare(sql, &stmt);
	if (err != 0)
		return TelephonyResult(err);

	if (stmt->Step(1) != 0)
		return TelephonyResult(kTelErrDbNotFound);

	dbutil::Value valPhone, valRef, valTotal;
	stmt->GetValue(0, &valPhone);
	stmt->GetValue(1, &valRef);
	stmt->GetValue(2, &valTotal);
	outSender->CopyFrom(TelPhoneNumber(valPhone.data.text), "");
	*outReferenceNumber = static_cast<int>(valRef.data.integer);
	*outTotalNumber = static_cast<int>(valTotal.data.integer);
	stmt->Finalize();

	paf::string countSql = telFormatString(
		"SELECT count(*) FROM ( SELECT * FROM SmsPduTbl WHERE SmsPduTbl.MessageID = %llu GROUP BY SmsPduTbl.CsmsSequenceNumber ) ;",
		msgIdVal);
	dbutil::RefPtr<dbutil::Statement> countStmt;
	err = m_connection->Prepare(countSql, &countStmt);
	if (err != 0)
		return TelephonyResult(err);

	if (countStmt->Step(1) == 0) {
		dbutil::Value valCnt;
		countStmt->GetValue(0, &valCnt);
		*outReceivedCount = static_cast<int>(valCnt.data.integer);
	}
	countStmt->Finalize();
	return TelephonyResult(TEL_OK);
}

/* 0x813EC944 */
TelephonyResult TelSmsDbManager::InsertPdu(const TelSmsMessageId &messageId,
					   const TelSmsAddress &sender,
					   int csmsReferenceNumber,
					   int csmsSequenceNumber,
					   int totalNumber,
					   const TelSmsProtocolDataUnit &pdu,
					   SceInt64 *outRowId)
{
	if (m_connection == NULL)
		return TelephonyResult(kTelErrDbNotOpen);

	SceInt64 peerId = 0;
	TelephonyResult res = ResolveOrInsertPeer(sender.GetNumber(), &peerId);
	if (res.GetCode() != 0)
		return res;

	paf::string sql = telFormatString(
		"INSERT INTO SmsPduTbl(MessageID, PeerID, CsmsReferenceNumber, CsmsSequenceNumber, TotalNumber, CreatedTime, LastUpdateTime, Pdu, DeliverTime) VALUES(%llu, %llu, %d, %d, %d, datetime('now'), datetime('now'), ?, datetime('now'));",
		static_cast<unsigned long long>(messageId.GetValue()),
		static_cast<unsigned long long>(peerId),
		csmsReferenceNumber, csmsSequenceNumber, totalNumber);

	dbutil::RefPtr<dbutil::Statement> stmt;
	int err = m_connection->Prepare(sql, &stmt);
	if (err != 0)
		return TelephonyResult(err);

	dbutil::Value val;
	sce_paf_memset(&val, 0, sizeof(val));
	val.type = 4;
	val.data.blob = pdu.GetRawData();
	val.size = static_cast<int>(pdu.GetLength());
	stmt->Bind(1, &val, false);
	stmt->Step(1);
	stmt->Finalize();

	if (outRowId != NULL)
		*outRowId = m_connection->GetLastInsertRowid();
	return TelephonyResult(TEL_OK);
}

/* 0x813ECB4A */
TelephonyResult TelSmsDbManager::CountReceivedPdus(TelSmsTimeUnit timeUnit,
						   int timeOffset,
						   const TelSmsAddress &sender,
						   int csmsReferenceNumber,
						   const int *status,
						   int *outCount)
{
	if (m_connection == NULL)
		return TelephonyResult(kTelErrDbNotOpen);

	SceInt64 peerId = 0;
	TelephonyResult res = ResolveOrInsertPeer(sender.GetNumber(), &peerId);
	if (res.GetCode() != 0)
		return res;

	paf::string mod = FormatTimeModifier(timeUnit, timeOffset);
	paf::string sql = telFormatString(
		"SELECT Count(*) FROM ( SELECT * FROM SmsPduTbl INNER JOIN SmsHistoryTbl ON SmsPduTbl.MessageID = SmsHistoryTbl.MessageID WHERE SmsPduTbl.PeerId = %llu AND SmsPduTbl.CsmsReferenceNumber = %d AND datetime('now', '%s') < SmsPduTbl.LastUpdateTime AND SmsHistoryTbl.Status = %d GROUP BY SmsPduTbl.CsmsSequenceNumber ) ;",
		static_cast<unsigned long long>(peerId),
		csmsReferenceNumber,
		mod.c_str(),
		*status);

	dbutil::RefPtr<dbutil::Statement> stmt;
	int err = m_connection->Prepare(sql, &stmt);
	if (err != 0)
		return TelephonyResult(err);

	if (stmt->Step(1) == 0) {
		dbutil::Value val;
		stmt->GetValue(0, &val);
		*outCount = static_cast<int>(val.data.integer);
	}
	stmt->Finalize();
	return TelephonyResult(TEL_OK);
}

/* 0x813ECD26 */
TelephonyResult TelSmsDbManager::GetPdu(const TelSmsMessageId &messageId,
					const TelSmsAddress &sender,
					int csmsReferenceNumber,
					int csmsSequenceNumber,
					int totalNumber,
					TelSmsProtocolDataUnit *outPdu)
{
	if (m_connection == NULL)
		return TelephonyResult(kTelErrDbNotOpen);

	SceInt64 peerId = 0;
	TelephonyResult res = ResolveOrInsertPeer(sender.GetNumber(), &peerId);
	if (res.GetCode() != 0)
		return res;

	paf::string sql = telFormatString(
		"SELECT SmsPduTbl.Pdu FROM SmsPduTbl WHERE SmsPduTbl.MessageID = %llu AND SmsPduTbl.PeerID = %llu AND SmsPduTbl.csmsReferenceNumber = %d AND SmsPduTbl.csmsSequenceNumber = %d AND SmsPduTbl.TotalNumber = %d;",
		static_cast<unsigned long long>(messageId.GetValue()),
		static_cast<unsigned long long>(peerId),
		csmsReferenceNumber, csmsSequenceNumber, totalNumber);

	dbutil::RefPtr<dbutil::Statement> stmt;
	int err = m_connection->Prepare(sql, &stmt);
	if (err != 0)
		return TelephonyResult(err);

	if (stmt->Step(1) != 0)
		return TelephonyResult(kTelErrDbNotFound);

	dbutil::Value val;
	stmt->GetValue(0, &val);
	if (val.data.blob != NULL && val.size > 0)
		outPdu->SetBytes(val.data.blob, static_cast<SceSize>(val.size));
	stmt->Finalize();
	return TelephonyResult(TEL_OK);
}

/* 0x813ECF6E */
TelephonyResult TelSmsDbManager::DeletePdusByMessageId(const SceUInt64 *messageId)
{
	if (m_connection == NULL)
		return TelephonyResult(kTelErrDbNotOpen);

	paf::string sql = telFormatString(
		"DELETE FROM SmsPduTbl WHERE MessageID = %llu ;",
		static_cast<unsigned long long>(*messageId));

	int err = m_connection->Begin(0);
	if (err != 0)
		return TelephonyResult(err);

	err = m_connection->Execute(sql, 0, NULL, NULL, NULL, NULL);
	if (err != 0) {
		m_connection->Rollback();
		return TelephonyResult(err);
	}

	err = m_connection->Commit();
	if (err != 0) {
		m_connection->Rollback();
		return TelephonyResult(err);
	}
	return TelephonyResult(TEL_OK);
}

/* 0x813ED19A */
TelephonyResult TelSmsDbManager::UpdateMessageBody(const TelSmsMessageId &messageId,
						   const char *utf8Body, SceSize length)
{
	if (m_connection == NULL)
		return TelephonyResult(kTelErrDbNotOpen);

	paf::string sql = telFormatString(
		"UPDATE SmsMessageTbl SET Message=? WHERE MessageID = %llu;",
		static_cast<unsigned long long>(messageId.GetValue()));

	dbutil::RefPtr<dbutil::Statement> stmt;
	int err = m_connection->Prepare(sql, &stmt);
	if (err != 0)
		return TelephonyResult(err);

	dbutil::Value val;
	sce_paf_memset(&val, 0, sizeof(val));
	val.type = 4;
	val.data.text = utf8Body;
	val.size = static_cast<int>(length);

	err = stmt->Bind(1, &val, false);
	if (err != 0)
		return TelephonyResult(err);

	int stepRes = stmt->Step(1);
	if (static_cast<unsigned int>(stepRes) >= 2u)
		return TelephonyResult(stepRes);

	stmt->Finalize();
	return TelephonyResult(TEL_OK);
}

/* 0x813ED30A */
TelephonyResult TelSmsDbManager::PruneOldMessages(int keepCount)
{
	TelephonyResult res;
	if (keepCount == 0)
		return res;

	int err = m_connection->Begin(0);
	if (err != 0) {
		res.SetCode(err);
		return res;
	}

	paf::string sql;
	sql = telFormatString(
		"DELETE FROM SmsPduTbl WHERE MessageID IN (SELECT MessageID FROM SmsMessageTbl ORDER BY MessageID DESC LIMIT -1 OFFSET %d );",
		keepCount);
	err = m_connection->Execute(sql, 0, NULL, NULL, NULL, NULL);
	if (err != 0) {
		m_connection->Rollback();
		res.SetCode(err);
		return res;
	}

	sql = telFormatString(
		"DELETE FROM SmsHistoryTbl WHERE MessageID IN (SELECT MessageID FROM SmsMessageTbl ORDER BY MessageID DESC LIMIT -1 OFFSET %d );",
		keepCount);
	err = m_connection->Execute(sql, 0, NULL, NULL, NULL, NULL);
	if (err != 0) {
		m_connection->Rollback();
		res.SetCode(err);
		return res;
	}

	sql = telFormatString(
		"DELETE FROM SmsMessageTbl WHERE MessageID IN( SELECT MessageID FROM SmsMessageTBl ORDER BY MessageID DESC LIMIT -1 OFFSET %d);",
		keepCount);
	err = m_connection->Execute(sql, 0, NULL, NULL, NULL, NULL);
	if (err != 0) {
		m_connection->Rollback();
		res.SetCode(err);
		return res;
	}

	paf::string timeMod = FormatTimeModifier(TEL_SMS_TIME_MONTHS, -1);
	sql = telFormatString(
		"DELETE FROM SmsPduTbl WHERE  datetime( 'now', '%s' ) > LastUpdateTime AND MessageID IN (SELECT MessageID FROM SmsHistoryTbl WHERE Status = 6 AND datetime( 'now', '%s') > LastUpdateTime);",
		timeMod.c_str(), timeMod.c_str());
	err = m_connection->Execute(sql, 0, NULL, NULL, NULL, NULL);
	if (err != 0) {
		m_connection->Rollback();
		res.SetCode(err);
		return res;
	}

	sql = telFormatString(
		"DELETE FROM SmsMessageTbl WHERE  datetime( 'now', '%s' ) > LastUpdateTime AND MessageID IN (SELECT MessageID FROM SmsHistoryTbl WHERE Status = 6 AND datetime( 'now', '%s') > LastUpdateTime);",
		timeMod.c_str(), timeMod.c_str());
	err = m_connection->Execute(sql, 0, NULL, NULL, NULL, NULL);
	if (err != 0) {
		m_connection->Rollback();
		res.SetCode(err);
		return res;
	}

	sql = telFormatString(
		"DELETE FROM SmsHistoryTbl WHERE Status = 6 AND datetime( 'now', '%s') > LastUpdateTime;",
		timeMod.c_str());
	err = m_connection->Execute(sql, 0, NULL, NULL, NULL, NULL);
	if (err != 0) {
		m_connection->Rollback();
		res.SetCode(err);
		return res;
	}

	err = m_connection->Commit();
	if (err != 0) {
		m_connection->Rollback();
		res.SetCode(err);
		return res;
	}
	return res;
}

/* 0x813ED6E0 */
TelephonyResult TelSmsDbManager::GetUnreadMessageCount(int *outCount)
{
	TelephonyResult res;
	if (m_connection == NULL) {
		res.SetCode(kTelErrDbNotOpen);
		return res;
	}

	paf::string sql = telFormatString("SELECT COUNT(*) FROM SmsHistoryTbl WHERE Status = 7");
	dbutil::RefPtr<dbutil::Statement> stmt;
	if (m_connection->Prepare(sql, &stmt) == 0) {
		while (stmt->Step(1) == 0) {
			dbutil::Value val;
			stmt->GetValue(0, &val);
			*outCount = static_cast<int>(val.data.integer);
		}
	}
	stmt->Finalize();
	return res;
}

/* 0x813ED78C */
TelephonyResult TelSmsDbManager::NotifyMessageArrived(const TelSmsMessage &message)
{
	TelSmsDbMessageEvent ev(TEL_SMS_DB_EVENT_MESSAGE_RECEIVED, message);
	NotifyObservers(ev);
	return TelephonyResult(TEL_OK);
}

} /* namespace telephony */
