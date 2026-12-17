#include "EngineEnvironment.h"
#include "Object.h"
#include "Mutex.h"
#include "ResponseBufferStream.h"
#include "StringBase.h"

EngineEnvironment g_env;

EngineEnvironment::EngineEnvironment()
{
	m_initialized = false;
}

EngineEnvironment::~EngineEnvironment()
{
	m_initialized = false;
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
