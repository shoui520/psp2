/*
 * tel_sms_receiver.cpp: SMS PDU reception, concatenated-message reassembly,
 * and DB storage for telephony_plugin
 * (3.650.011-CEX: 0x812533B4..0x81254877, vtable 0x815367B0).
 */
#include <stddef.h>
#include <scetypes.h>
#include <common/string_util.h>
#include "../tel_internal.h"

namespace telephony {

enum TelSmsReceiveErrorCode {
	TEL_SMS_ERR_DUPLICATE = -2146422267 /* 0x80103205 */
};

/* 0x812533B4 */
TelSmsReceiver::TelSmsReceiver(TelBbmcAdapterInterface *bbmcAdapter,
			       TelSmsDbManager *dbManager,
			       TelSmsPduParser *pduParser)
	: TelObservable("SceTelSmsReceiverIf"),
	  m_bbmcAdapter(bbmcAdapter),
	  m_dbManager(dbManager),
	  m_pduParser(pduParser),
	  m_maxStoredMessages(0)
{
}

/* 0x8125341C */
TelephonyResult TelSmsReceiver::Initialize()
{
	m_maxStoredMessages = 100;
	return TelephonyResult(TEL_OK);
}

/* 0x8125342A */
TelephonyResult TelSmsReceiver::ReassembleConcatenatedMessage(
	const TelSmsMessageId &messageId,
	const TelSmsAddress &sender,
	int *referenceNumber,
	unsigned int *totalSegments,
	int *receivedCount,
	bool *outCompleted,
	bool *outRetryNeeded)
{
	(void)receivedCount;
	TelephonyResult res(TEL_OK);
	*outCompleted = false;
	*outRetryNeeded = false;

	paf::wstring combinedBody;
	for (unsigned int seq = 1; seq <= *totalSegments; ++seq) {
		TelSmsProtocolDataUnit pdu;
		TelSmsMessage partMsg;

		res = m_dbManager->GetPdu(messageId, sender, *referenceNumber,
					  (int)seq, (int)*totalSegments, &pdu);
		if (res.GetCode() != TEL_OK)
			continue;

		res = m_pduParser->Parse(pdu, &partMsg);
		if (res.GetCode() != TEL_OK) {
			*outCompleted = false;
			*outRetryNeeded = false;
			return res;
		}

		combinedBody.append(partMsg.GetBody().c_str(), partMsg.GetBody().size());
	}

	paf::common::String bodyConv(combinedBody);
	paf::string utf8Body = bodyConv.GetString();
	res = m_dbManager->UpdateMessageBody(messageId, utf8Body.c_str(), utf8Body.size());
	if (res.GetCode() != TEL_OK) {
		*outCompleted = false;
		*outRetryNeeded = true;
		return res;
	}

	int status = 7;
	res = m_dbManager->UpdateMessageStatus(messageId, &status);
	if (res.GetCode() == TEL_SMS_ERR_DUPLICATE) {
		*outCompleted = false;
		*outRetryNeeded = false;
	} else if (res.GetCode() == TEL_OK) {
		*outCompleted = true;
		*outRetryNeeded = false;
	} else {
		*outCompleted = false;
		*outRetryNeeded = true;
	}
	return res;
}

/* 0x812536F6 */
TelephonyResult TelSmsReceiver::CheckPendingConcatenatedMessages(
	bool *outCompleted,
	bool *outRetryNeeded)
{
	TelephonyResult res(TEL_OK);
	int status = 6;
	paf::vector<TelSmsMessageId> pendingIds;

	res = m_dbManager->FindMessageIdsByStatus(&status, &pendingIds);
	if (res.GetCode() != TEL_OK)
		return res;

	for (paf::vector<TelSmsMessageId>::iterator it = pendingIds.begin();
	     it != pendingIds.end(); ++it) {
		TelSmsAddress sender;
		int refNum = 0;
		int totalNum = 0;
		int receivedCount = 0;

		res = m_dbManager->GetConcatenatedPduStatus(*it, &sender, &refNum,
							    &totalNum, &receivedCount);
		if (res.GetCode() != TEL_OK) {
			res = TelephonyResult(TEL_OK);
			continue;
		}

		unsigned int totalSegs = (unsigned int)totalNum;
		if (receivedCount == totalNum) {
			ReassembleConcatenatedMessage(*it, sender, &refNum,
						      &totalSegs, &receivedCount,
						      outCompleted, outRetryNeeded);
			if (*outCompleted) {
				m_dbManager->PruneOldMessages(m_maxStoredMessages);
				break;
			}
		}
	}

	return res;
}

/* 0x812538D2 */
TelephonyResult TelSmsReceiver::ReceiveNextSms(bool *outQueueEmpty,
					       bool *outMessageCompleted,
					       bool *outRetryNeeded)
{
	TelephonyResult res(TEL_OK);
	TelSmsProtocolDataUnit pdu;
	TelSmsMessage msg;
	SceUInt32 memoryIndex = 0;

	*outQueueEmpty = false;
	*outMessageCompleted = false;
	*outRetryNeeded = false;

	res = CheckPendingConcatenatedMessages(outMessageCompleted, outRetryNeeded);
	if (*outMessageCompleted)
		return res;

	res = m_bbmcAdapter->ReadSms(&pdu, &memoryIndex);
	if (res.GetCode() == TEL_ERR_ATTR_NOT_SUPPORTED + 1) {
		*outQueueEmpty = true;
		*outMessageCompleted = false;
		*outRetryNeeded = false;
		return TelephonyResult(TEL_OK);
	}
	if (res.GetCode() != TEL_OK) {
		*outQueueEmpty = true;
		*outMessageCompleted = false;
		*outRetryNeeded = false;
		return res;
	}

	res = m_pduParser->Parse(pdu, &msg);
	if (res.GetCode() != TEL_OK) {
		*outQueueEmpty = false;
		*outMessageCompleted = false;
		*outRetryNeeded = false;
		return res;
	}

	if (msg.GetFirstPeer().GetAddress().IsEmpty()) {
		m_dbManager->NotifyMessageArrived(msg);
		*outQueueEmpty = false;
		*outMessageCompleted = false;
		*outRetryNeeded = false;
		return res;
	}

	bool needDelete = true;
	{
		TelSmsMessageBuilder builder(&msg);
		builder.SetDirectionOutgoing(false);
	}

	TelSmsPeerInfo peerCopy = msg.GetFirstPeer();
	TelSmsAddress senderAddr = peerCopy.GetAddress();
	int receivedCount = 0;
	int refNum = 0;
	int seqNum = 1;
	int totalNum = 1;
	bool skipInsert = false;

	if (msg.IsConcatenated()) {
		refNum = msg.GetReferenceNumber();
		int status6 = 6;
		res = m_dbManager->CountReceivedPdus(TEL_SMS_TIME_MINUTES, -10,
						     senderAddr, refNum,
						     &status6, &receivedCount);
		if (res.GetCode() != TEL_OK) {
			receivedCount = 0;
		} else if (receivedCount > 0) {
			res = m_dbManager->FindConcatenatedMessage(TEL_SMS_TIME_MINUTES, -10,
								   senderAddr, refNum,
								   &status6, &msg);
			if (res.GetCode() == TEL_ERR_ATTR_NOT_SUPPORTED + 1) {
				needDelete = false;
			} else if (res.GetCode() != TEL_OK) {
				*outQueueEmpty = false;
				*outMessageCompleted = false;
				*outRetryNeeded = true;
				return res;
			} else {
				skipInsert = true;
			}
		}
	}

	if (!skipInsert) {
		TelSmsPeerInfo insertPeer = msg.GetFirstPeer();
		int status6 = 6;
		insertPeer.SetStatus(status6);
		msg.SetSinglePeer(insertPeer);
		res = m_dbManager->InsertMessage(&msg);
		if (res.GetCode() == TEL_SMS_ERR_DUPLICATE) {
			*outQueueEmpty = false;
			*outMessageCompleted = false;
			*outRetryNeeded = false;
			return res;
		}
		if (res.GetCode() != TEL_OK) {
			*outQueueEmpty = false;
			*outMessageCompleted = false;
			*outRetryNeeded = true;
			return res;
		}
	}

	TelSmsMessageId msgId = msg.GetMessageId();
	SceInt64 rowId = 0;
	res = m_dbManager->InsertPdu(msgId, senderAddr, refNum, seqNum, totalNum, pdu, &rowId);
	if (res.GetCode() != TEL_OK) {
		*outQueueEmpty = false;
		*outMessageCompleted = false;
		*outRetryNeeded = true;
		return res;
	}

	if (!msg.IsConcatenated()) {
		paf::wstring body;
		TelSmsProtocolDataUnit storedPdu;
		TelSmsMessage decoded;

		res = m_dbManager->GetPdu(msgId, senderAddr, 0, 0, 1, &storedPdu);
		if (res.GetCode() != TEL_OK) {
			m_dbManager->DeletePdusByMessageId((const SceUInt64 *)&rowId);
			*outRetryNeeded = true;
			return res;
		}

		res = m_pduParser->Parse(storedPdu, &decoded);
		if (res.GetCode() != TEL_OK) {
			*outRetryNeeded = false;
			if (needDelete)
				m_bbmcAdapter->DeleteSms(&memoryIndex);
			return res;
		}

		body.append(decoded.GetBody().c_str(), decoded.GetBody().size());
		paf::common::String bodyConv(body);
		paf::string utf8Body = bodyConv.GetString();
		res = m_dbManager->UpdateMessageBody(msgId, utf8Body.c_str(), utf8Body.size());
		if (res.GetCode() != TEL_OK) {
			m_dbManager->DeletePdusByMessageId((const SceUInt64 *)&rowId);
			*outRetryNeeded = true;
			return res;
		}

		int status7 = 7;
		res = m_dbManager->UpdateMessageStatus(msgId, &status7);
		if (res.GetCode() == TEL_SMS_ERR_DUPLICATE) {
			m_dbManager->DeletePdusByMessageId((const SceUInt64 *)&rowId);
			*outRetryNeeded = false;
			return res;
		}
		if (res.GetCode() != TEL_OK) {
			m_dbManager->DeletePdusByMessageId((const SceUInt64 *)&rowId);
			*outRetryNeeded = true;
			return res;
		}

		m_dbManager->PruneOldMessages(m_maxStoredMessages);
		*outMessageCompleted = true;
	} else {
		int status6 = 6;
		res = m_dbManager->CountReceivedPdus(TEL_SMS_TIME_MINUTES, -10,
						     senderAddr, refNum,
						     &status6, &receivedCount);
		if (res.GetCode() != TEL_OK) {
			*outRetryNeeded = true;
			return res;
		}
		if (receivedCount == totalNum) {
			unsigned int totalSegs = (unsigned int)totalNum;
			ReassembleConcatenatedMessage(msgId, senderAddr, &refNum,
						      &totalSegs, &receivedCount,
						      outMessageCompleted, outRetryNeeded);
			if (*outMessageCompleted)
				m_dbManager->PruneOldMessages(m_maxStoredMessages);
		}
	}

	if (needDelete)
		m_bbmcAdapter->DeleteSms(&memoryIndex);

	return res;
}

} /* namespace telephony */
