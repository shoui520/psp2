/*
 * musiccore_worker_pool_instance.cpp: global MusicCore WorkerThreadPool singleton
 * (3.650.011-TOOL: __sti__ 0x811E1960).
 */
#include "musiccore_decoder_manager.h"

namespace sce {
namespace MusicCore {

static WorkerThreadPool gWorkerThreadPool;

/* 0x811E9BA0 */
WorkerThreadPool *WorkerThreadPool::getInstance()
{
	return &gWorkerThreadPool;
}

} /* namespace MusicCore */
} /* namespace sce */
