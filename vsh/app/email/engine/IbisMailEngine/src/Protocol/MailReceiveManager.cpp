#include "MailReceiveManager.h"
#include "IMAPMailDownloadManager.h"
#include "ImapProtocol.h"
#include "POPMailDownloadManager.h"
#include "Pop3Protocol.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/ByteArrayInputStream.h"
#include "../Utility/ByteArrayOutputStream.h"
#include "../Utility/EngineEnvironment.h"
#include "../Utility/Hashtable.h"
#include "../Utility/Integer.h"
#include "../Utility/List.h"
#include "../Utility/MessageDigest.h"
#include "MimeHeaderParser.h"
#include "../Utility/Mutex.h"
#include "../Utility/SqlQuery.h"
#include "../Utility/SqliteDatabase.h"
#include "../Utility/SqlitePreparedStatement.h"
#include "../Utility/SqliteResultSet.h"
#include "../Utility/StringBase.h"

MailReceiveManager::MailReceiveManager()
{
	m_serverMessage = NULL;
	m_accountId = -1;
	m_protocolType = -1;
	m_protocol = NULL;
}

int MailReceiveManager::Disconnect()
{
	IbisScopedLock lock(g_env.m_receiveProtocolMutex);
	if (m_protocol) {
		m_protocol->Quit();
		if (m_protocol) {
			delete m_protocol;
			m_protocol = NULL;
		}
		if (m_serverMessage)
			delete m_serverMessage;
		m_serverMessage = NULL;
		m_accountId = -1;
		m_protocolType = -1;
		m_protocol = NULL;
	}
	return 0;
}

MailReceiveManager::~MailReceiveManager()
{
	Disconnect();
}

StringBase *MailReceiveManager::GetServerMessage() const
{
	return m_serverMessage;
}

int MailReceiveManager::Connect(int accountId, const char *host, int protocolType, int port,
				const char *user, const char *password, const char *pathPrefix,
				int useSsl, int useStartTls, int authType,
				SocketEventListener *listener)
{
	switch (protocolType) {
	case 0:
		m_protocol = new ImapProtocol(host, port, user, password, pathPrefix);
		break;
	case 1:
		m_protocol = new Pop3Protocol(host, port, user, password);
		break;
	default:
		return 0x80106A03;
	}
	if (m_protocol == NULL)
		return 0x80106A04;

	if (useSsl == 1)
		m_protocol->m_securityType = 2;
	else
		m_protocol->m_securityType = useStartTls ? 1 : 0;

	switch (authType) {
	case 1:
		m_protocol->m_authType = 1;
		break;
	case 2:
		m_protocol->m_authType = 2;
		break;
	case 3:
		m_protocol->m_authType = 3;
		break;
	case 4:
		if (protocolType == 0)
			return 0x80106A03;
		m_protocol->m_authType = 4;
		break;
	case 5:
		m_protocol->m_authType = 5;
		break;
	case 6:
		if (protocolType == 0)
			return 0x80106A03;
		m_protocol->m_authType = 6;
		break;
	default:
		return 0x80106A03;
	}

	int ret = m_protocol->Connect(listener, 300000000, 30000000, 0, 0);
	if (ret != 0) {
		SaveServerMessage();
		return ret;
	}
	if (listener)
		listener->OnSocketEvent(3);
	int authResult = 0;
	ret = m_protocol->Authenticate(&authResult);
	if (ret != 0) {
		SaveServerMessage();
		m_protocol->Quit();
		m_protocol->Disconnect();
		m_accountId = -1;
		m_protocolType = -1;
		return ret;
	}
	m_accountId = accountId;
	m_protocolType = protocolType;
	return 0;
}

ReceiveClientBase *MailReceiveManager::CreateReceiveClient(int accountId, int callbackContext,
							   int *outError)
{
	ReceiveClientBase *client = NULL;
	{
		IbisScopedLock lock(g_env.m_receiveProtocolMutex);
		if (accountId != m_accountId) {
			*outError = static_cast<int>(0x80106A10u);
			return NULL;
		}
		if (m_protocolType == 0) {
			client = new IMAPMailDownloadManager(this);
		} else if (m_protocolType == 1) {
			client = new POPMailDownloadManager(this);
		} else if (m_protocolType == -1) {
			*outError = static_cast<int>(0x80106A03u);
			return NULL;
		}
	}
	if (client) {
		*outError = 0;
		client->SetCallbackContext(callbackContext);
	} else {
		*outError = static_cast<int>(0x80106A04u);
	}
	return client;
}

ImapStatusResult *MailReceiveManager::GetImapFolderStatus(int accountId, const char *mailbox,
							  const char *items, int *outError)
{
	IbisScopedLock lock(g_env.m_receiveProtocolMutex);
	if (m_protocol == NULL) {
		*outError = static_cast<int>(0x80106A03u);
		return NULL;
	}
	if (accountId != m_accountId) {
		*outError = static_cast<int>(0x80106A10u);
		return NULL;
	}
	if (m_protocolType != 0) {
		*outError = static_cast<int>(0x80106A03u);
		return NULL;
	}
	ImapStatusResult *result =
		static_cast<ImapProtocol *>(m_protocol)->Status(mailbox, items, outError, false);
	SaveServerMessage();
	return result;
}

ImapSelectResult *MailReceiveManager::SelectImapFolder(int accountId, const char *mailbox,
						       int *outError)
{
	if (m_protocol == NULL) {
		*outError = static_cast<int>(0x80106A03u);
		return NULL;
	}
	IbisScopedLock lock(g_env.m_receiveProtocolMutex);
	if (accountId != m_accountId) {
		*outError = static_cast<int>(0x80106A10u);
		return NULL;
	}
	if (m_protocolType != 0) {
		*outError = static_cast<int>(0x80106A03u);
		return NULL;
	}
	return static_cast<ImapProtocol *>(m_protocol)->Select(mailbox, outError, false);
}

ImapFetchInputStream *MailReceiveManager::Fetch(int accountId, const char *mailbox,
						const char *seqSet, const char *items,
						int *outError)
{
	if (m_protocol == NULL) {
		*outError = static_cast<int>(0x80106A03u);
		return NULL;
	}
	if (accountId != m_accountId) {
		*outError = static_cast<int>(0x80106A10u);
		return NULL;
	}
	if (m_protocolType != 0) {
		*outError = static_cast<int>(0x80106A03u);
		return NULL;
	}
	return static_cast<ImapProtocol *>(m_protocol)->Fetch(mailbox, seqSet, items, outError);
}

ImapFetchInputStream *MailReceiveManager::UidFetch(int accountId, const char *mailbox,
						   const char *uidSet, const char *items,
						   int *outError)
{
	if (m_protocol == NULL) {
		*outError = static_cast<int>(0x80106A03u);
		return NULL;
	}
	if (accountId != m_accountId) {
		*outError = static_cast<int>(0x80106A10u);
		return NULL;
	}
	if (m_protocolType != 0) {
		*outError = static_cast<int>(0x80106A03u);
		return NULL;
	}
	return static_cast<ImapProtocol *>(m_protocol)->UidFetch(mailbox, uidSet, items, outError);
}

ImapUidList *MailReceiveManager::UidSearch(int accountId, const char *mailbox,
					   const char *criteria, int *outError)
{
	if (m_protocol == NULL) {
		*outError = static_cast<int>(0x80106A03u);
		return NULL;
	}
	IbisScopedLock lock(g_env.m_receiveProtocolMutex);
	if (accountId != m_accountId) {
		*outError = static_cast<int>(0x80106A10u);
		return NULL;
	}
	if (m_protocolType != 0) {
		*outError = static_cast<int>(0x80106A03u);
		return NULL;
	}
	return static_cast<ImapProtocol *>(m_protocol)->UidSearch(mailbox, criteria, outError, false);
}

int MailReceiveManager::GetPop3MessageCount(int accountId, int unused, int *outCount)
{
	(void)unused;
	if (m_protocol == NULL)
		return static_cast<int>(0x80106A03u);
	IbisScopedLock lock(g_env.m_receiveProtocolMutex);
	if (accountId != m_accountId)
		return static_cast<int>(0x80106A10u);
	if (m_protocolType != 1)
		return static_cast<int>(0x80106A03u);

	Pop3Stat stat;
	int ret = static_cast<Pop3Protocol *>(m_protocol)->Stat(&stat, false);
	if (ret != 0) {
		if (m_serverMessage != NULL) {
			delete m_serverMessage;
			m_serverMessage = NULL;
		}
		const char *msg = NULL;
		if (m_protocol->GetServerMessage() != NULL)
			msg = m_protocol->GetServerMessage()->GetString();
		m_serverMessage = new StringBase(msg, -1);
		return ret;
	}
	*outCount = stat.messageCount;
	return 0;
}

int MailReceiveManager::Pop3Uidl(int accountId, int msgNum, Pop3UidlInputStream **outStream)
{
	if (m_protocol == NULL)
		return static_cast<int>(0x80106A03u);
	if (accountId != m_accountId)
		return static_cast<int>(0x80106A10u);
	if (m_protocolType == 1)
		return static_cast<Pop3Protocol *>(m_protocol)->Uidl(msgNum, outStream);
	return static_cast<int>(0x80106A03u);
}

int MailReceiveManager::Pop3UidlList(int accountId, IbisPointerVector<Pop3UidlEntry> *outList)
{
	if (m_protocol == NULL || outList == NULL)
		return static_cast<int>(0x80106A03u);
	IbisScopedLock lock(g_env.m_receiveProtocolMutex);
	if (accountId != m_accountId)
		return static_cast<int>(0x80106A10u);
	if (m_protocolType != 1)
		return static_cast<int>(0x80106A03u);

	Pop3UidlInputStream *rawStream = NULL;
	int ret = static_cast<Pop3Protocol *>(m_protocol)->Uidl(&rawStream);
	if (ret != 0)
		return ret;

	IbisAutoPtr<Pop3UidlInputStream> stream(rawStream);
	for (;;) {
		int msgNum = 0;
		StringBase *uid = NULL;
		ret = stream->ReadUidl(&msgNum, &uid);
		if (ret != 0) {
			if (ret == 1) {
				stream->Close();
				return 0;
			}
			return ret;
		}
		Pop3UidlEntry *entry = new Pop3UidlEntry();
		entry->msgNum = msgNum;
		entry->uid = uid;
		outList->Add(entry);
	}
}

int MailReceiveManager::Pop3Retr(int accountId, int msgNum, ProtocolInputStream **outStream)
{
	if (m_protocol == NULL)
		return static_cast<int>(0x80106A03u);
	if (accountId != m_accountId)
		return static_cast<int>(0x80106A10u);
	if (m_protocolType == 1)
		return static_cast<Pop3Protocol *>(m_protocol)->Retr(msgNum, outStream);
	return static_cast<int>(0x80106A03u);
}

ImapListInputStream *MailReceiveManager::ImapList(int accountId, const char *reference, int *outError)
{
	if (m_protocol == NULL) {
		*outError = static_cast<int>(0x80106A03u);
		return NULL;
	}
	if (accountId != m_accountId) {
		*outError = static_cast<int>(0x80106A10u);
		return NULL;
	}
	if (m_protocolType != 0) {
		*outError = static_cast<int>(0x80106A03u);
		return NULL;
	}
	return static_cast<ImapProtocol *>(m_protocol)->List(reference, outError);
}

void MailReceiveManager::GetImapFolderStatusList(int accountId, IbisPointerVector<EmailFolder> *folders,
						 const char *items, int *outError)
{
	if (m_protocol == NULL) {
		*outError = static_cast<int>(0x80106A03u);
		return;
	}
	IbisScopedLock lock(g_env.m_receiveProtocolMutex);
	if (accountId != m_accountId) {
		*outError = static_cast<int>(0x80106A10u);
		return;
	}
	if (m_protocolType != 0) {
		*outError = static_cast<int>(0x80106A03u);
		return;
	}
	static_cast<ImapProtocol *>(m_protocol)->Status(folders, items, outError, false);
}

int MailReceiveManager::Pop3UidlSingle(int accountId, int msgNum,
				       IbisPointerVector<Pop3UidlEntry> *outList)
{
	if (m_protocol == NULL || outList == NULL)
		return static_cast<int>(0x80106A03u);
	IbisScopedLock lock(g_env.m_receiveProtocolMutex);
	if (accountId != m_accountId)
		return static_cast<int>(0x80106A10u);
	if (m_protocolType != 1)
		return static_cast<int>(0x80106A03u);

	Pop3UidlInputStream *rawStream = NULL;
	int ret = static_cast<Pop3Protocol *>(m_protocol)->Uidl(msgNum, &rawStream);
	if (ret != 0)
		return ret;

	IbisAutoPtr<Pop3UidlInputStream> stream(rawStream);
	int parsedMsgNum = 0;
	StringBase *uid = NULL;
	ret = stream->ReadUidl(&parsedMsgNum, &uid);
	if (ret != 0)
		return ret;
	stream->Close();
	Pop3UidlEntry *entry = new Pop3UidlEntry();
	entry->msgNum = parsedMsgNum;
	entry->uid = uid;
	outList->Add(entry);
	return ret;
}

int MailReceiveManager::Pop3Dele(int accountId, int msgNum)
{
	if (m_protocol == NULL)
		return static_cast<int>(0x80106A03u);
	IbisScopedLock lock(g_env.m_receiveProtocolMutex);
	if (accountId != m_accountId)
		return static_cast<int>(0x80106A10u);
	if (m_protocolType != 1)
		return static_cast<int>(0x80106A03u);

	int ret = static_cast<Pop3Protocol *>(m_protocol)->Dele(msgNum, false);
	if (ret != 0)
		return ret;
	return 0;
}

int MailReceiveManager::IsReceivedUid(int accountId, SqliteDatabase *db, StringBase *messageUid)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), g_sqlSelectReceivedUid);
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", accountId);
	stmt->BindText(":MessageUID", messageUid->GetString());
	ret = 0;
	IbisAutoPtr<SqliteResultSet> rs;
	ret = stmt->ExecuteQuery(rs.GetAddress());
	if (ret != 0) {
		stmt->Close();
		db->Unlock();
		return ret;
	}
	if (rs.Get() == NULL) {
		stmt->Close();
		db->Unlock();
		return static_cast<int>(0x80106A04u);
	}
	if (rs->Next(&ret))
		ret = 1;
	stmt->Close();
	db->Unlock();
	return ret;
}

int MailReceiveManager::Pop3GetMessageUid(int accountId, SqliteDatabase *db, int msgNum,
					  StringBase **outUid)
{
	if (m_protocol == NULL || outUid == NULL)
		return static_cast<int>(0x80106A03u);

	int ret = 0;
	IbisAutoPtr<ByteArrayOutputStream> baos;
	{
		IbisScopedLock lock(g_env.m_receiveProtocolMutex);
		if (accountId != m_accountId)
			ret = static_cast<int>(0x80106A10u);
		if (ret < 0)
			return ret;
		if (m_protocolType != 1)
			return static_cast<int>(0x80106A03u);
		baos.Reset(new ByteArrayOutputStream());
		ret = static_cast<Pop3Protocol *>(m_protocol)->Top(msgNum, 0, baos.Get(), false);
		if (ret < 0)
			return ret;
	}

	IbisAutoPtr<ByteArrayInputStream> bais(
		new ByteArrayInputStream(baos->GetBuffer(), 0, baos->GetLength(), false));
	IbisAutoPtr<MimeHeaderParser> parser(new MimeHeaderParser(bais.Get()));
	IbisAutoPtr<IbisHashtable<StringBase, StringBase> > headers(parser->ParseHeaders(&ret));
	if (ret < 0)
		return ret;

	StringBase *msgId = NULL;
	{
		IbisAutoPtr<StringBase> key(new StringBase("MESSAGE-ID", -1));
		msgId = headers->Get(key.Get());
	}
	StringBase *uid = NULL;
	if (msgId != NULL) {
		IbisAutoPtr<StringBase> key(new StringBase("MESSAGE-ID", -1));
		uid = new StringBase(headers->Get(key.Get()));
		if (uid == NULL)
			return static_cast<int>(0x80106A04u);
	} else {
		IbisAutoPtr<IbisMessageDigest> md5(IbisMessageDigest::GetInstance("MD5"));
		if (md5.Get() == NULL)
			return static_cast<int>(0x80106A04u);
		md5->Update(baos->GetBuffer(), 0, baos->GetLength());
		int digestLen = md5->GetDigestLength();
		char digestBuf[digestLen];
		ret = md5->Digest(digestBuf, 0, digestLen);
		if (ret < 0)
			return ret;
		uid = new StringBase(digestBuf, digestLen);
		if (uid == NULL)
			return static_cast<int>(0x80106A04u);
		ret = IsReceivedUid(accountId, db, uid);
		if (ret != 0) {
			delete uid;
			return ret;
		}
	}
	*outUid = uid;
	return ret;
}

bool MailReceiveManager::CloseImapMailbox(int accountId, int *outError)
{
	if (m_protocol == NULL) {
		*outError = static_cast<int>(0x80106A03u);
		return false;
	}
	IbisScopedLock lock(g_env.m_receiveProtocolMutex);
	if (accountId != m_accountId)
		return true;
	ImapProtocol *imap = static_cast<ImapProtocol *>(m_protocol);
	if (imap->m_selectedMailbox == NULL || imap->m_selectedMailbox->GetString() == NULL)
		return true;
	if (m_protocolType != 0) {
		*outError = static_cast<int>(0x80106A03u);
		return false;
	}
	return imap->CloseMailbox(outError, false);
}

int MailReceiveManager::ImapUidStore(int accountId, const char *mailbox, const char *uidSet,
				     int flagOp, int *outError)
{
	if (m_protocol == NULL)
		return static_cast<int>(0x80106A03u);
	IbisScopedLock lock(g_env.m_receiveProtocolMutex);
	if (accountId != m_accountId)
		return static_cast<int>(0x80106A10u);
	if (m_protocolType != 0) {
		*outError = static_cast<int>(0x80106A03u);
		return static_cast<int>(0x80106A03u);
	}
	return static_cast<ImapProtocol *>(m_protocol)->UidStore(mailbox, uidSet, flagOp, outError, false);
}

int MailReceiveManager::ImapAppend(int accountId, const char *mailbox, const char *flags,
				   const char *headers, IbisPointerVector<IbisObject> *parts,
				   StringBase *boundary, StringBase *outAppendUid)
{
	if (m_protocol == NULL)
		return static_cast<int>(0x80106A03u);
	IbisScopedLock lock(g_env.m_receiveProtocolMutex);
	if (accountId != m_accountId)
		return static_cast<int>(0x80106A10u);
	if (m_protocolType != 0)
		return static_cast<int>(0x80106A03u);
	return static_cast<ImapProtocol *>(m_protocol)->Append(mailbox, flags, headers, parts, boundary,
							       outAppendUid, true);
}

int MailReceiveManager::ImapUidCopy(int accountId, const char *mailbox, const char *uidSet,
				    const char *destMailbox,
				    IbisHashtable<IbisInteger, IbisInteger> **outUidMap)
{
	if (m_protocol == NULL)
		return static_cast<int>(0x80106A03u);
	IbisScopedLock lock(g_env.m_receiveProtocolMutex);
	if (accountId != m_accountId)
		return static_cast<int>(0x80106A10u);
	if (m_protocolType != 0)
		return static_cast<int>(0x80106A03u);
	return static_cast<ImapProtocol *>(m_protocol)->UidCopy(mailbox, uidSet, destMailbox, outUidMap, false);
}
