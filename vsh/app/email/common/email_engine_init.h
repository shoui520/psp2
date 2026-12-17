#pragma once

#include <scetypes.h>

namespace paf { namespace memory { class HeapAllocator; } }

struct SceEmailEngineInitParam {
	paf::memory::HeapAllocator *allocator;
	const char *workDir;
	/* Copied into engine state on startup. No direct readers in 3.65. */
	SceUInt32 startupSettings[2];
	SceUInt32 syncMessageCount;	/* engine default 50 */
	SceUInt32 moreMessageCount;	/* RequestMoreMessageList fetch step */
	SceUInt32 maxMessageCount;	/* bound to :MaxMessageCount */
	SceUInt32 maxListMessageCount;	/* cap RequestMoreMessageList keeps */
	SceUInt32 maxFolderPathLength;
	SceUInt32 maxFolderCount;
	SceUInt32 maxFormattedMessageLength;
	SceUInt32 maxAttachmentSize;
	SceUInt32 maxCacheSize;
	const char *defaultThreadName;
	SceSize defaultThreadStackSize;
	SceInt32 defaultThreadPriority;
	SceInt32 defaultThreadCpuMask;
	SceUInt8 workerEnabled;
	const char *workerThreadName;
	SceSize workerThreadStackSize;
	SceInt32 workerThreadPriority;
	SceInt32 workerThreadCpuMask;
	SceUInt8 requestEnabled;
	const char *requestThreadName;
	SceSize requestThreadStackSize;
	SceInt32 requestThreadPriority;
	SceInt32 requestThreadCpuMask;
	SceUInt8 receiveEnabled;
	const char *receiveThreadName;
	SceSize receiveThreadStackSize;
	SceInt32 receiveThreadPriority;
	SceInt32 receiveThreadCpuMask;
	SceUInt8 taskEnabled;
	const char *taskThreadName;
	SceSize taskThreadStackSize;
	SceInt32 taskThreadPriority;
	SceInt32 taskThreadCpuMask;
};

extern "C" SceEmailEngineInitParam *SceEmailEngine_D9BEFA1E(SceEmailEngineInitParam *param);
extern "C" SceEmailEngineInitParam *SceEmailEngine_97BD03BB(SceEmailEngineInitParam *param);
