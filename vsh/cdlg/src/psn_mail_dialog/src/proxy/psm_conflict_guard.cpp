/*
 * ConflictGuard implementation for SceNpMessageDlgImplPlugin.
 */
#include <stddef.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <kernel/processmgr.h>
#include <libkernel/libkernel.h>
#include <std/stdio.h>
#include <std/string.h>
#include "psm_proxy_common.h"

namespace psm_proxy {

ConflictGuard::ConflictGuard()
	: m_semaId(-1),
	  m_created(false),
	  m_sdkNewEnough(static_cast<SceUInt32>(SceLibKernel_9F793F84()) >= 0x01800000u)
{
}

ConflictGuard::~ConflictGuard()
{
	if (m_semaId <= 0 || sceAppMgrIsDevelopmentMode() == 0)
		return;

	if (m_sdkNewEnough)
		sceKernelSignalSema(m_semaId, 1);
	if (m_created)
		sceKernelDeleteSema(m_semaId);
	else
		sceKernelCloseSema(m_semaId);
	m_semaId = -1;
}

void ConflictGuard::Acquire()
{
	if (sceAppMgrIsDevelopmentMode() == 0)
		return;

	char semaName[32];
	for (;;) {
		sce_paf_memset(semaName, 0, sizeof(semaName));
		sce_paf_snprintf(semaName, sizeof(semaName), "%s_%08x",
				 "SceNpMessageConflict", sceKernelGetProcessId());
		SceUID id = sceKernelCreateSema(semaName, 0x80u, m_sdkNewEnough ? 0 : 1, 1, NULL);
		if (id >= 0) {
			m_semaId = id;
			m_created = true;
			return;
		}

		sceClibPrintf("\n");
		sceClibPrintf("********************************************************************************\n");
		sceClibPrintf("[SceNpMessage] <<<<< WARNING >>>>> Conflict with NpMessageDialog.\n");
		sceClibPrintf("********************************************************************************\n");
		sceClibPrintf("Limitations\n");
		sceClibPrintf("NP message library and NP Message Dialog library cannot be used simultaneously.\n");
		sceClibPrintf("Make sure that one of the libraries is in the terminated state before using the other.\n");
		sceClibPrintf("********************************************************************************\n");
		sceClibPrintf("\n");

		char comp[32];
		sce_paf_memset(comp, 0, sizeof(comp));
		sce_paf_strncpy(comp, "NpMessageLib", sizeof(comp) - 1);
		SceNpManager_9554802B("NpMessageLib", "Conflict with NpMessageDialog.", comp);

		SceUID opened = sceKernelOpenSema(semaName);
		if (opened >= 0) {
			m_semaId = opened;
			if (m_sdkNewEnough)
				sceKernelWaitSema(opened, 1, NULL);
			return;
		}
	}
}

} /* namespace psm_proxy */
