#include <threadmgr/threadmgr.h>
#include <update_mgr/update_mgr.h>
#include <threadmgr/fast_mutex_object.h>
#include "update_objects.h"

int UpdateUtilInitializeNodeStatus(unsigned int nodeType,
		const UpdateUtilNodeStatus *status)
{
	SceSblUpdateMgrNode *node;
	uint32_t requestId, sequence, progress, writtenRates;
	int result;
	void *buffer;

	if (nodeType - 1 > 2 || !status)
		return SCE_SBL_US_ERROR_INVALID_ARGUMENT;
	node = &updateNodes[nodeType];
	lockFastMutex((SceKernelFastMutex *)&node->mutex);
	result = status->result;
	progress = status->progress;
	requestId = status->requestId;
	sequence = status->seq_no;
	node->status.progress = progress;
	writtenRates = status->written_rates;
	buffer = status->buffer;
	node->initialized = 1;
	node->status.written_rates = writtenRates;
	node->status.requestId = requestId;
	node->status.seq_no = sequence;
	node->status.result = result;
	node->status.buffer = buffer;
	sceKernelUnlockFastMutex((SceKernelFastMutex *)&node->mutex);
	return 0;
}

int UpdateUtilUpdateNodeStatus(unsigned int nodeType,
		const UpdateUtilNodeStatus *status)
{
	SceSblUpdateMgrNode *node;

	if (nodeType - 1 > 2 || !status)
		return SCE_SBL_US_ERROR_INVALID_ARGUMENT;
	node = &updateNodes[nodeType];
	lockFastMutex((SceKernelFastMutex *)&node->mutex);
	if (node->status.requestId != status->requestId || !node->initialized) {
		sceKernelUnlockFastMutex((SceKernelFastMutex *)&node->mutex);
		return SCE_SBL_US_ERROR_INVALID_ARGUMENT;
	}
	node->status.seq_no = status->seq_no;
	node->status.result = status->result;
	node->status.progress = status->progress;
	node->status.written_rates = status->written_rates;
	node->status.buffer = status->buffer;
	sceKernelUnlockFastMutex((SceKernelFastMutex *)&node->mutex);
	return 0;
}
