/*
 * provider_command_scheduler.cpp: ProviderCommandQueue and ProviderCommandScheduler
 */
#define SHELL_SKIP_LSDB_KEYS_INIT
#include <stddef.h>
#include <scetypes.h>
#include <liblocation.h>
#include <kernel/threadmgr.h>
#include "provider_internal.h"

int ProviderCommandQueue::Cancel(int cmdType)
{
	int ret = sceKernelLockLwMutex(&m_mutex, 1, NULL);

	if (ret == 0) {
		int skipped = 0;
		int idx = m_head;
		int count = m_count;
		int found = 0;
		int checked = 0;

		ret = 0;
		do {
			if (checked >= count) {
				ret = -1;
				break;
			}
			ProviderCommand *cmd = m_items[idx];

			if (cmd->m_type == cmdType && cmd->m_executing != 1) {
				found = 1;
			} else {
				skipped++;
				idx = (idx + 1) % 2;
			}
			checked++;
		} while (found == 0);

		if (found != 0) {
			int remaining = count - skipped;
			int tail = m_tail;

			if (remaining > 0) {
				do {
					int cur = idx;

					idx = (idx + 1) % 2;
					remaining--;
					m_items[cur] = m_items[idx];
				} while (remaining != 0);
			}
			m_count = count - 1;
			m_tail = (tail + 1) % 2;
		}

		int unlockRet = sceKernelUnlockLwMutex(&m_mutex, 1);

		if (unlockRet != 0)
			return unlockRet;
	}
	return ret;
}

int ProviderCommandScheduler::Term()
{
	int ret = 0;

	m_stopRequested = 1;
	if (m_eventFlag >= 0) {
		SceUInt32 numWait;

		sceKernelCancelEventFlag(m_eventFlag, 1, &numWait);
	}
	if (m_threadId >= 0) {
		sceKernelWaitThreadEnd(m_threadId, NULL, NULL);
		sceKernelDeleteThread(m_threadId);
		m_threadId = -1;
	}
	sceKernelDeleteEventFlag(m_eventFlag);
	m_eventFlag = -1;

	m_stateMachine.Term();
	if (m_queue.m_mutexResult == 0) {
		if (sceKernelDeleteLwMutex(&m_queue.m_mutex) == 0)
			m_queue.m_mutexResult = -1;
	}
	m_queue.m_tail = 0;
	m_queue.m_head = 0;
	m_queue.m_count = 0;

	if (m_schedMutexResult == 0) {
		ret = sceKernelDeleteLwMutex(&m_schedMutex);
		if (ret == 0)
			m_schedMutexResult = -1;
	}
	if (g_locationManager != NULL)
		ret = g_locationManager->UnregisterTask(this);
	return ret;
}

int ProviderCommandScheduler::Init()
{
	int ret = SCE_LOCATION_ERROR_FATAL_ERROR;

	if (g_locationManager != NULL) {
		ret = g_locationManager->RegisterTask(this);
		if (ret == 0) {
			int mutexRet = sceKernelCreateLwMutex(&m_schedMutex,
							      "SceLocationCommandSched",
							      2, 0, NULL);

			m_schedMutexResult = mutexRet;
			if (mutexRet != 0) {
				ret = mutexRet;
			} else {
				ret = sceKernelCreateLwMutex(&m_queue.m_mutex,
							     "SceLocationCommandQueue",
							     2, 0, NULL);
				m_queue.m_mutexResult = ret;
				if (ret == 0) {
					SceUID evf = sceKernelCreateEventFlag(
						"SceLocationProviderCommand", 0, 0, NULL);

					m_eventFlag = evf;
					if (evf < 0) {
						ret = evf;
					} else {
						ret = m_stateMachine.Init();
						if (ret == 0) {
							SceUID thid = sceKernelCreateThread(
								"SceLocationCommandExec",
								ThreadEntry,
								0x1000010A,
								0x1000,
								0, 0, NULL);

							m_threadId = thid;
							if (thid < 0) {
								ret = thid;
							} else {
								ProviderCommandScheduler *self = this;

								ret = sceKernelStartThread(
									thid, sizeof(self), &self);
							}
						}
					}
				}
			}
		}
	}
	if (ret != 0)
		Term();
	return ret;
}

int ProviderCommandScheduler::ScheduleCommand(ProviderCommand *cmd, int delayMs)
{
	if (g_locationLogger != NULL)
		g_locationLogger->Log(8, "ProviderCommandScheduler::ScheduleCommand()\n");

	int ret = sceKernelLockLwMutex(&m_schedMutex, 1, NULL);

	if (ret == 0) {
		if (m_queue.m_count == 2) {
			if (g_locationLogger != NULL)
				g_locationLogger->Log(8, "Command Queue is FULL!!\n");
			ret = SCE_LOCATION_ERROR_FATAL_ERROR;
		} else {
			cmd->SetDelay(delayMs);
			ret = SCE_LOCATION_ERROR_FATAL_ERROR;
			if (sceKernelLockLwMutex(&m_queue.m_mutex, 1, NULL) == 0) {
				int count = m_queue.m_count;

				ret = -1;
				if (count != 2) {
					int tail = m_queue.m_tail;

					m_queue.m_items[tail] = cmd;
					m_queue.m_tail = (tail + 1) % 2;
					m_queue.m_count = count + 1;
					ret = 0;
				}
				int qUnlock = sceKernelUnlockLwMutex(&m_queue.m_mutex, 1);

				if (qUnlock != 0)
					ret = qUnlock;
			}
			if (ret == 0)
				sceKernelSetEventFlag(m_eventFlag, 1);
		}
		int unlockRet = sceKernelUnlockLwMutex(&m_schedMutex, 1);

		if (unlockRet != 0)
			ret = unlockRet;
	}
	if (g_locationLogger != NULL)
		g_locationLogger->Log(8, "ProviderCommandScheduler::ScheduleCommand() returns 0x%x\n",
				      ret);
	return ret;
}

int ProviderCommandScheduler::CancelCommand(int cmdType)
{
	int ret = sceKernelLockLwMutex(&m_schedMutex, 1, NULL);

	if (ret == 0) {
		ret = m_queue.Cancel(cmdType);
		if (ret == -1)
			ret = 0;
		int unlockRet = sceKernelUnlockLwMutex(&m_schedMutex, 1);

		if (unlockRet != 0)
			return unlockRet;
	}
	return ret;
}

int ProviderCommandScheduler::PostponeCommand(int cmdType, int delayMs)
{
	int ret = sceKernelLockLwMutex(&m_schedMutex, 1, NULL);

	if (ret == 0) {
		ProviderCommand *cmd = NULL;

		if (sceKernelLockLwMutex(&m_queue.m_mutex, 1, NULL) == 0) {
			int count = m_queue.m_count;

			if (count != 0) {
				int head = m_queue.m_head;

				cmd = m_queue.m_items[head];
				if (cmd->m_executing == 1) {
					if (count <= 1)
						cmd = NULL;
					else
						cmd = m_queue.m_items[(head + 1) % 2];
				}
			}
			sceKernelUnlockLwMutex(&m_queue.m_mutex, 1);
			if (cmd != NULL && cmd->m_type == cmdType)
				cmd->SetDelay(delayMs);
		}
		int unlockRet = sceKernelUnlockLwMutex(&m_schedMutex, 1);

		if (unlockRet != 0)
			return unlockRet;
	}
	return ret;
}

ProviderCommand *ProviderCommandScheduler::PeekPendingCommand()
{
	ProviderCommand *result = NULL;

	if (sceKernelLockLwMutex(&m_schedMutex, 1, NULL) == 0) {
		ProviderCommand *cmd = NULL;

		if (sceKernelLockLwMutex(&m_queue.m_mutex, 1, NULL) == 0) {
			int count = m_queue.m_count;

			if (count != 0) {
				int head = m_queue.m_head;

				cmd = m_queue.m_items[head];
				if (cmd->m_executing == 1) {
					if (count <= 1)
						cmd = NULL;
					else
						cmd = m_queue.m_items[(head + 1) % 2];
				}
			}
			sceKernelUnlockLwMutex(&m_queue.m_mutex, 1);
		}
		result = cmd;
		sceKernelUnlockLwMutex(&m_schedMutex, 1);
	}
	return result;
}

int ProviderCommandScheduler::HandleEvent(ProviderStateEvent *ev)
{
	int ret = sceKernelLockLwMutex(&m_schedMutex, 1, NULL);

	if (ret == 0) {
		ret = sceKernelLockLwMutex(&m_stateMachine.m_mutex, 1, NULL);
		if (ret == 0) {
			ret = m_stateMachine.m_currentState->HandleEvent(ev, &m_stateMachine);
			int smUnlock = sceKernelUnlockLwMutex(&m_stateMachine.m_mutex, 1);

			if (smUnlock != 0)
				ret = smUnlock;
		}
		int unlockRet = sceKernelUnlockLwMutex(&m_schedMutex, 1);

		if (unlockRet != 0)
			return unlockRet;
	}
	return ret;
}

int ProviderCommandScheduler::ThreadLoop()
{
	unsigned int outBits;

	m_stopRequested = 0;
	while (m_stopRequested == 0 &&
	       sceKernelWaitEventFlag(m_eventFlag, 1, 2, &outBits, NULL) == 0) {
		if (sceKernelLockLwMutex(&m_schedMutex, 1, NULL) == 0) {
			if (m_queue.m_count != 0) {
				ProviderCommand *cmd = m_queue.m_items[m_queue.m_head];

				if (cmd != NULL) {
					if (g_locationLogger != NULL)
						g_locationLogger->Log(8, "Command fetched\n");
					if (cmd->IsReady() != 0) {
						if (g_locationLogger != NULL)
							g_locationLogger->Log(8, "Time to execute Cmd\n");
						ProviderEventExec execEv;

						if (sceKernelLockLwMutex(&m_schedMutex, 1, NULL) == 0) {
							if (sceKernelLockLwMutex(&m_stateMachine.m_mutex, 1, NULL) == 0) {
								m_stateMachine.m_currentState->HandleEvent(&execEv, &m_stateMachine);
								sceKernelUnlockLwMutex(&m_stateMachine.m_mutex, 1);
							}
							sceKernelUnlockLwMutex(&m_schedMutex, 1);
						}
						sceKernelUnlockLwMutex(&m_schedMutex, 1);

						if (g_locationLogger != NULL)
							g_locationLogger->Log(8, "Execute command\n");
						cmd->m_executing = 1;
						int execRet = cmd->Execute();
						cmd->m_executing = 0;

						sceKernelLockLwMutex(&m_schedMutex, 1, NULL);
						if (execRet == 0) {
							if (g_locationLogger != NULL)
								g_locationLogger->Log(8, "Command success. \n");
							if (sceKernelLockLwMutex(&m_queue.m_mutex, 1, NULL) == 0) {
								if (m_queue.m_count != 0) {
									m_queue.m_head = (m_queue.m_head + 1) % 2;
									m_queue.m_count--;
								}
								sceKernelUnlockLwMutex(&m_queue.m_mutex, 1);
							}
							ProviderEventExecFinish finEv(this);

							if (sceKernelLockLwMutex(&m_schedMutex, 1, NULL) == 0) {
								if (sceKernelLockLwMutex(&m_stateMachine.m_mutex, 1, NULL) == 0) {
									m_stateMachine.m_currentState->HandleEvent(&finEv, &m_stateMachine);
									sceKernelUnlockLwMutex(&m_stateMachine.m_mutex, 1);
								}
								sceKernelUnlockLwMutex(&m_schedMutex, 1);
							}
							sceKernelSetEventFlag(m_eventFlag, 1);
						} else {
							if (g_locationLogger != NULL)
								g_locationLogger->Log(8, "Command failed. retry after 1sec\n");
							Schedule(1000);
						}
					} else {
						if (g_locationLogger != NULL)
							g_locationLogger->Log(8, "Set timer to execute cmd to %d\n",
									      cmd->GetRemainingMs());
						Schedule(cmd->GetRemainingMs());
					}
				}
			}
			sceKernelUnlockLwMutex(&m_schedMutex, 1);
		}
	}
	return 0;
}

int ProviderCommandScheduler::ThreadEntry(SceSize args, void *argp)
{
	(void)args;
	ProviderCommandScheduler *self = *(ProviderCommandScheduler **)argp;

	return self->ThreadLoop();
}

int ProviderCommandScheduler::OnNotify()
{
	if (g_locationLogger != NULL)
		g_locationLogger->Log(8, "ProviderCommandScheduler::OnTimer()\n");
	sceKernelSetEventFlag(m_eventFlag, 1);
	return 0;
}
