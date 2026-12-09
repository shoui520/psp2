/*
 * NGP/kermit/sdk/2.00/lib/updater_core/update_manager.cpp
 *
 * Self-contained PupVerifier, UpdateTask, UpdateParallelOperation,
 * UpdateManager, and UpdateModeController
 * (0x81002d30..0x81004636, 0x8101add8..0x8101ae02 in manu_updater_peri1.elf).
 */

#include "updater_core_internal.h"

#ifndef SCE_SDK_VERSION
#define SCE_SDK_VERSION 0x02000081u
#endif

#if SCE_SDK_VERSION < 0x02600000u
/* Initialized in .data (0x81022020): optional release-mode check callback */
int (*g_releaseCheckModeFunc)(void) = SCE_NULL;
#endif

/* Exact Sony SPKG type -> is-filesystem-image table (0x8101D748, indexed by spkgType 0..25) */
static const SceUInt8 s_isFsImageSpkg[26] = {
	0, 0, 0, 0, 1, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 1, 1, 0,
	0, 0
};

/* Exact Sony SPKG type (1..25) -> priority slot (0..19) table (0x8101D768) */
static const int s_spkgPrioritySlot[25] = {
	 1, -1, -1, 19, -1, -1, -1, 18,
	 0,  3, 15,  8, 12,  7,  9, 10,
	11, 13, 14, 16,  2,  4,  5,  6,
	17
};

/* ---------- PupVerifier (0x81002d30..0x81002e10, 0x810044a8) ---------- */

PupVerifier::PupVerifier()
{
}

PupVerifier::~PupVerifier()
{
}

/* 0x81002d38 */
int PupVerifier::verifyPup(const char *pupPath)
{
	int ret = sblUsVerifyPup(pupPath);

	if (ret != 0) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %s : %x\n", UPDATER_LOG_TAG_PUP_VERIFIER, 78, pupPath, ret);
		switch (ret) {
		case SCE_SBL_ERR_INVAL:
			return (int)0x80180101u;
		case SCE_SBL_ERR_BAD_FORMAT:
			return (int)0x80180102u;
		case SCE_SBL_ERR_VERIFY_FAIL:
			return (int)0x80180103u;
		case SCE_SBL_ERR_NOMEM:
			return (int)0x80180104u;
		case SCE_SBL_ERR_VERSION:
			return (int)0x80180105u;
		case SCE_SBL_ERR_CORRUPT:
			return (int)0x80180106u;
		case SCE_SBL_ERR_NOENT:
			return (int)0x80180107u;
		default:
			break;
		}
	}
	return ret;
}

/* 0x810044a8 */
int PupVerifier::checkPrerequisites()
{
	ScePscodeInfo pscode;
	SpkgDeviceInfo spkgInfo;
	int ret;

	ret = sblVshGetPscode(&pscode);
	if (ret < 0) {
		updaterLog("ERROR : ");
#if SCE_SDK_VERSION < 0x02600000u
		updaterLog("0x%08x (%d) : %x\n", UPDATER_LOG_TAG_UPDATE_MODE, 569, ret);
#else
		updaterLog("0x%08x (%d) : %x\n", UPDATER_LOG_TAG_UPDATE_MODE, 533, ret);
#endif
		return ret;
	}

#if SCE_SDK_VERSION < 0x02600000u
	if (vshSblAimgrIsTool() == 1 || vshSblAimgrIsTest() == 1) {
		if (g_releaseCheckModeFunc != SCE_NULL) {
			int modeRet = g_releaseCheckModeFunc();
			if (modeRet < 0) {
				sceClibPrintf("[ERROR]release mode check failed: %08x\n", modeRet);
			} else {
				sceClibPrintf("[INFO]release check mode val: %x\n", modeRet);
				if (modeRet == 0)
					return SCE_UPDATER_ERR_RELEASE_MODE;
			}
		} else {
			sceClibPrintf("[INFO]release check mode is not supported.\n");
		}
	} else {
		sceClibPrintf("[INFO]skip release check mode check.\n");
	}
#endif

	if (pscode.productCode == 0x0101u && pscode.productSubCode == 3u) {
		sceClibPrintf("[ERROR]DVT1 is not supported.\n");
		return SCE_UPDATER_ERR_DVT1_UNSUPPORTED;
	}

	spkgInfo.version = 0u;
	ret = sblUsGetSpkgInfo(1, &spkgInfo);
	if (ret == 0) {
		if (spkgInfo.version >= 1u && spkgInfo.version <= 0x00995FFFu) {
			sceClibPrintf("[ERROR]current version is lower than 0996: %08x.\n", spkgInfo.version);
			return SCE_UPDATER_ERR_VERSION_MISMATCH;
		}
		if (pscode.productCode == 0x0101u && pscode.productSubCode == 9u) {
			spkgInfo.version = 0u;
			int mfgRet = sblUsGetSpkgInfo(23, &spkgInfo);
			if (mfgRet != 0) {
				sceClibPrintf("[ERROR]device stores manufacturing image: %08x.\n", mfgRet);
				return SCE_UPDATER_ERR_VERSION_MISMATCH;
			}
			if (spkgInfo.version == 0u) {
				sceClibPrintf("[ERROR]device stores manufacturing image: ver: %08x.\n", 0u);
				return SCE_UPDATER_ERR_VERSION_MISMATCH;
			}
		}
	}
	return ret;
}

/* ---------- UpdateTask (0x81002e10..0x81002fa2, 0x8100412c..0x81004224) ---------- */

UpdateTask::UpdateTask()
	: m_reserved0(0), m_buffer(SCE_NULL), m_bufferSize(0),
	  m_group(SCE_NULL), m_opMode(0), m_entryIndex(-1)
{
}

/* 0x81002f00 / 0x81002f58 */
UpdateTask::~UpdateTask()
{
	if (m_buffer != SCE_NULL) {
		int ret = sblUsReleaseBuffer(m_buffer);
		if (ret != 0) {
			updaterLog("ERROR : ");
			updaterLog("0x%08x (%d) : %x\n", UPDATER_LOG_TAG_UPDATE_MGR, 1288, ret);
		}
		m_buffer = SCE_NULL;
		m_bufferSize = 0;
	}
}

/* 0x81002e3c */
int UpdateTask::execute()
{
	SceUInt32 spkgType = 0u;
	int ret;

	m_group->getPrimarySpkgType(&spkgType);
	if (m_opMode == UPDATER_OP_UPDATE) {
		sceClibPrintf("[INFO]writing system firmware phase %d(0x%x)\n",
		              g_updatePhaseCounter + 1, spkgType);
		ret = m_group->executeUpdateTask(this);
		if (ret >= 0) {
			sceClibPrintf("[INFO]writing system firmware phase %d done\n",
			              g_updatePhaseCounter + 1);
		}
	} else if (m_opMode == UPDATER_OP_INSPECT) {
		ret = m_group->inspectEntry(this);
	} else {
		ret = SCE_UPDATER_ERR_INVALID_ARG;
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d)\n", UPDATER_LOG_TAG_UPDATE_MGR, 1231);
	}
	g_updatePhaseCounter++;
	return ret;
}

/* 0x8100412c */
int UpdateTask::ensureBuffer(SceSize size)
{
	if (m_bufferSize == size)
		return 0;

	if (m_buffer != SCE_NULL) {
		int relRet = sblUsReleaseBuffer(m_buffer);
		if (relRet != 0) {
			updaterLog("ERROR : ");
			updaterLog("0x%08x (%d) : %x\n", UPDATER_LOG_TAG_UPDATE_MGR, 1288, relRet);
		}
		m_buffer = SCE_NULL;
		m_bufferSize = 0;
	}

	if (size != 0u) {
		int allocRet = sblUsAllocateBuffer(size, &m_buffer);
		if (allocRet != 0) {
			updaterLog("ERROR : ");
			updaterLog("0x%08x (%d) : %u : %x\n", UPDATER_LOG_TAG_UPDATE_MGR, 1256, size, allocRet);
			m_buffer = SCE_NULL;
			switch (allocRet) {
			case SCE_SBL_ERR_INVAL:
				return (int)0x801804D1u;
			case SCE_SBL_ERR_NOMEM:
				return (int)0x801804D2u;
			case SCE_SBL_ERR_NOT_SUPPORTED:
				return (int)0x801804D3u;
			default:
				return allocRet;
			}
		}
	}

	m_bufferSize = size;
	return 0;
}

/* 0x81004208 */
int UpdateTask::configure(SceSize bufSize, int opMode, SpkgGroupBase *group, int entryIndex)
{
	int ret = ensureBuffer(bufSize);

	if (ret >= 0) {
		m_group = group;
		m_opMode = opMode;
		m_entryIndex = entryIndex;
		return 0;
	}
	return ret;
}

/* ---------- UpdateParallelOperation (0x81002e10, 0x810033d4, 0x8101add8..0x8101ae02) ---------- */

UpdateParallelOperation::UpdateParallelOperation()
	: m_opMode(UPDATER_OP_NONE), m_pupFd(-1)
{
}

/* 0x8101add8 / 0x8101adec */
UpdateParallelOperation::~UpdateParallelOperation()
{
}

/* 0x81002e10 */
int UpdateParallelOperation::createTask(UpdateTask **outTask)
{
	*outTask = new UpdateTask();
	return 0;
}

/* 0x810033d4 */
int UpdateParallelOperation::produce(void *arg)
{
	int ret;

	if (arg != SCE_NULL) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d)\n", UPDATER_LOG_TAG_UPDATE_MGR, 1316);
	}

	if (m_opMode == UPDATER_OP_UPDATE) {
		ret = g_updateManager->enqueueAllUpdates(m_pupFd);
	} else if (m_opMode == UPDATER_OP_INSPECT) {
		ret = g_updateManager->enqueueAllInspections(m_pupFd);
	} else {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %d\n", UPDATER_LOG_TAG_UPDATE_MGR, 1331, m_opMode);
		ret = SCE_UPDATER_ERR_INVALID_ARG;
	}

	m_opMode = UPDATER_OP_NONE;
	return ret;
}

/* ---------- UpdateModeController (0x81004224..0x810044a8) ---------- */

UpdateModeController::UpdateModeController()
{
}

UpdateModeController::~UpdateModeController()
{
}

/* 0x8100422c */
int UpdateModeController::setUpdateMode(int mode)
{
	bool valid = false;

	if ((mode >= 0x10 && mode <= 0x13) ||
	    (mode >= 0x20 && mode <= 0x23) ||
	    (mode >= 0x30 && mode <= 0x33) ||
	    (mode >= 0x40 && mode <= 0x43) ||
	    mode == 0xFF) {
		valid = true;
	}

	if (!valid) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %x\n", UPDATER_LOG_TAG_UPDATE_MODE, 169, mode);
		return SCE_UPDATER_ERR_INVALID_ARG;
	}

	if (mode != 0xFF) {
		updaterSyncPreHook();
		sceIoSync("ud0:", 0);
		sceIoSync(updaterGetDefaultPupPath(), 0);
		sceIoSync(updaterGetDefaultSwuPath(), 0);
		updaterSyncPostHook();
	}

	int ret = sblUsSetUpdateMode((SceUInt32)mode);
	if (ret != 0) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %x : %x\n", UPDATER_LOG_TAG_UPDATE_MODE, 186, mode, ret);
		if (ret == SCE_SBL_ERR_NOMEM)
			return (int)0x80180554u;
	}
	return ret;
}

/* 0x8100439c */
int UpdateModeController::finalizePower(SceUInt32 mode, int powerFlags)
{
	int sblMode;
	int ret;

	if (mode == 2u)
		return 0;

	if (mode < 2u) {
		sblMode = (int)mode;
	} else if (mode == 3u) {
		sblMode = 2;
	} else if (mode == 4u) {
		sblMode = 3;
	} else {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d)\n", UPDATER_LOG_TAG_UPDATE_MODE, 341);
		return SCE_UPDATER_ERR_INVALID_ARG;
	}

	ret = sblUsPowerControl(sblMode, powerFlags);
	if (ret != 0) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %x %x : %x\n",
		           UPDATER_LOG_TAG_UPDATE_MODE, 348, sblMode, powerFlags, ret);
		if (ret == SCE_SBL_ERR_INVAL) {
			switch (mode) {
			case 0u: return (int)0x80180561u;
			case 1u: return (int)0x80180568u;
			case 3u: return (int)0x80180570u;
			case 4u: return (int)0x80180578u;
			default: return 0;
			}
		}
	}
	return ret;
}

/* ---------- UpdateManager (0x81002fac..0x8100412a) ---------- */

/* 0x810030e8 */
UpdateManager::UpdateManager()
	: m_activeGroups(4u), m_activeGroupCursor(0), m_pupParsed(0),
	  m_parallelOp(SCE_NULL), m_powerFlags(3), m_totalInspected(0),
	  m_totalInspectMs(0), m_totalUpdateMs(0),
	  m_inspectStartUs(0), m_updateStartUs(0), m_hasFsGroup(0)
{
	sceClibMemset(m_groups, 0, sizeof(m_groups));
	sceClibMemset(&m_lastProgress, 0, sizeof(m_lastProgress));
	m_lastProgress.verifyRemainingMs = (SceUInt64)-1;
	m_lastProgress.updateRemainingMs = (SceUInt64)-1;
}

/* 0x81002fac / 0x8100304c */
UpdateManager::~UpdateManager()
{
	int i;

	for (i = 0; i < 20; i++) {
		if (m_groups[i] != SCE_NULL) {
			delete m_groups[i];
			m_groups[i] = SCE_NULL;
		}
	}
	m_activeGroups.resetCount();
	m_totalInspectMs = 0;
	m_totalUpdateMs = 0;
	if (m_parallelOp != SCE_NULL) {
		delete m_parallelOp;
		m_parallelOp = SCE_NULL;
	}
}

/* 0x81003150 */
int UpdateManager::unmountSystemPartitions()
{
	int ret;

	ret = vshIoUmount(UPDATER_VSH_MOUNT_VS0, 1, 0, 0);
	if (ret != 0 && ret != (int)0x80010002u) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %x\n", UPDATER_LOG_TAG_UPDATE_MGR, 198, ret);
		return ret;
	}

	ret = vshIoUmount(UPDATER_VSH_MOUNT_SA0, 1, 0, 0);
	if (ret != 0 && ret != (int)0x80010002u) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %x\n", UPDATER_LOG_TAG_UPDATE_MGR, 210, ret);
		return ret;
	}

	ret = vshIoUmount(UPDATER_VSH_MOUNT_PD0, 1, 0, 0);
	if (ret != 0 && ret != (int)0x80010002u) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %x\n", UPDATER_LOG_TAG_UPDATE_MGR, 222, ret);
		return ret;
	}
	return 0;
}

/* 0x81003224 */
int UpdateManager::updateAllSpackage(const char *pupPath)
{
	SceUID fd;
	int ret;
	int closeRet;

	sceKernelGetSystemTime(&m_updateStartUs);
	ret = unmountSystemPartitions();
	if (ret != 0)
		return ret;

	g_updatePhaseCounter = 0;
	fd = sceIoOpen(pupPath, SCE_O_RDONLY, 0);
	if (fd < 0) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %s %o : %x\n", UPDATER_LOG_TAG_UPDATE_MGR, 146, pupPath, 0, fd);
		return SCE_UPDATER_ERR_OPEN_PUP;
	}

	if (m_parallelOp != SCE_NULL) {
		m_parallelOp->setOp(UPDATER_OP_UPDATE, fd);
		ret = m_parallelOp->run(SCE_NULL);
	} else {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d)\n", UPDATER_LOG_TAG_UPDATE_MGR, 153);
	}

	closeRet = sceIoClose(fd);
	if (closeRet < 0) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %x\n", UPDATER_LOG_TAG_UPDATE_MGR, 166, closeRet);
		if (ret == 0)
			return SCE_UPDATER_ERR_CLOSE_PUP;
	}
	return ret;
}

/* 0x810032fc */
int UpdateManager::enqueueAllUpdates(SceUID pupFd)
{
	SceUInt32 count = m_activeGroups.count();
	SceUInt32 i;
	int ret = 0;

	for (i = 0; i < count; i++) {
		SceUInt32 spkgType = 0u;
		SpkgGroupBase *grp = (SpkgGroupBase *)m_activeGroups.get(i);

		m_activeGroupCursor = (SceUInt32)(uintptr_t)grp;
		ret = grp->getPrimarySpkgType(&spkgType);
		if (ret != 0) {
			m_activeGroupCursor = 0;
			break;
		}

		ret = grp->enqueueUpdateTasks(pupFd);
		if (ret != 0) {
			sceClibPrintf("[ERROR]writing system firmware phase %d failure = 0x%x\n",
			              (int)(i + 1u), ret);
			m_powerFlags = 3;
			break;
		}

		switch (spkgType) {
		case 1u:
			m_powerFlags |= 1;
			break;
		case 8u:
			m_powerFlags |= 4;
			break;
		case 11u:
			m_powerFlags |= 2;
			break;
		case 12u:
			m_powerFlags |= 8;
			break;
		default:
			break;
		}
	}
	return ret;
}

/* helper for UpdateParallelOperation::produce(UPDATER_OP_INSPECT) */
int UpdateManager::enqueueAllInspections(SceUID pupFd)
{
	int i;

	m_totalInspected = 0;
	for (i = 0; i < 20; i++) {
		if (m_groups[i] != SCE_NULL) {
			int ret = m_groups[i]->enqueueInspectTasks(pupFd);
			if (ret != 0)
				return ret;
		}
	}
	return 0;
}

/* 0x810034cc */
int UpdateManager::parsePup(SceUID pupFd)
{
	SpkgDeviceInfo spkgInfo;
	PupFileHeader pupHdr;
	PupSegmentEntry *entries;
	SceUInt8 *readBuf;
	SceOff seekRet;
	SceSSize readRet;
	SceUInt64 i;
	int ret = 0;

	if (m_pupParsed != 0u)
		return 0;

	spkgInfo.version = 0u;
	ret = sblUsGetSpkgInfo(1, &spkgInfo);
	if (ret != 0) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) :\n", UPDATER_LOG_TAG_UPDATE_MGR, 454);
		return ret;
	}

	seekRet = sceIoLseek(pupFd, 0, SCE_SEEK_SET);
	if (seekRet < 0) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %lld\n", UPDATER_LOG_TAG_UPDATE_MGR, 461, seekRet);
		return SCE_UPDATER_ERR_LSEEK_PUP;
	}

	readRet = sceIoRead(pupFd, &pupHdr, sizeof(pupHdr));
	if (readRet < 0) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %x\n", UPDATER_LOG_TAG_UPDATE_MGR, 469, readRet);
		return SCE_UPDATER_ERR_READ_PUP;
	}

	entries = (PupSegmentEntry *)g_updaterMalloc((SceSize)(sizeof(PupSegmentEntry) * pupHdr.fileCount));
	if (entries == SCE_NULL) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %u %lld\n", UPDATER_LOG_TAG_UPDATE_MGR, 486,
		           (unsigned int)sizeof(PupSegmentEntry), pupHdr.fileCount);
		return SCE_UPDATER_ERR_NOMEM;
	}

	readRet = sceIoRead(pupFd, entries, (SceSize)(sizeof(PupSegmentEntry) * pupHdr.fileCount));
	if (readRet < 0) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %x\n", UPDATER_LOG_TAG_UPDATE_MGR, 494, readRet);
		g_updaterFree(entries);
		return SCE_UPDATER_ERR_READ_PUP;
	}

	readBuf = (SceUInt8 *)g_updaterMemalign(512u, 0x40000u);
	if (readBuf == SCE_NULL) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %d %d\n", UPDATER_LOG_TAG_UPDATE_MGR, 505, 512, 0x40000);
		g_updaterFree(entries);
		return SCE_UPDATER_ERR_NOMEM;
	}

	for (i = 0; i < pupHdr.fileCount; i++) {
		SceUInt64 entryId = entries[i].entryId;
		bool isFileList = ((entryId & ~0xFuLL) == 0x210uLL);
		bool isSpkg = ((entryId & ~0xFFuLL) == 0x300uLL);
		SceSelfHeaderPrefix selfHdr;
		SpkgHeader64 spkgHdr;
		SpkgExtraHeader64 extraHdr;
		SpkgEntry item;
		SceUInt32 alignedOff;
		SceUInt32 spkgAlignedOff;
		int slot;
		SpkgGroupBase *grp;

		if (!isFileList && !isSpkg)
			continue;

		alignedOff = ((SceUInt32)entries[i].dataOffset) & ~0x1FFu;
		seekRet = sceIoLseek(pupFd, (SceOff)alignedOff, SCE_SEEK_SET);
		if (seekRet < 0) {
			updaterLog("ERROR : ");
			updaterLog("0x%08x (%d) : %llu : %lld\n", UPDATER_LOG_TAG_UPDATE_MGR, 531,
			           entries[i].dataOffset, seekRet);
			g_updaterFree(readBuf);
			g_updaterFree(entries);
			return SCE_UPDATER_ERR_LSEEK_PUP;
		}

		readRet = sceIoRead(pupFd, readBuf, 0x40000u);
		if (readRet < 0) {
			updaterLog("ERROR : ");
			updaterLog("0x%08x (%d) : %x\n", UPDATER_LOG_TAG_UPDATE_MGR, 540, readRet);
			g_updaterFree(readBuf);
			g_updaterFree(entries);
			return SCE_UPDATER_ERR_READ_PUP;
		}

		sceClibMemcpy(&selfHdr, readBuf + ((SceUInt32)entries[i].dataOffset - alignedOff), sizeof(selfHdr));

		spkgAlignedOff = ((SceUInt32)entries[i].dataOffset + selfHdr.headerSize) & ~0x1FFu;
		seekRet = sceIoLseek(pupFd, (SceOff)spkgAlignedOff, SCE_SEEK_SET);
		if (seekRet < 0) {
			updaterLog("ERROR : ");
			updaterLog("0x%08x (%d) : %d : %lld\n", UPDATER_LOG_TAG_UPDATE_MGR, 554,
			           (int)spkgAlignedOff, seekRet);
			g_updaterFree(readBuf);
			g_updaterFree(entries);
			return SCE_UPDATER_ERR_LSEEK_PUP;
		}

		readRet = sceIoRead(pupFd, readBuf, 0x40000u);
		if (readRet < 0) {
			updaterLog("ERROR : ");
			updaterLog("0x%08x (%d) : %x\n", UPDATER_LOG_TAG_UPDATE_MGR, 563, readRet);
			g_updaterFree(readBuf);
			g_updaterFree(entries);
			return SCE_UPDATER_ERR_READ_PUP;
		}

		{
			const SceUInt8 *spkgPtr = readBuf +
			    ((SceUInt32)entries[i].dataOffset + selfHdr.headerSize - spkgAlignedOff);
			sceClibMemcpy(&spkgHdr, spkgPtr, sizeof(spkgHdr));
			sceClibMemcpy(&extraHdr, spkgPtr + sizeof(spkgHdr), sizeof(extraHdr));
		}

		sceClibMemset(&item, 0, sizeof(item));
		item.spkgType = spkgHdr.type;
		item.state = SPKG_STATE_PENDING;
		item.version = spkgHdr.version;
		item.partIndex = spkgHdr.partIndex;
		item.fileOffset = entries[i].dataOffset;
		item.fileSize = entries[i].dataLength;
		item.flags = spkgHdr.flags;
		item.sequenceNumber = extraHdr.sequenceNumber;
		item.packedSize = spkgHdr.packedSize;
		item.unpackedSize = spkgHdr.unpackedSize;

		if (spkgHdr.packedSize != spkgHdr.unpackedSize &&
		    spkgInfo.version >= 1u && spkgInfo.version <= 0x00FFFFFFu) {
			updaterLog("ERROR : ");
			updaterLog("0x%08x (%d) :\n", UPDATER_LOG_TAG_UPDATE_MGR, 603);
			g_updaterFree(readBuf);
			g_updaterFree(entries);
			return SCE_UPDATER_ERR_VERSION_MISMATCH;
		}

		if (spkgHdr.type < 1u || spkgHdr.type > 25u) {
			updaterLog("ERROR : ");
			updaterLog("0x%08x (%d) : 0x%x\n", UPDATER_LOG_TAG_UPDATE_MGR, 648, item.spkgType);
			continue;
		}

		slot = s_spkgPrioritySlot[spkgHdr.type - 1u];
		if (slot < 0) {
			updaterLog("ERROR : ");
			updaterLog("0x%08x (%d) : 0x%x\n", UPDATER_LOG_TAG_UPDATE_MGR, 648, item.spkgType);
			continue;
		}

		/* SPKG type 4 (file list) attaches to os0 (slot 2) or vs0 (slot 4) */
		if (slot == 19)
			slot = (spkgHdr.flags == 1uLL) ? 2 : 4;

		grp = m_groups[slot];
		if (grp == SCE_NULL) {
			if (s_isFsImageSpkg[spkgHdr.type] != 0u) {
				grp = new SpkgGroupFsImage();
				m_hasFsGroup = 1;
			} else {
				grp = new SpkgGroupDirect();
			}
			if (grp == SCE_NULL) {
				g_updaterFree(readBuf);
				g_updaterFree(entries);
				return SCE_UPDATER_ERR_NOMEM;
			}
			m_groups[slot] = grp;
		}

		if (isSpkg)
			grp->addEntry(&item);
		else
			grp->setFileListSpkg(&item);
	}

	{
		int g;
		for (g = 0; g < 20; g++) {
			if (m_groups[g] != SCE_NULL) {
				SpkgTimeEstimate est;
				m_groups[g]->estimateTime(&est);
				m_totalInspectMs += est.inspectMs;
				m_totalUpdateMs += est.updateMs;
			}
		}
	}

	m_pupParsed = 1u;
	m_totalInspectMs += 400uLL;
	g_updaterFree(readBuf);
	g_updaterFree(entries);
	return 0;
}

/* 0x81003bb0 */
int UpdateManager::inspectAllSpackage(const char *pupPath)
{
	SceUID fd;
	int ret;
	int closeRet;

	sceKernelGetSystemTime(&m_inspectStartUs);
	g_updatePhaseCounter = 0;

	fd = sceIoOpen(pupPath, SCE_O_RDONLY, 0);
	if (fd < 0) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %s %o : %x\n", UPDATER_LOG_TAG_UPDATE_MGR, 339, pupPath, 0, fd);
		return SCE_UPDATER_ERR_OPEN_PUP;
	}

	ret = parsePup(fd);
	if (ret == 0) {
		if (m_parallelOp == SCE_NULL) {
			m_parallelOp = new UpdateParallelOperation();
			ret = m_parallelOp->initialize();
		}
		if (ret >= 0) {
			m_parallelOp->setOp(UPDATER_OP_INSPECT, fd);
			ret = m_parallelOp->run(SCE_NULL);
			if (ret >= 0) {
				int g;
				for (g = 0; g < 20; g++) {
					SceUInt32 inspected = 0u;
					SceUInt8 hasWork = 0u;

					if (m_groups[g] != SCE_NULL) {
						m_groups[g]->sortAndFilterEntries(&hasWork);
						if (hasWork != 0u) {
							m_activeGroups.append(m_groups[g]);
							ret = m_groups[g]->getInspectedCount(&inspected);
							if (ret != 0)
								break;
							m_totalInspected += inspected;
						}
					}
				}
			}
		}
	}

	closeRet = sceIoClose(fd);
	if (closeRet < 0) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %x\n", UPDATER_LOG_TAG_UPDATE_MGR, 395, closeRet);
		if (ret == 0)
			return SCE_UPDATER_ERR_CLOSE_PUP;
	} else if (ret == 0 && (m_totalInspectMs == 0uLL || m_totalUpdateMs == 0uLL)) {
		SceUID fd2 = sceIoOpen(pupPath, SCE_O_RDONLY, 0);
		if (fd2 < 0) {
			updaterLog("ERROR : ");
			updaterLog("0x%08x (%d) : %s %o %x\n", UPDATER_LOG_TAG_UPDATE_MGR, 813, pupPath, 0, fd2);
			return SCE_UPDATER_ERR_OPEN_PUP;
		}
		ret = parsePup(fd2);
		if (ret != 0) {
			sceIoClose(fd2);
		} else {
			int closeRet2 = sceIoClose(fd2);
			if (closeRet2 < 0) {
				updaterLog("ERROR : ");
				updaterLog("0x%08x (%d) : %x\n", UPDATER_LOG_TAG_UPDATE_MGR, 830, closeRet2);
				return SCE_UPDATER_ERR_CLOSE_PUP;
			}
		}
	}

	return ret;
}

/* 0x81003e94 */
int UpdateManager::getProgress(SceUpdaterProgressInfo *outInfo)
{
	SceUInt64 nowUs = 0;

	sceClibMemset(outInfo, 0, sizeof(*outInfo));
	sceKernelGetSystemTime(&nowUs);

	if (m_updateStartUs != 0uLL) {
		SceUInt64 elapsedMs = (nowUs - m_updateStartUs) / 1000uLL;
		SceUInt64 totalUpdateMs = m_totalUpdateMs;
		SceUInt64 remainingMs;
		float updatePct;

		outInfo->verifyPercent = 100.0f;
		if (elapsedMs > totalUpdateMs)
			elapsedMs = totalUpdateMs;
		remainingMs = totalUpdateMs - elapsedMs;
		outInfo->updateElapsedMs = elapsedMs;
		outInfo->updateRemainingMs = remainingMs;

		updatePct = (float)((100uLL * elapsedMs) / totalUpdateMs);
		outInfo->updatePercent = updatePct;
		outInfo->currentPercent = (int)updatePct;
		outInfo->totalPercent = (float)((100uLL * (elapsedMs + m_totalInspectMs)) /
		                                (m_totalInspectMs + totalUpdateMs));

		if (m_lastProgress.updateRemainingMs < remainingMs)
			outInfo->updateRemainingMs = m_lastProgress.updateRemainingMs;
		if (updatePct < m_lastProgress.updatePercent) {
			outInfo->updatePercent = m_lastProgress.updatePercent;
			outInfo->totalPercent = m_lastProgress.totalPercent;
			outInfo->currentPercent = m_lastProgress.currentPercent;
		}
	} else {
		SceUInt64 elapsedMs = (nowUs - m_inspectStartUs) / 1000uLL;
		SceUInt64 totalInspectMs = m_totalInspectMs;
		SceUInt64 remainingMs;
		float verifyPct;

		if (elapsedMs > totalInspectMs)
			elapsedMs = totalInspectMs;
		remainingMs = totalInspectMs - elapsedMs;
		outInfo->verifyElapsedMs = elapsedMs;
		outInfo->verifyRemainingMs = remainingMs;

		verifyPct = (float)((100uLL * elapsedMs) / totalInspectMs);
		outInfo->verifyPercent = verifyPct;
		outInfo->currentPercent = (int)verifyPct;
		outInfo->totalPercent = (float)((100uLL * elapsedMs) /
		                                (m_totalUpdateMs + totalInspectMs));

		if (m_lastProgress.verifyRemainingMs < remainingMs)
			outInfo->verifyRemainingMs = m_lastProgress.verifyRemainingMs;
		if (verifyPct < m_lastProgress.verifyPercent) {
			outInfo->verifyPercent = m_lastProgress.verifyPercent;
			outInfo->totalPercent = m_lastProgress.totalPercent;
			outInfo->currentPercent = m_lastProgress.currentPercent;
		}
	}

	m_lastProgress = *outInfo;
	return 0;
}

/* 0x81004094 */
void UpdateManager::adjustEstimatedTime(SceInt64 inspectDeltaMs, SceInt64 updateDeltaMs)
{
	m_totalInspectMs = (SceUInt64)((SceInt64)m_totalInspectMs + inspectDeltaMs);
	m_totalUpdateMs = (SceUInt64)((SceInt64)m_totalUpdateMs + updateDeltaMs);
}

/* Helper used by SpkgGroupBase/FsImage/Direct to reach UpdateManager::m_parallelOp */
UpdateParallelOperation *updaterGetActiveParallelOp(void)
{
	return g_updateManager->parallelOp();
}

/* 0x810040c0 */
void UpdateManager::clearGroups()
{
	int i;

	for (i = 0; i < 20; i++) {
		if (m_groups[i] != SCE_NULL) {
			delete m_groups[i];
			m_groups[i] = SCE_NULL;
		}
	}
	m_totalInspectMs = 0;
	m_totalUpdateMs = 0;
	m_activeGroups.resetCount();
}
