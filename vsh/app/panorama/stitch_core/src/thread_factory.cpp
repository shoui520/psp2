#include "stitch_core_internal.h"
#include <stdlib.h>

int UltThreadFactory::Init(SceUltUlthreadRuntime *runtime, uint32_t maxThreads, uint32_t stackSize) {
	m_runtime = runtime;
	m_maxThreads = maxThreads;
	m_stackSize = stackSize;

	m_slots = new UltThreadSlot[maxThreads];

	uint32_t wqSize = sceUltWaitingQueueResourcePoolGetWorkAreaSize(m_maxThreads, 2);
	m_wqWorkArea = malloc(wqSize);
	sceUltWaitingQueueResourcePoolCreate(&m_wqPool, "wqpool", m_maxThreads, 2, m_wqWorkArea, NULL);

	uint32_t qdSize = sceUltQueueDataResourcePoolGetWorkAreaSize(m_maxThreads, 4, 1);
	m_qdWorkArea = malloc(qdSize);
	sceUltQueueDataResourcePoolCreate(&m_qdPool, "qdpool", m_maxThreads, 4, 1, &m_wqPool, m_qdWorkArea, NULL);

	sceUltQueueCreate(&m_queue, "ult factory", 4, &m_qdPool, &m_wqPool, NULL);

	for (uint32_t i = 0; i < m_maxThreads; ++i) {
		m_slots[i].stackMem = malloc(m_stackSize);
		m_slots[i].index = i;
		UltThreadSlot *slotPtr = &m_slots[i];
		sceUltQueuePush(&m_queue, &slotPtr);
	}

	return 0;
}

int UltThreadFactory::Term() {
	for (uint32_t i = 0; i < m_maxThreads; ++i) {
		free(m_slots[i].stackMem);
		m_slots[i].stackMem = NULL;
	}
	sceUltQueueDestroy(&m_queue);
	sceUltQueueDataResourcePoolDestroy(&m_qdPool);
	free(m_qdWorkArea);
	sceUltWaitingQueueResourcePoolDestroy(&m_wqPool);
	free(m_wqWorkArea);
	m_wqWorkArea = NULL;
	delete[] m_slots;
	m_slots = NULL;
	return 0;
}

int UltThreadFactory::CreateThread(int *outThreadId, ThreadEntryFunc entry, void *arg) {
	UltThreadSlot *slot = NULL;
	int ret = sceUltQueueTryPop(&m_queue, &slot);
	if (ret != 0)
		return ret;

	int cret = sceUltUlthreadCreate(
		&slot->ulthread,
		"ulthread",
		(SceUltUlthreadEntry)entry,
		(uint32_t)arg,
		slot->stackMem,
		m_stackSize,
		m_runtime,
		NULL);
	if (cret != 0) {
		sceUltQueueTryPush(&m_queue, &slot);
		return cret;
	}

	*outThreadId = (int)slot->index;
	return 0;
}

int UltThreadFactory::JoinThread(int threadId, int *outStatus) {
	int ret = sceUltUlthreadJoin(&m_slots[threadId].ulthread, outStatus);
	if (ret != 0)
		return ret;

	UltThreadSlot *slot = &m_slots[threadId];
	sceUltQueueTryPush(&m_queue, &slot);
	return 0;
}

int UltThreadFactory::TryJoinThread(int threadId, int *outStatus) {
	int ret = sceUltUlthreadTryJoin(&m_slots[threadId].ulthread, outStatus);
	if (ret != 0)
		return ret;

	UltThreadSlot *slot = &m_slots[threadId];
	sceUltQueueTryPush(&m_queue, &slot);
	return 0;
}

struct KernelThreadArgs {
	ThreadEntryFunc entry;
	void *arg;
};

int KernelThreadFactory::ThreadTrampoline(SceSize args, void *argp) {
	(void)args;
	KernelThreadArgs *ka = (KernelThreadArgs *)argp;
	return ka->entry(ka->arg);
}

int KernelThreadFactory::CreateThread(int *outThreadId, ThreadEntryFunc entry, void *arg) {
	KernelThreadArgs ka;
	ka.entry = entry;
	ka.arg = arg;
	SceUID thid = sceKernelCreateThread(
		"factory thread",
		ThreadTrampoline,
		m_priority,
		m_stackSize,
		0,
		0x70000,
		NULL);
	if (thid < 0)
		return thid;

	*outThreadId = thid;
	sceKernelStartThread(thid, sizeof(ka), &ka);
	return 0;
}

int KernelThreadFactory::JoinThread(int threadId, int *outStatus) {
	int ret = sceKernelWaitThreadEnd(threadId, outStatus, NULL);
	if (ret < 0)
		return ret;
	sceKernelDeleteThread(threadId);
	return 0;
}

int KernelThreadFactory::TryJoinThread(int threadId, int *outStatus) {
	int ret = sceKernelGetThreadExitStatus(threadId, outStatus);
	if (ret < 0)
		return ret;
	sceKernelDeleteThread(threadId);
	return 0;
}

int ThreadFactoryManager::Init(uint32_t numWorkerThreads, uint32_t maxUlthreads, uint32_t stackSize) {
	m_numWorkerThreads = numWorkerThreads;
	m_maxUlthreads = maxUlthreads;
	m_stackSize = stackSize;

	sceSysmoduleLoadModule(SCE_SYSMODULE_ULT);

	m_kernelFactory.m_maxThreads = m_maxUlthreads;
	m_kernelFactory.m_priority = 0x10000100;
	m_kernelFactory.m_stackSize = m_stackSize;

	uint32_t rtSize = sceUltUlthreadRuntimeGetWorkAreaSize(m_maxUlthreads, m_numWorkerThreads);
	m_runtimeWorkArea = malloc(rtSize);

	SceUltUlthreadRuntimeOptParam opt;
	sceUltUlthreadRuntimeOptParamInitialize(&opt);
	sceUltUlthreadRuntimeCreate(&m_runtime, "ulthread runtime", m_maxUlthreads, m_numWorkerThreads, m_runtimeWorkArea, &opt);

	m_ultFactory.Init(&m_runtime, m_maxUlthreads, m_stackSize);

	m_activeFactory = &m_ultFactory;
	m_activeMaxThreads = m_maxUlthreads;
	m_factory1 = &m_kernelFactory;
	m_factory1Count = 1;
	m_factory2 = &m_kernelFactory;
	m_factory2Count = 2;
	m_factory3 = &m_kernelFactory;
	m_factory3Count = m_maxUlthreads;
	return 0;
}

int ThreadFactoryManager::Term() {
	m_ultFactory.Term();
	sceUltUlthreadRuntimeDestroy(&m_runtime);
	free(m_runtimeWorkArea);
	m_runtimeWorkArea = NULL;
	sceSysmoduleUnloadModule(SCE_SYSMODULE_ULT);
	return 0;
}
