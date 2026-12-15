#include "stitch_core_internal.h"

static int s_nextSerialId = 0;

ThreadController::ThreadController()
	: m_paused(false),
	  m_maxConcurrency(2),
	  m_runningCount(0),
	  m_mutex(-1),
	  m_eventFlag(-1),
	  m_mainThread(-1) {
}

ThreadController::~ThreadController() {
}

int ThreadController::Init(uint32_t maxConcurrency) {
	if (maxConcurrency == 0 || maxConcurrency > 3)
		return -1;

	m_maxConcurrency = maxConcurrency;
	m_mutex = sceKernelCreateMutex("ThreadController mutex", 0, 0, NULL);
	if (m_mutex < 0)
		return -1;

	m_eventFlag = sceKernelCreateEventFlag("ThreadControllerEventFlag", 0x1000, 0, NULL);
	if (m_eventFlag < 0)
		return -1;

	m_factoryManager.Init(3, 6, 0x40000);

	m_mainThread = sceKernelCreateThread(
		"thread controller main thread",
		MainThreadEntry,
		0x100000FF,
		0x40000,
		0,
		0x70000,
		NULL);
	if (m_mainThread < 0) {
		printf("Error: sceKernelCreateThread 0x%08x\n", m_mainThread);
		return -1;
	}

	ThreadController *self = this;
	sceKernelStartThread(m_mainThread, sizeof(self), &self);
	return 0;
}

int ThreadController::Term() {
	m_factoryManager.Term();
	sceKernelDeleteMutex(m_mutex);
	sceKernelSetEventFlag(m_eventFlag, 0x20);

	int ret = sceKernelWaitThreadEnd(m_mainThread, NULL, NULL);
	if (ret < 0) {
		printf("Error: sceKernelWaitThreadEnd 0x%08x\n", ret);
		return ret;
	}

	ret = sceKernelDeleteThread(m_mainThread);
	if (ret < 0) {
		printf("Error: sceKernelDeleteThread 0x%08x\n", ret);
		return ret;
	}

	sceKernelDeleteEventFlag(m_eventFlag);
	return 0;
}

int ThreadController::RequestThread(int *outSerialId, ThreadEntryFunc entry, void *arg, int priority) {
	sceKernelLockMutex(m_mutex, 1, NULL);

	++s_nextSerialId;
	if (s_nextSerialId == 0)
		s_nextSerialId = 1;
	int serialId = s_nextSerialId;

	ThreadInfo info;
	info.m_serialId = serialId;
	info.m_threadId = -1;
	info.m_priority = priority;
	info.m_entry = entry;
	info.m_arg = arg;
	info.m_state = 0;
	info.m_exitStatus = 0;
	info.m_cancelled = false;

	std::list<ThreadInfo>::iterator pos = std::upper_bound(m_pendingList.begin(), m_pendingList.end(), info);
	m_pendingList.insert(pos, info);
	*outSerialId = serialId;

	sceKernelUnlockMutex(m_mutex, 1);
	sceKernelSetEventFlag(m_eventFlag, 1);
	return 0;
}

int ThreadController::CancelThread(int serialId, bool removeImmediately) {
	int ret = -1;
	sceKernelLockMutex(m_mutex, 1, NULL);

	std::list<ThreadInfo>::iterator it = m_pendingList.begin();
	for (; it != m_pendingList.end(); ++it) {
		if (it->m_serialId == serialId)
			break;
	}

	if (it != m_pendingList.end()) {
		if (removeImmediately) {
			m_pendingList.erase(it);
		} else {
			it->m_cancelled = true;
			it->m_state = 3;
			m_activeList.push_back(*it);
			m_pendingList.erase(it);
		}
		ret = 0;
	} else {
		std::list<ThreadInfo>::iterator ait = m_activeList.begin();
		for (; ait != m_activeList.end(); ++ait) {
			if (ait->m_serialId == serialId)
				break;
		}
		if (ait != m_activeList.end()) {
			if (removeImmediately) {
				m_activeList.erase(ait);
			} else {
				ait->m_cancelled = true;
			}
			ret = 0;
		}
	}

	sceKernelUnlockMutex(m_mutex, 1);
	return ret;
}

int ThreadController::NotifyFinishedThread(int serialId, int exitStatus) {
	sceKernelLockMutex(m_mutex, 1, NULL);

	std::list<ThreadInfo>::iterator it = m_activeList.begin();
	for (; it != m_activeList.end(); ++it) {
		if (it->m_serialId == serialId)
			break;
	}
	if (it != m_activeList.end()) {
		it->m_exitStatus = exitStatus;
		it->m_state = 2;
		printf("ThreadController thread finished id: %d\n", serialId);
	}

	sceKernelSetEventFlag(m_eventFlag, 2);
	sceKernelUnlockMutex(m_mutex, 1);
	return 0;
}

int ThreadController::JoinThread(int serialId, int *outExitStatus, bool *outCancelled, bool removeEntry) {
	int ret = -1;
	sceKernelLockMutex(m_mutex, 1, NULL);

	for (;;) {
		std::list<ThreadInfo>::iterator pit = m_pendingList.begin();
		for (; pit != m_pendingList.end(); ++pit) {
			if (pit->m_serialId == serialId)
				break;
		}
		if (pit == m_pendingList.end()) {
			std::list<ThreadInfo>::iterator ait = m_activeList.begin();
			for (; ait != m_activeList.end(); ++ait) {
				if (ait->m_serialId == serialId)
					break;
			}
			if (ait == m_activeList.end()) {
				printf("ThreadController::JoinThread serialId not found: %d\n", serialId);
				break;
			}
			if (ait->m_state != 1 && ait->m_state != 2) {
				if (ait->m_state == 3) {
					if (outExitStatus != NULL)
						*outExitStatus = ait->m_exitStatus;
					if (outCancelled != NULL)
						*outCancelled = ait->m_cancelled;
					ret = 0;
					if (removeEntry)
						m_activeList.erase(ait);
				} else if (removeEntry) {
					m_activeList.erase(ait);
				}
				break;
			}
		}

		sceKernelUnlockMutex(m_mutex, 1);
		sceKernelWaitEventFlag(m_eventFlag, 4, SCE_KERNEL_EVF_WAITMODE_OR | SCE_KERNEL_EVF_WAITMODE_CLEAR_ALL, NULL, NULL);
		sceKernelLockMutex(m_mutex, 1, NULL);
	}

	sceKernelUnlockMutex(m_mutex, 1);
	return ret;
}

int ThreadController::ClearThreads() {
	sceKernelLockMutex(m_mutex, 1, NULL);
	m_pendingList.clear();
	std::list<ThreadInfo> activeCopy(m_activeList);
	sceKernelUnlockMutex(m_mutex, 1);

	for (std::list<ThreadInfo>::iterator it = activeCopy.begin(); it != activeCopy.end(); ++it) {
		int ret = JoinThread(it->m_serialId, NULL, NULL, true);
		if (ret != 0)
			printf("Warning: JoinThread 0x%08x\n", ret);
	}
	return 0;
}

int ThreadController::PauseThreads(bool pause, bool waitIdle) {
	sceKernelLockMutex(m_mutex, 1, NULL);
	if (m_paused && !pause) {
		sceKernelSetEventFlag(m_eventFlag, 0x10);
	}
	m_paused = pause;
	sceKernelUnlockMutex(m_mutex, 1);

	if (m_paused && waitIdle && m_runningCount != 0) {
		sceKernelWaitEventFlag(m_eventFlag, 8, SCE_KERNEL_EVF_WAITMODE_OR | SCE_KERNEL_EVF_WAITMODE_CLEAR_ALL, NULL, NULL);
	}
	return 0;
}

int ThreadController::TryJoinThread(int serialId, int *outExitStatus, bool *outCancelled, bool removeEntry) {
	int ret = -1;
	sceKernelLockMutex(m_mutex, 1, NULL);

	std::list<ThreadInfo>::iterator pit = m_pendingList.begin();
	for (; pit != m_pendingList.end(); ++pit) {
		if (pit->m_serialId == serialId)
			break;
	}

	if (pit != m_pendingList.end()) {
		ret = 1;
	} else {
		std::list<ThreadInfo>::iterator ait = m_activeList.begin();
		for (; ait != m_activeList.end(); ++ait) {
			if (ait->m_serialId == serialId)
				break;
		}
		if (ait != m_activeList.end()) {
			if (ait->m_state == 3) {
				ret = 0;
				if (outExitStatus != NULL)
					*outExitStatus = ait->m_exitStatus;
				if (outCancelled != NULL)
					*outCancelled = ait->m_cancelled;
				if (removeEntry)
					m_activeList.erase(ait);
			} else if (ait->m_state == 1 || ait->m_state == 2) {
				ret = 1;
			}
		}
	}

	sceKernelUnlockMutex(m_mutex, 1);
	return ret;
}

int ThreadController::MainLoop() {
	for (;;) {
		unsigned int outBits = 0;
		sceKernelWaitEventFlag(m_eventFlag, 0x33, SCE_KERNEL_EVF_WAITMODE_OR | SCE_KERNEL_EVF_WAITMODE_CLEAR_ALL, &outBits, NULL);
		if ((outBits & 0x20) != 0)
			break;

		sceKernelLockMutex(m_mutex, 1, NULL);

		if ((outBits & 2) != 0) {
			for (std::list<ThreadInfo>::iterator it = m_activeList.begin(); it != m_activeList.end(); ++it) {
				if (it->m_state == 2) {
					int ret = m_factoryManager.m_activeFactory->JoinThread(it->m_threadId, NULL);
					if (ret != 0)
						printf("Error: ThreadFactory's JoinThread(): 0x%08x\n", ret);
					it->m_state = 3;
					--m_runningCount;
					unsigned int bits = 4;
					if (m_paused && m_runningCount == 0)
						bits = 12;
					sceKernelSetEventFlag(m_eventFlag, bits);
				}
			}
		}

		if (!m_paused) {
			while (m_runningCount < m_maxConcurrency && !m_pendingList.empty()) {
				std::list<ThreadInfo>::iterator front = m_pendingList.begin();
				int ret = m_factoryManager.m_activeFactory->CreateThread(
					&front->m_threadId, front->m_entry, front->m_arg);
				if (ret != 0)
					printf("Error: ThreadFactory's CreateThread(): 0x%08x\n", ret);
				++m_runningCount;
				front->m_state = 1;
				m_activeList.push_back(*front);
				m_pendingList.erase(front);
			}
		}

		sceKernelUnlockMutex(m_mutex, 1);
	}
	return 0;
}

int ThreadController::MainThreadEntry(SceSize args, void *argp) {
	(void)args;
	ThreadController *self = *(ThreadController **)argp;
	int ret = self->MainLoop();
	sceKernelExitThread(ret);
	return ret;
}
