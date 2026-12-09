/*
 * NGP/kermit/sdk/2.00/lib/updater_core/parallel_operation_base.cpp
 *
 * Self-contained double-buffered producer/consumer pipeline
 * (0x81004fa0..0x81005304 in manu_updater_peri1.elf).
 */

#include "updater_core_internal.h"

/* 0x81005040 */
ParallelOperationBase::ParallelOperationBase()
	: m_pad0(0), m_workChannel(2u), m_freeChannel(2u), m_workerError(0)
{
	sceClibMemset(m_tasks, 0, sizeof(m_tasks));
}

/* 0x81004fa0 / 0x81004fec */
ParallelOperationBase::~ParallelOperationBase()
{
	if (m_tasks[0] != SCE_NULL) {
		delete m_tasks[0];
		m_tasks[0] = SCE_NULL;
	}
	if (m_tasks[1] != SCE_NULL) {
		delete m_tasks[1];
		m_tasks[1] = SCE_NULL;
	}
}

/* 0x81005074 */
int ParallelOperationBase::initialize()
{
	UpdateTask *task = SCE_NULL;
	void *initItems[2];
	int ret;

	ret = createTask(&task);
	if (ret < 0)
		return ret;
	m_tasks[0] = task;

	ret = createTask(&task);
	if (ret < 0)
		return ret;
	m_tasks[1] = task;

	initItems[0] = m_tasks[0];
	initItems[1] = m_tasks[1];
	ret = m_freeChannel.initialize(initItems, 2u);
	if (ret < 0)
		return ret;

	ret = m_workChannel.initialize(SCE_NULL, 0u);
	return (ret < 0) ? ret : 0;
}

/* 0x810050e8 */
int ParallelOperationBase::workerLoop()
{
	void *item = SCE_NULL;
	int ret = 0;

	while (!m_workChannel.isCanceled() && !m_freeChannel.isCanceled()) {
		ret = m_workChannel.dequeue(&item, 1);
		if (ret < 0) {
			updaterLog("ERROR : ");
			updaterLog("0x%08x (%d) : %x\n", UPDATER_LOG_TAG_PARALLEL_OP, 81, ret);
			return ret;
		}
		if (item == g_channelSentinel)
			return 0;

		UpdateTask *task = (UpdateTask *)item;
		ret = task->execute();
		if (ret < 0) {
			updaterLog("ERROR : ");
			updaterLog("0x%08x (%d) : %x\n", UPDATER_LOG_TAG_PARALLEL_OP, 91, ret);
			m_workerError = ret;
			return ret;
		}

		m_freeChannel.enqueue(item, 1);
	}
	return 0;
}

/* 0x810051c0 */
int ParallelOperationBase::workerThreadEntry(SceSize args, void *argp)
{
	ParallelOperationBase *self = *(ParallelOperationBase **)argp;
	int ret;

	(void)args;
	ret = self->workerLoop();
	if (ret != 0) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %x\n", UPDATER_LOG_TAG_PARALLEL_OP, 67, ret);
		self->m_workChannel.cancel();
		self->m_freeChannel.cancel();
	}
	sceKernelExitThread(ret);
	return ret;
}

/* 0x8100520c */
int ParallelOperationBase::run(void *arg)
{
	ParallelOperationBase *selfArg = this;
	SceUID thid = 0;
	int exitStatus = 0;
	int ret;

	m_workerError = 0;
	ret = updaterStartWorkerThread(workerThreadEntry, &selfArg, &thid);
	if (ret < 0)
		return ret;

	ret = produce(arg);
	m_workChannel.enqueue(g_channelSentinel, 1);
	if (ret < 0) {
		if (ret == SCE_UPDATER_ERR_CANCELED && m_workerError != 0) {
			updaterLog("ERROR : ");
			updaterLog("0x%08x (%d) : %x\n", UPDATER_LOG_TAG_PARALLEL_OP, 122, m_workerError);
			return m_workerError;
		}
		return ret;
	}

	updaterJoinWorkerThread(thid, &exitStatus);
	if (exitStatus < 0) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %x\n", UPDATER_LOG_TAG_PARALLEL_OP, 131, exitStatus);
		return exitStatus;
	}
	return 0;
}
