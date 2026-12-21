/*
 * tel_sms_sender.cpp: SMS PDU encoding and BBMC transmission sender
 * (3.650.011-CEX: 0x81254878..0x81254ABF, vtable 0x815367EC).
 */
#include <stddef.h>
#include <scetypes.h>
#include "../tel_internal.h"

namespace telephony {

/* 0x81254878 */
TelSmsSender::TelSmsSender(TelBbmcAdapterInterface *bbmcAdapter,
			   TelSmsDbManager *dbManager,
			   TelSmsPduGenerator *pduGenerator)
	: TelObservable("SceTelSmsSenderIf"),
	  m_bbmcAdapter(bbmcAdapter),
	  m_dbManager(dbManager),
	  m_pduGenerator(pduGenerator)
{
}

/* 0x812548E0 */
TelephonyResult TelSmsSender::SendMessage(const TelSmsMessageId &messageId)
{
	TelephonyResult res(TEL_OK);
	TelSmsMessage message;
	TelSmsProtocolDataUnit pdu;

	res = m_dbManager->GetMessageById(messageId, &message);
	if (res.GetCode() != TEL_OK)
		return res;

	int status = 2;
	paf::vector<TelSmsPeerInfo> peers = message.GetPeers();
	for (paf::vector<TelSmsPeerInfo>::iterator it = peers.begin(); it != peers.end(); ++it) {
		if (it->GetStatus() == 5 || it->GetStatus() == 3) {
			message.SetSinglePeer(*it);
			res = m_pduGenerator->Generate(message, &pdu);
			if (res.GetCode() != TEL_OK) {
				status = 5;
			} else {
				res = m_bbmcAdapter->SendSms(pdu);
				status = (res.GetCode() == TEL_OK) ? 2 : 5;
			}
			m_dbManager->UpdateMessageStatusForPeer(
				message.GetMessageId(),
				message.GetFirstPeer().GetAddress().GetNumber(),
				&status);
		}
	}

	return res;
}

} /* namespace telephony */
