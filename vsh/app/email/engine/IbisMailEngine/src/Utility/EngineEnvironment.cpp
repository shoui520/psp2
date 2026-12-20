#include "EngineEnvironment.h"
#include "Hashtable.h"
#include "Integer.h"
#include "Object.h"
#include "Mutex.h"
#include "ResponseBufferStream.h"
#include "StringBase.h"
#include "../IbisMailEngine/PRXMain.h"
#include "../Protocol/MailReceiveManager.h"
extern "C" {
#include <libkernel/libkernel.h>
}

EngineEnvironment g_env;

EngineEnvironment::EngineEnvironment()
{
	m_initialized = false;
}

void EngineEnvironment::Reset()
{
	m_initialized = false;
}

EngineEnvironment::~EngineEnvironment()
{
	m_initialized = false;
}

void EngineEnvironment::Initialize()
{
	m_initialized = true;
	m_workDirSet = false;
	m_core = NULL;
	m_worker = NULL;
	m_receiveManager = NULL;
	m_workDir = NULL;
	m_socketTimeout = 5000;
	for (int i = 0; i < 5; ++i)
		m_lastSyncTicks[i] = 0;
	m_startupSettings[0] = 0;
	m_startupSettings[1] = 0;
	m_syncMessageCount = 0;
	m_moreMessageCount = 0;
	m_maxMessageCount = 0;
	m_maxCacheSize = 0;
	m_workerThread.name = NULL;
	m_workerThread.stackSize = 0;
	m_workerThread.priority = 0;
	m_requestThread.name = NULL;
	m_requestThread.stackSize = 0;
	m_requestThread.priority = 0;
	m_receiveThread.name = NULL;
	m_receiveThread.stackSize = 0;
	m_receiveThread.priority = 0;
	m_taskThread.name = NULL;
	m_taskThread.stackSize = 0;
	m_taskThread.priority = 0;
	m_accountStatusMap = new IbisHashtable<StringBase, IbisInteger>();
	m_accountStatusMutex = new IbisMutex("SceEmailEngineAccountProcessStatus");
	m_networkErrorMap = new IbisHashtable<StringBase, IbisInteger>();
	m_networkErrorMutex = new IbisMutex("SceEmailEngineNetworkError");
	m_messageIdMutex = new IbisMutex("SceEmailEngineMessageID");
	m_receiveProtocolMutex = new ReceiveProtocolMutex();
	m_receiveLocked = false;
	m_messageBufferMutex = new IbisMutex("SceEmailEngineMessageBuffer");

	SceKernelSystemSwVersion swVer;
	email_memset(&swVer, 0, sizeof(swVer));
	swVer.size = sizeof(swVer);
	sceKernelGetSystemSwVersion(&swVer);
	m_swVersion = new StringBase(swVer.versionString, -1);
	m_responseBufferStream = new ResponseBufferStream();
}

void EngineEnvironment::Finalize()
{
	if (m_workDir) {
		delete m_workDir;
		m_workDir = NULL;
	}
	for (int i = 0; i < 5; ++i)
		m_lastSyncTicks[i] = 0;
	if (m_workerThread.name) {
		delete m_workerThread.name;
		m_workerThread.name = NULL;
	}
	m_workerThread.stackSize = 0;
	m_workerThread.priority = 0;
	if (m_requestThread.name) {
		delete m_requestThread.name;
		m_requestThread.name = NULL;
	}
	m_requestThread.stackSize = 0;
	m_requestThread.priority = 0;
	if (m_receiveThread.name) {
		delete m_receiveThread.name;
		m_receiveThread.name = NULL;
	}
	m_receiveThread.stackSize = 0;
	m_receiveThread.priority = 0;
	if (m_taskThread.name) {
		delete m_taskThread.name;
		m_taskThread.name = NULL;
	}
	m_taskThread.stackSize = 0;
	m_taskThread.priority = 0;
	if (m_accountStatusMap) {
		delete m_accountStatusMap;
		m_accountStatusMap = NULL;
	}
	if (m_accountStatusMutex) {
		delete m_accountStatusMutex;
		m_accountStatusMutex = NULL;
	}
	if (m_networkErrorMap) {
		delete m_networkErrorMap;
		m_networkErrorMap = NULL;
	}
	if (m_networkErrorMutex) {
		delete m_networkErrorMutex;
		m_networkErrorMutex = NULL;
	}
	if (m_messageIdMutex) {
		delete m_messageIdMutex;
		m_messageIdMutex = NULL;
	}
	if (m_receiveProtocolMutex) {
		delete m_receiveProtocolMutex;
		m_receiveProtocolMutex = NULL;
	}
	if (m_messageBufferMutex) {
		delete m_messageBufferMutex;
		m_messageBufferMutex = NULL;
	}
	if (m_responseBufferStream) {
		delete m_responseBufferStream;
		m_responseBufferStream = NULL;
	}
	m_initialized = false;
	if (m_swVersion) {
		delete m_swVersion;
		m_swVersion = NULL;
	}
}

ImapSelectResult *EngineEnvironment::SelectImapFolder(int accountId, const char *folderPath,
						      int *outError)
{
	IbisScopedLock recvLock(m_receiveProtocolMutex);
	if (m_receiveManager != NULL) {
		*outError = 0;
		return m_receiveManager->SelectImapFolder(accountId, folderPath, outError);
	}
	*outError = static_cast<int>(0x80106A1Du);
	return NULL;
}
