/*
 * musiccore_engine_pool.h: top-level pool owner for MusicCoreEngine, player
 * slot pools (types 0/1/2), and rejection-list pool
 * (3.650.011-CEX: 0x811D5160..0x811D551A).
 */
#ifndef MUSICCORE_ENGINE_POOL_H
#define MUSICCORE_ENGINE_POOL_H

#include <stdint.h>
#include "musiccore_pool.h"
#include "musiccore_slot_pool.h"
#include "musiccore_rejlist.h"

class MusicCoreEngine;

class MusicCoreEnginePool {
public:
	static uint32_t CalcPayloadSize(int count0, int count1, int count2);
	static uint32_t CalcTotalSize(int count0, int count1, int count2);

	MusicCoreEnginePool(int count0, int count1, int count2,
			    uint32_t bufSize, uint32_t headerSize);
	virtual ~MusicCoreEnginePool();
	virtual uint32_t GetTotalSize() const;

	int CreateEngine(MusicCoreEngine **outEngine);
	int DestroyEngine(MusicCoreEngine *engine);
	int AllocRejList(MusicCoreRejList **outList);
	int FreeRejList(MusicCoreRejList *list);
	int GetSlotPool(int8_t type, MusicCoreSlotPool **outPool);

	MusicCorePool *m_enginePool;		/* +0x04 */
	MusicCoreSlotPool *m_type1Pool;		/* +0x08 */
	MusicCoreSlotPool *m_type0Pool;		/* +0x0C */
	MusicCoreSlotPool *m_type2Pool;		/* +0x10 */
	MusicCorePool *m_rejListPool;		/* +0x14 */
};

#endif /* MUSICCORE_ENGINE_POOL_H */
