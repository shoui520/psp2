/*
 * tel_logic_factory.cpp: Telephony logic object graph factory and lifecycle
 * manager (3.650.011-CEX: 0x812506FC..0x81251197).
 */
#include "tel_internal.h"
#include "bbmc/tel_bbmc_adapter.h"
#include "general/tel_general_internal.h"
#include "dbmanager/tel_sms_dbmanager.h"
#include "sms_pdu_transcoder/tel_sms_pdu_transcoder.h"

namespace telephony {

struct TelFactoryModeEntry {
	int mode;
	int adapterKind;
	int dbMode;
	int parserMode;
	int generatorMode;
	char label[32];
};

static const TelFactoryModeEntry kFactoryModes[3] = {
	{ 0, 2, 0, 1, 1, "mini telephony" },
	{ 2, 2, 0, 1, 1, "local loopback" },
	{ 1, 0, 1, 0, 0, "using BBMC Driver" }
};

/* 0x812506FC */
TelLogicFactory::TelLogicFactory()
	: m_bbmcAdapter(NULL),
	  m_dbManager(NULL),
	  m_smsMediator(NULL),
	  m_pduParser(NULL),
	  m_pduGenerator(NULL),
	  m_smsSender(NULL),
	  m_smsReceiver(NULL),
	  m_generalMediator(NULL),
	  m_netCtl(NULL),
	  m_generalGui(NULL),
	  m_generalMediatorMini(NULL),
	  m_smsMediatorMini(NULL),
	  m_smsGui(NULL)
{
}

/* 0x81250720 / 0x8125072E */
TelLogicFactory::~TelLogicFactory()
{
}

/* 0x81250744 */
TelephonyResult TelLogicFactory::StartAll()
{
	TelephonyResult res;

	res = m_bbmcAdapter->Initialize();
	res = m_generalMediator->Initialize();
	res = m_generalGui->Attach();
	res = m_dbManager->Open();
	res = m_pduParser->Initialize(0);
	res = m_pduGenerator->Initialize(0);
	res = m_smsReceiver->Initialize();
	res = m_smsSender->Initialize();
	res = m_smsMediator->Initialize();
	res = m_smsGui->Attach();
	res = m_generalMediator->StartLogic();

	return res;
}

/* 0x81250F42 */
TelephonyResult TelLogicFactory::StopAll()
{
	TelephonyResult res;

	res = m_bbmcAdapter->Terminate();
	res = m_smsGui->Detach();
	res = m_smsMediator->Terminate();
	res = m_smsSender->Terminate();
	res = m_smsReceiver->Terminate();
	res = m_dbManager->Close();
	res = m_generalGui->Detach();
	res = m_generalMediator->Terminate();

	return res;
}

/* 0x81250884 */
TelephonyResult TelLogicFactory::CreateMini(int mode,
					    TelSmsLogicObserverInterface **outSmsObserver,
					    TelSmsLogicApiInterface **outSmsApi,
					    TelephonyModem **outGeneralModem,
					    TelephonyService **outGeneralService)
{
	(void)mode;
	TelephonyResult res;

	m_generalMediatorMini = new (telGetAllocator()) TelGeneralLogicMediatorMini();
	*outGeneralModem = reinterpret_cast<TelephonyModem *>(
		static_cast<TelGeneralLogicModemInterface *>(m_generalMediatorMini));
	*outGeneralService = m_generalMediatorMini != NULL
		? reinterpret_cast<TelephonyService *>(
			static_cast<TelGeneralLogicServiceInterface *>(m_generalMediatorMini))
		: NULL;

	m_smsMediatorMini = new (telGetAllocator()) TelSmsLogicMediatorMini();
	*outSmsObserver = m_smsMediatorMini != NULL
		? static_cast<TelSmsLogicObserverInterface *>(m_smsMediatorMini)
		: NULL;
	*outSmsApi = m_smsMediatorMini != NULL
		? static_cast<TelSmsLogicApiInterface *>(m_smsMediatorMini)
		: NULL;

	res = m_generalMediatorMini->Initialize();
	res = m_smsMediatorMini->Initialize();
	return res;
}

/* 0x8125096C */
TelephonyResult TelLogicFactory::CreateAndStart(int mode,
						TelSmsLogicObserverInterface **outSmsObserver,
						TelSmsLogicApiInterface **outSmsApi,
						TelephonyModem **outGeneralModem,
						TelephonyService **outGeneralService,
						int useLegacyDbPath)
{
	TelephonyResult res;
	const TelFactoryModeEntry *entry = NULL;

	for (int i = 0; i < 3; ++i) {
		if (kFactoryModes[i].mode == mode) {
			entry = &kFactoryModes[i];
			break;
		}
	}

	if (entry == NULL || entry->mode == 0)
		return CreateMini(mode, outSmsObserver, outSmsApi,
				  outGeneralModem, outGeneralService);

	res = TelBbmcAdapterFactory::Create(entry->adapterKind, &m_bbmcAdapter);

	TelAttributeManager *attrMgr = TelAttributeManager::GetInstance();
	TelAttributeValue attr;
	attr.attributeId = 0x20010;
	res = attrMgr->GetAttribute(&attr);
	if (res.GetCode() == 0) {
		if (attr.intValue != 0)
			res = m_bbmcAdapter->StartUsbExtIf();
		else
			res = m_bbmcAdapter->StopUsbExtIf();
	}

	attr.attributeId = 0x20011;
	attr.valueType = TEL_ATTR_VAL_NONE;
	attr.boolValue = false;
	attr.intValue = 0;
	attr.floatValue = 0.0f;
	attr.stringValue = "";
	res = attrMgr->GetAttribute(&attr);
	if (res.GetCode() == 0)
		res = m_bbmcAdapter->SetShellDebugMedia(attr.intValue);

	attr.attributeId = 0x20012;
	attr.valueType = TEL_ATTR_VAL_NONE;
	attr.boolValue = false;
	attr.intValue = 0;
	attr.floatValue = 0.0f;
	attr.stringValue = "";
	res = attrMgr->GetAttribute(&attr);
	if (res.GetCode() == 0)
		res = m_bbmcAdapter->SetModemDebugMedia(attr.intValue);

	attr.attributeId = 0x20013;
	attr.valueType = TEL_ATTR_VAL_NONE;
	attr.boolValue = false;
	attr.intValue = 0;
	attr.floatValue = 0.0f;
	attr.stringValue = "";
	res = attrMgr->GetAttribute(&attr);
	if (res.GetCode() == 0)
		res = m_bbmcAdapter->SetDriverDebugMedia(attr.intValue);

	res = TelGeneralLogicNetCtlFactory::Create(m_bbmcAdapter, &m_netCtl);

	TelGeneralLogicMediator *genMed = new (telGetAllocator())
		TelGeneralLogicMediator(m_bbmcAdapter, m_netCtl);
	m_generalMediator = genMed;
	*outGeneralModem = genMed != NULL
		? reinterpret_cast<TelephonyModem *>(
			static_cast<TelGeneralLogicModemInterface *>(genMed))
		: NULL;
	*outGeneralService = genMed != NULL
		? reinterpret_cast<TelephonyService *>(
			static_cast<TelGeneralLogicServiceInterface *>(genMed))
		: NULL;

	m_generalGui = new (telGetAllocator()) TelGeneralLogicGui(genMed);

	paf::string dbPath = useLegacyDbPath != 0
		? "ur0:vsh/shell/telephony/telephony_sms.db"
		: "ur0:shell/telephony/telephony_sms.db";

	res = TelSmsDbManagerFactory::Create(entry->dbMode, &m_dbManager, dbPath);
	res = TelSmsPduParserFactory::Create(entry->parserMode, &m_pduParser);
	res = TelSmsPduGeneratorFactory::Create(entry->generatorMode, &m_pduGenerator);

	m_smsReceiver = new (telGetAllocator())
		TelSmsReceiver(m_bbmcAdapter, m_dbManager, m_pduParser);
	m_smsSender = new (telGetAllocator())
		TelSmsSender(m_bbmcAdapter, m_dbManager, m_pduGenerator);
	m_smsMediator = new (telGetAllocator())
		TelSmsLogicMediator(m_smsSender, m_smsReceiver, m_bbmcAdapter, m_dbManager);
	m_smsGui = new (telGetAllocator())
		TelSmsLogicGui(m_smsMediator, m_dbManager);

	res = StartAll();

	*outSmsObserver = m_smsMediator != NULL
		? static_cast<TelSmsLogicObserverInterface *>(m_smsMediator)
		: NULL;
	*outSmsApi = m_smsMediator != NULL
		? static_cast<TelSmsLogicApiInterface *>(m_smsMediator)
		: NULL;

	return res;
}

/* 0x8125106E */
TelephonyResult TelLogicFactory::StopAndDestroy()
{
	TelephonyResult res;

	if (m_generalMediatorMini != NULL)
		return res;

	res = StopAll();

	if (m_smsSender != NULL) {
		delete m_smsSender;
		m_smsSender = NULL;
	}
	if (m_smsReceiver != NULL) {
		delete m_smsReceiver;
		m_smsReceiver = NULL;
	}
	if (m_pduGenerator != NULL) {
		delete m_pduGenerator;
		m_pduGenerator = NULL;
	}
	if (m_pduParser != NULL) {
		delete m_pduParser;
		m_pduParser = NULL;
	}
	res = TelSmsDbManagerFactory::Destroy(m_dbManager);
	m_dbManager = NULL;

	if (m_smsGui != NULL) {
		delete m_smsGui;
		m_smsGui = NULL;
	}
	if (m_smsMediator != NULL) {
		delete m_smsMediator;
		m_smsMediator = NULL;
	}
	if (m_generalGui != NULL) {
		delete m_generalGui;
		m_generalGui = NULL;
	}
	if (m_generalMediator != NULL) {
		delete m_generalMediator;
		m_generalMediator = NULL;
	}
	res = TelGeneralLogicNetCtlFactory::Destroy(m_netCtl);
	m_netCtl = NULL;
	if (m_bbmcAdapter != NULL) {
		delete m_bbmcAdapter;
		m_bbmcAdapter = NULL;
	}

	return res;
}

} /* namespace telephony */
