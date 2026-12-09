/*
 * NGP/kermit/sdk/2.00/lib/updater_core/producer_consumer_channel.cpp
 *
 * Self-contained LwMutex + LwCond ring queue and worker thread wrappers
 * (0x81004a14..0x81004fa0 in manu_updater_peri1.elf).
 */

#include "updater_core_internal.h"

/* 0x81004a88 */
ProducerConsumerChannel::ProducerConsumerChannel(SceUInt32 capacity)
	: m_ring(SCE_NULL), m_capacity(capacity), m_count(0),
	  m_writeIdx(0), m_readIdx(0), m_canceled(0)
{
}

/* 0x81004a14 / 0x81004a4c */
ProducerConsumerChannel::~ProducerConsumerChannel()
{
	sceKernelDeleteLwCond(&m_cond);
	sceKernelDeleteLwMutex(&m_mutex);
	if (m_ring != SCE_NULL) {
		g_updaterFree(m_ring);
		m_ring = SCE_NULL;
	}
}

/* 0x81004aa8 */
int ProducerConsumerChannel::initialize(void **initialItems, SceUInt32 initialCount)
{
	int ret;
	SceUInt32 i;

	if (m_capacity < initialCount)
		return SCE_UPDATER_ERR_INVALID_ARG;
	if (initialCount != 0u && initialItems == SCE_NULL)
		return SCE_UPDATER_ERR_INVALID_ARG;

	ret = sceKernelCreateLwMutex(&m_mutex, "SceUpdaterCore", 0x2000u, 0, SCE_NULL);
	if (ret < 0)
		return ret;

	ret = sceKernelCreateLwCond(&m_cond, "SceUpdaterCore", 0x2000u, &m_mutex, SCE_NULL);
	if (ret < 0)
		return ret;

	m_ring = (void **)g_updaterMemalign(512u, sizeof(void *) * m_capacity);
	if (m_ring == SCE_NULL)
		return SCE_UPDATER_ERR_NOMEM;

	for (i = 0; i < initialCount; i++)
		m_ring[i] = initialItems[i];

	m_count = initialCount;
	return 0;
}

/* 0x81004d98 */
int ProducerConsumerChannel::enqueue(void *item, int blocking)
{
	sceKernelLockLwMutex(&m_mutex, 1, SCE_NULL);
	while (m_count >= m_capacity) {
		if (m_canceled != 0u) {
			sceKernelUnlockLwMutex2(&m_mutex, 1);
			return SCE_UPDATER_ERR_CANCELED;
		}
		if (blocking == 0) {
			sceKernelUnlockLwMutex2(&m_mutex, 1);
			return SCE_UPDATER_ERR_QUEUE_FULL;
		}
		sceKernelWaitLwCond(&m_cond, SCE_NULL);
	}

	m_ring[m_writeIdx] = item;
	m_writeIdx++;
	if (m_writeIdx >= m_capacity)
		m_writeIdx = 0u;
	m_count++;

	sceKernelSignalLwCondAll(&m_cond);
	sceKernelUnlockLwMutex2(&m_mutex, 1);
	return 0;
}

/* 0x81004e2c */
int ProducerConsumerChannel::dequeue(void **outItem, int blocking)
{
	if (outItem == SCE_NULL)
		return SCE_UPDATER_ERR_INVALID_ARG;

	sceKernelLockLwMutex(&m_mutex, 1, SCE_NULL);
	while (m_count == 0u) {
		if (m_canceled != 0u) {
			sceKernelUnlockLwMutex2(&m_mutex, 1);
			return SCE_UPDATER_ERR_CANCELED;
		}
		if (blocking == 0) {
			sceKernelUnlockLwMutex2(&m_mutex, 1);
			return SCE_UPDATER_ERR_QUEUE_EMPTY;
		}
		sceKernelWaitLwCond(&m_cond, SCE_NULL);
	}

	*outItem = m_ring[m_readIdx];
	m_readIdx++;
	if (m_readIdx >= m_capacity)
		m_readIdx = 0u;
	m_count--;

	sceKernelSignalLwCondAll(&m_cond);
	sceKernelUnlockLwMutex2(&m_mutex, 1);
	return 0;
}

/* 0x81004ecc */
int ProducerConsumerChannel::cancel()
{
	sceKernelLockLwMutex(&m_mutex, 1, SCE_NULL);
	m_canceled = 1u;
	sceKernelSignalLwCondAll(&m_cond);
	return sceKernelUnlockLwMutex2(&m_mutex, 1);
}

/* 0x81004ef8 */
int updaterStartWorkerThread(SceKernelThreadEntry entry, void *arg, SceUID *outThid)
{
	SceUID thid;
	int ret;

	thid = sceKernelCreateThread("SceUpdaterSub", entry, 0, 0x4000u, 0, 0, SCE_NULL);
	*outThid = thid;
	if (thid < 0)
		return thid;

	ret = sceKernelStartThread(thid, 4u, arg);
	if (ret < 0) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %x\n", UPDATER_LOG_TAG_CHANNEL, 209, ret);
		return ret;
	}
	return 0;
}

/* 0x81004f64 */
int updaterJoinWorkerThread(SceUID thid, int *outExitStatus)
{
	int ret;

	ret = sceKernelWaitThreadEnd(thid, outExitStatus, SCE_NULL);
	if (ret < 0) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %x\n", UPDATER_LOG_TAG_CHANNEL, 219, ret);
	}
	return sceKernelDeleteThread(thid);
}
