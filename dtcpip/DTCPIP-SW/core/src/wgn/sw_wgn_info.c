/*
 * sw_wgn_info.c: per-open private data and the device info lifetime.
 */

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <rtc.h>
#include "sw_wgn_inline.h"

struct SwFilePrivate *swAllocPrivateData(struct SwWgnInfo *info,
						struct SwFilePrivate **outPriv)
{
	struct SwFilePrivate *priv = (struct SwFilePrivate *)swAllocMem(info, sizeof(*priv), 0);

	if (priv != NULL) {
		priv->wgnInfo = info;
		priv->cdevList.next = &priv->cdevList;
		priv->cdevList.prev = &priv->cdevList;
		*outPriv = priv;
		return priv;
	}
	swMwTrace("sw: alloc private_data fail\n");
	*outPriv = NULL;
	return NULL;
}

void swDoRelease(struct SwFilePrivate *priv)
{
	struct SwWgnInfo *info = priv->wgnInfo;
	struct SwListNode *node;
	struct SwListNode *next;
	unsigned char s;
	int p;

	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: sw_do_release:\n");
	++priv->closing;
	for (s = 0; s < SW_MAX_STREAMS; ++s) {
		if (priv->started[s] != 0)
			swForceStopStream(info, s, priv);
		if (priv->active[s] != 0) {
			for (p = 0; p < 2; ++p)
				swMarkPortDone(info, s, p, priv);
		}
	}
	node = priv->cdevList.next;
	while (node != &priv->cdevList) {
		struct SwCdevRefNode *entry = (struct SwCdevRefNode *)node;

		next = node->next;
		info->cdevRefCnt[entry->cdevId] -= entry->refCount;
		if (info->cdevRefCnt[entry->cdevId] <= 0)
			swExecCommand(info, 0x80047833u, (void *)(uintptr_t)entry->cdevId, 0, NULL);
		swFreeMem(info, entry, sizeof(*entry));
		node = next;
	}
	swFreeMem(info, priv, sizeof(*priv));
	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: sw_do_release: done\n");
}

int swInitWgnInfo(struct SwWgnInfo *info)
{
	int i;

	swDepMutexCreateRaw(&info->cmdMutex);
	for (i = 0; i < SW_MAX_STREAMS; ++i)
		memset(&info->stream[i], 0, sizeof(info->stream[i]));
	for (i = 0; i < SW_MAX_STREAMS; ++i)
		info->tsifMode[i] = 0;
	for (i = 0; i < SW_MAX_CDEVS; ++i)
		info->cdevRefCnt[i] = 0;
	return 0;
}

void swFiniWgnInfo(struct SwWgnInfo *info)
{
	swDepMutexDeleteRaw(&info->cmdMutex);
}

