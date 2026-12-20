#pragma once

#include "RequestMessageReceiveBase.h"
#include "../Protocol/ProtocolBase.h"

class EmailAccount;
class EmailFolder;
class EmailMessage;
class EmailMessagePart;
class EmailMessageStatus;
class EmailSmtpInfo;
class SmtpProtocol;
class SqliteDatabase;
class StringBase;
template <typename T> class IbisPointerVector;

class RequestMessageSend : public RequestMessageReceiveBase, public SocketEventListener {
public:
	explicit RequestMessageSend(int sequenceId);
	virtual ~RequestMessageSend();
	virtual bool Execute(EventListener *listener);
	virtual bool CheckParameter(EventListener *listener);
	virtual void OnCancel();
	virtual void ClearParameter();
	virtual void OnSocketEvent(int state);

	int m_sequenceId;
	int m_accountId;

private:
	int QueueSentFolderMoveTask(SqliteDatabase *db, int accountId, EmailFolder *outboxFolder,
				    EmailFolder *sentFolder, EmailMessage *message);
	int InsertSentMessageStatus(EmailMessageStatus *status, EmailMessage *message);
	int RecalcFolderUnreadCounts(SqliteDatabase *db, int accountId, int srcFolderId,
				     int dstFolderId);
	int UpdateFolderUnreadCounts(SqliteDatabase *db, int accountId, int srcFolderId,
				     int dstFolderId, bool incrementDst);
	int MoveMessageFolder(SqliteDatabase *db, int accountId, int messageId, int srcFolderId,
			      int dstFolderId, bool setStatusFlag);
	int RemoveOutboxMessageStatus(int accountId, int folderId, int messageId);
	int GetFolderById(SqliteDatabase *db, int accountId, int folderId, EmailFolder *folder);
	int MoveMessageToSent(SqliteDatabase *db, EmailAccount *account, EmailSmtpInfo *smtpInfo,
			      EmailMessage *message);
	int RefreshMessageStatus(SqliteDatabase *db, int messageId);
	int UpdateMessageFlag(SqliteDatabase *db, int messageId, int flag);
	int GetForwardSourceMessage(SqliteDatabase *db, int messageId, EmailMessage *message);
	int UpdateForwardSourceFlag(SqliteDatabase *db, EmailAccount *account,
				    EmailMessage *message);
	int QueueReplyFlagTask(SqliteDatabase *db, int accountId, EmailFolder *folder,
			       EmailMessage *message);
	int GetReplySourceMessage(SqliteDatabase *db, int messageId, EmailMessage *message);
	int UpdateReplySourceFlag(SqliteDatabase *db, EmailAccount *account, EmailMessage *message);
	int UpdateMessageBoundarySizeStatus(SqliteDatabase *db, int messageId,
					    StringBase *boundary, int messageSize, int statusFlag);
	int UpdateMessageSentDate(SqliteDatabase *db, int messageId, StringBase *sentDate);
	int ConnectSmtp(EmailSmtpInfo *smtpInfo);
	bool AuthenticateSmtp(EventListener *listener, EmailSmtpInfo *smtpInfo);
	int GetMessageParts(SqliteDatabase *db, int accountId, int folderId, int messageId,
			    IbisPointerVector<EmailMessagePart> *parts);
	int ConnectPop3(EmailAccount *account);
	bool AuthenticatePop3(EventListener *listener, EmailAccount *account);
	int ConnectImap(EmailAccount *account);
	bool AuthenticateImap(EventListener *listener, EmailAccount *account);
	int GetOutboxMessages(SqliteDatabase *db, int accountId,
			      IbisPointerVector<EmailMessage> *messages);
	int SendMessages(EventListener *listener, SqliteDatabase *db, EmailAccount *account,
			 EmailSmtpInfo *smtpInfo);
	EmailSmtpInfo *GetSmtpDetail(SqliteDatabase *db, int smtpId, int *outError);

	ProtocolBase *m_receiveProtocol;
	SmtpProtocol *m_smtpProtocol;
	EventListener *m_listener;
};
