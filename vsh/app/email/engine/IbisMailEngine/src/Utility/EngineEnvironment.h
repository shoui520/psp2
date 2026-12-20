#pragma once

#include <scetypes.h>

class IbisObject;
class IbisMutex;
class ImapSelectResult;
class MailReceiveManager;
class ReceiveProtocolMutex;
class ResponseBufferStream;
class StringBase;
class WorkerThread;
struct SceEmailEngineCore;

struct EngineThreadConfig {
	StringBase *name;
	SceSize stackSize;
	SceInt32 priority;
	SceInt32 cpuMask;
};

class EngineEnvironment {
public:
	EngineEnvironment();
	~EngineEnvironment();

	void Reset();
	void Initialize();
	void Finalize();
	ImapSelectResult *SelectImapFolder(int accountId, const char *folderPath, int *outError);

	bool m_initialized;
	SceEmailEngineCore *m_core;
	WorkerThread *m_worker;
	MailReceiveManager *m_receiveManager;
	StringBase *m_workDir;
	bool m_workDirSet;
	int m_socketTimeout;
	SceInt64 m_lastSyncTicks[5];
	SceUInt32 m_startupSettings[2];
	SceUInt32 m_syncMessageCount;
	SceUInt32 m_moreMessageCount;
	SceUInt32 m_maxMessageCount;
	int m_maxListMessageCount;
	SceUInt32 m_maxFolderPathLength;
	SceUInt32 m_maxFolderCount;
	SceUInt32 m_maxFormattedMessageLength;
	int m_maxAttachmentSize;
	SceUInt32 m_maxCacheSize;
	EngineThreadConfig m_workerThread;
	EngineThreadConfig m_requestThread;
	EngineThreadConfig m_receiveThread;
	EngineThreadConfig m_taskThread;
	IbisObject *m_accountStatusMap;
	IbisMutex *m_accountStatusMutex;
	IbisObject *m_networkErrorMap;
	IbisMutex *m_networkErrorMutex;
	IbisMutex *m_messageIdMutex;
	ReceiveProtocolMutex *m_receiveProtocolMutex;
	bool m_receiveLocked;
	IbisMutex *m_messageBufferMutex;
	StringBase *m_swVersion;
	ResponseBufferStream *m_responseBufferStream;
};

extern EngineEnvironment g_env;
