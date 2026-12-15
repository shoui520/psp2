/*
 * vsh/app/near/near_common/preservation_inifile.cpp
 * Redundant INI persistence (slots 0/1 + atomic rename via slot 2, with
 * CHECKSUM, VERSION, BODYSIZE metadata) and IniFileManager singleton.
 */

#include "near_common.h"

#include <file/localfile.h>
#include <datetime/datetime.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>

PAF_VECTOR_NOINLINE_PUSH_BACK_GROWN(near_common::IniKeySpec, paf::allocator<near_common::IniKeySpec>)

namespace near_common {

IniFileManager *IniFileManager::s_instance = NULL;

namespace {

static const IniKeyDef s_systemIniDefs[] = {
	{ 3, "key_flow_last_time",         "0",       21 },
	{ 3, "key_friend_last_time",       "0",       21 },
	{ 2, "key_tips_last_index",        "0",       11 },
	{ 2, "key_tips_last_lap",          "0",       11 },
	{ 1, "key_near_eula_approval",     "0",        2 },
	{ 2, "key_near_eula_version",      "0",       11 },
	{ 3, "key_near_started_time",      "0",       21 },
	{ 1, "key_near_introduction",      "0",        2 },
	{ 3, "key_near_tutorial",          "0",       21 },
	{ 2, "key_near_update_notice_ver", "0",       11 },
	{ 4, "key_np_account_region",      "default", 12 },
	{ 0, NULL,                         NULL,       0 },
};

static const IniKeyDef s_systemIniDebugDefs[] = {
	{ 3, "key_flow_last_time",         "0",       21 },
	{ 3, "key_friend_last_time",       "0",       21 },
	{ 2, "key_tips_last_index",        "0",       11 },
	{ 2, "key_tips_last_lap",          "0",       11 },
	{ 1, "key_near_eula_approval",     "0",        2 },
	{ 2, "key_near_eula_version",      "0",       11 },
	{ 3, "key_near_started_time",      "0",       21 },
	{ 1, "key_near_introduction",      "0",        2 },
	{ 3, "key_near_tutorial",          "0",       21 },
	{ 2, "key_near_update_notice_ver", "0",       11 },
	{ 4, "key_np_account_region",      "default", 12 },
	{ 0, NULL,                         NULL,       0 },
};

static const IniKeyDef s_settingIniDefs[] = {
	{ 1, "key_use_location",                 "0",  2 },
	{ 1, "key_disclose_online_id_ask_again", "0",  2 },
	{ 1, "key_disclose_online_id",           "0",  2 },
	{ 1, "key_send_receive_periodically",    "0",  2 },
	{ 2, "key_distance_type",                "0", 11 },
	{ 1, "key_auto_measurement",             "0",  2 },
	{ 1, "key_item_download_played_only",    "0",  2 },
	{ 3, "key_enable_date_auto_measurement", "0", 21 },
	{ 3, "key_enable_date_auto_update",      "0", 21 },
	{ 0, NULL,                               NULL, 0 },
};

static inline void closeIniProcessor(IniFileProcessor &ini, const char *mode)
{
	if (sce_paf_strcmp("rw", mode) == 0) {
		if (powerLock() != 0)
			return;
		ini.flush();
		if (powerUnlock() != 0)
			return;
	}
	ini.close();
	ini.terminate();
}

static inline void formatVersionString(paf::string *outStr)
{
	char buf[33] = { 0 };
	sce_paf_snprintf(buf, sizeof(buf), "%08d:%08d:%08d", 0, 1, 0);
	outStr->assign(buf, sce_paf_strlen(buf));
}

} /* namespace */

/* 0x8100375c */
IniFileManager::IniFileManager()
	: m_jobQueue(NULL)
	, m_systemIni(NULL)
	, m_settingIni(NULL)
{
}

/* 0x81003772 */
void IniFileManager::ReleaseInstance()
{
}

/* 0x81003774 */
void IniFileManager::Dispose()
{
	if (s_instance == NULL)
		return;

	if (m_jobQueue != NULL) {
		if (m_jobQueue->NumItems() != 0) {
			m_jobQueue->CancelAllItems();
			m_jobQueue->WaitEmpty();
		}
		delete m_jobQueue;
	}
	m_jobQueue = NULL;

	if (m_systemIni != NULL) {
		m_systemIni->Finalize();
		delete m_systemIni;
		m_systemIni = NULL;
	}

	if (m_settingIni != NULL) {
		m_settingIni->Finalize();
		delete m_settingIni;
		m_settingIni = NULL;
	}
}

/* 0x810037dc / 0x81003804 */
IniFileManager::~IniFileManager()
{
	Dispose();
	s_instance = NULL;
}

/* 0x81003830 */
int IniFileManager::Initialize(paf::memory::HeapAllocator *heap, bool useJobQueue)
{
	if (heap == NULL)
		return NEAR_INI_ERROR_INVALID_ARG;

	if (m_systemIni != NULL) {
		m_systemIni->Finalize();
		delete m_systemIni;
	}
	if (m_settingIni != NULL) {
		m_settingIni->Finalize();
		delete m_settingIni;
	}

	int validFiles = 0;
	bool recreated = false;
	int missingKeys = 0;

	m_systemIni = new PreservationIniFile("near_system.ini");
	if (m_systemIni == NULL)
		return NEAR_INI_ERROR_OUT_OF_MEMORY;

	int ret;
	if (!DebugFlags::GetInstance()->IsDebugMode())
		ret = m_systemIni->Initialize(s_systemIniDefs, heap);
	else
		ret = m_systemIni->Initialize(s_systemIniDebugDefs, heap);
	if (ret != 0)
		return ret;

	m_systemIni->Load(&validFiles, &recreated, &missingKeys);

	m_settingIni = new PreservationIniFile("near_setting.ini");
	if (m_settingIni == NULL)
		return NEAR_INI_ERROR_OUT_OF_MEMORY;

	ret = m_settingIni->Initialize(s_settingIniDefs, heap);
	if (ret != 0)
		return ret;

	validFiles = 0;
	recreated = false;
	missingKeys = 0;
	m_settingIni->Load(&validFiles, &recreated, &missingKeys);

	if (useJobQueue) {
		paf::job::JobQueue::Option opt;
		opt.priority = 0x10000101;
		opt.stackSize = 0x4000;
		opt.numThreads = 1;
		m_jobQueue = new paf::job::JobQueue("SceNearIniFileAccessJobQueue", &opt);
		if (m_jobQueue == NULL)
			return NEAR_INI_ERROR_OUT_OF_MEMORY;
	}

	return 0;
}

/* 0x810039a6 */
void IniFileManager::Finalize()
{
	Dispose();
}

/* 0x810039b0 */
int IniFileManager::EnqueueJob(paf::common::SharedPtr<paf::job::JobItem> &job)
{
	if (job.get() == NULL)
		return NEAR_INI_ERROR_GENERAL;
	m_jobQueue->Enqueue(job);
	return 0;
}

/* 0x810039ca */
int IniFileManager::CancelJob(paf::common::SharedPtr<paf::job::JobItem> &job)
{
	if (job.get() != NULL)
		job->Cancel();
	return 0;
}

/* 0x810039dc */
PreservationIniFile::PreservationIniFile(const char *fileName)
	: m_fileName(fileName)
	, m_filePath()
	, m_mutex((paf::string("SceNearIniFileMutex") + fileName).c_str(), 0)
	, m_checksumBuf(NULL)
	, m_versionBuf(NULL)
	, m_bodySizeBuf(NULL)
	, m_defaultMap()
	, m_currentMap()
	, m_dirtyKeys()
	, m_iniConfig()
	, m_heap(NULL)
	, m_allocOps(NULL)
{
	if (m_fileName.size() != 0) {
		m_defaultMap.clear();
		m_currentMap.clear();

		paf::string mountPoint;
		int ret = AppDataMount::GetInstance()->GetMountPoint(&mountPoint);
		if (ret != 0)
			sce_paf_printf_dummy();
		m_filePath = mountPoint.c_str();
		m_filePath.append(m_fileName);
	}
}

/* 0x81003cae */
__attribute__((noinline))
int PreservationIniFile::disposeLocked()
{
	m_mutex.Lock();
	if (m_fileName.size() != 0) {
		m_defaultMap.clear();
		m_currentMap.clear();

		if (m_checksumBuf != NULL)
			delete[] m_checksumBuf;
		m_checksumBuf = NULL;
		if (m_versionBuf != NULL)
			delete[] m_versionBuf;
		m_versionBuf = NULL;
		if (m_bodySizeBuf != NULL)
			delete[] m_bodySizeBuf;
		m_bodySizeBuf = NULL;

		if (m_allocOps != NULL)
			delete m_allocOps;
		m_heap = NULL;
		m_allocOps = NULL;

		m_fileName.clear();
	}
	m_mutex.Unlock();
	return 0;
}

/* 0x81003d26 / 0x81003df6 */
PreservationIniFile::~PreservationIniFile()
{
	disposeLocked();
}

/* 0x81003e06 */
int PreservationIniFile::Initialize(const IniKeyDef *defs, paf::memory::HeapAllocator *heap)
{
	m_mutex.Lock();
	m_heap = heap;

	m_allocOps = new IniAllocatorOps;
	if (m_allocOps == NULL) {
		m_mutex.Unlock();
		return NEAR_INI_ERROR_OUT_OF_MEMORY;
	}

	m_allocOps->alloc = allocCallback;
	m_allocOps->free = freeCallback;
	m_iniConfig.ops = m_allocOps;
	m_iniConfig.context = this;
	m_iniConfig.poolSize = 20460;

	if (defs == NULL) {
		m_mutex.Unlock();
		return NEAR_INI_ERROR_INVALID_ARG;
	}

	paf::vector<IniKeySpec> specs;
	for (const IniKeyDef *d = defs; d->type != 0; ++d) {
		IniKeySpec spec;
		spec.type = d->type;
		spec.key = d->key;
		spec.defaultValue = d->defaultValue;
		spec.maxLen = d->maxLen;
		specs.push_back(spec);
	}

	if (specs.size() == 0) {
		m_mutex.Unlock();
		return NEAR_INI_ERROR_INVALID_ARG;
	}

	m_defaultMap.clear();
	m_currentMap.clear();
	m_dirtyKeys.clear();

	for (paf::vector<IniKeySpec>::iterator it = specs.begin(); it != specs.end(); ++it) {
		IniKeyEntry entry;
		entry.type = it->type;
		entry.value = it->defaultValue;
		entry.maxLen = it->maxLen;

		m_defaultMap.insert(paf::pair<paf::string, IniKeyEntry>(it->key, entry));
		m_currentMap.insert(paf::pair<paf::string, IniKeyEntry>(it->key, entry));
	}

	m_checksumBuf = new char[33];
	if (m_checksumBuf != NULL) {
		m_versionBuf = new char[33];
		if (m_versionBuf != NULL) {
			m_bodySizeBuf = new char[33];
			if (m_bodySizeBuf != NULL) {
				m_mutex.Unlock();
				return 0;
			}
		}
	}

	delete[] m_checksumBuf;
	m_checksumBuf = NULL;
	delete[] m_versionBuf;
	m_versionBuf = NULL;
	delete[] m_bodySizeBuf;
	m_bodySizeBuf = NULL;

	m_mutex.Unlock();
	return NEAR_INI_ERROR_OUT_OF_MEMORY;
}

/* 0x8100417c */
__attribute__((noinline))
int PreservationIniFile::Finalize()
{
	return disposeLocked();
}

/* 0x81004184 */
int PreservationIniFile::resetToDefaults()
{
	m_currentMap.clear();
	m_dirtyKeys.clear();

	for (paf::map<paf::string, IniKeyEntry>::iterator it = m_defaultMap.begin();
	     it != m_defaultMap.end(); ++it) {
		m_currentMap.insert(paf::pair<paf::string, IniKeyEntry>(it->first, it->second));
		m_dirtyKeys.push_back(it->first);
	}
	return 0;
}

/* 0x810042e0 */
int PreservationIniFile::buildFilePath(paf::string *outPath, int slot)
{
	*outPath = m_filePath;
	char suffix[16] = { 0 };
	sce_paf_snprintf(suffix, sizeof(suffix), "%d", slot);
	*outPath += suffix;
	return 0;
}

/* 0x810043c4 */
int PreservationIniFile::renameSlot(int srcSlot, int dstSlot)
{
	paf::string srcPath;
	if (buildFilePath(&srcPath, srcSlot) != 0)
		return NEAR_INI_ERROR_GENERAL;

	paf::string dstPath;
	if (buildFilePath(&dstPath, dstSlot) != 0)
		return NEAR_INI_ERROR_GENERAL;

	if (powerLock() != 0)
		return NEAR_INI_ERROR_GENERAL;

	int renameRet = paf::LocalFile::RenameFile(srcPath.c_str(), dstPath.c_str());
	if (powerUnlock() != 0)
		return NEAR_INI_ERROR_GENERAL;

	return (renameRet == 0) ? 0 : NEAR_INI_ERROR_GENERAL;
}

/* 0x8100451e */
int PreservationIniFile::calcBodySize(paf::string *outStr)
{
	SceInt64 totalSize = 0;
	for (paf::map<paf::string, IniKeyEntry>::iterator it = m_currentMap.begin();
	     it != m_currentMap.end(); ++it) {
		totalSize += sce_paf_strlen(it->first.c_str());
		totalSize += sce_paf_strlen(it->second.value.c_str());
	}

	char buf[33] = { 0 };
	sce_paf_snprintf(buf, sizeof(buf), "%020lld", (long long)totalSize);
	outStr->assign(buf, sce_paf_strlen(buf));
	return NEAR_INI_ERROR_GENERAL;
}

/* 0x81004614 */
int PreservationIniFile::calcChecksum(paf::string *outStr)
{
	SceInt64 sum = 0;
	for (paf::map<paf::string, IniKeyEntry>::iterator it = m_currentMap.begin();
	     it != m_currentMap.end(); ++it) {
		SceSize len = sce_paf_strlen(it->second.value.c_str());
		sum += it->second.value.at(len - 1);
	}

	char buf[33] = { 0 };
	sce_paf_snprintf(buf, sizeof(buf), "%020lld", (long long)sum);
	outStr->assign(buf, sce_paf_strlen(buf));
	return NEAR_INI_ERROR_GENERAL;
}

/* 0x81004712 */
int PreservationIniFile::writeMetadata(IniFileProcessor *ini)
{
	int errors = 0;
	paf::string checksumStr;
	calcChecksum(&checksumStr);

	if (powerLock() != 0)
		return NEAR_INI_ERROR_GENERAL;
	int r = ini->set("CHECKSUM", checksumStr.c_str());
	if (powerUnlock() != 0)
		return NEAR_INI_ERROR_GENERAL;
	if (r != 0)
		++errors;

	paf::string versionStr;
	formatVersionString(&versionStr);

	if (powerLock() != 0)
		return NEAR_INI_ERROR_GENERAL;
	r = ini->set("VERSION", versionStr.c_str());
	if (powerUnlock() != 0)
		return NEAR_INI_ERROR_GENERAL;
	if (r != 0)
		++errors;

	paf::string bodySizeStr;
	calcBodySize(&bodySizeStr);

	if (powerLock() != 0)
		return NEAR_INI_ERROR_GENERAL;
	r = ini->set("BODYSIZE", bodySizeStr.c_str());
	if (powerUnlock() != 0)
		return NEAR_INI_ERROR_GENERAL;
	if (r != 0)
		++errors;

	return (errors == 0) ? 0 : NEAR_INI_ERROR_GENERAL;
}

/* 0x8100499c */
int PreservationIniFile::createSlotFile(int slot)
{
	IniFileProcessor ini;
	paf::string path;
	int ret = NEAR_INI_ERROR_GENERAL;

	if (buildFilePath(&path, slot) != 0)
		return NEAR_INI_ERROR_GENERAL;

	if (powerLock() == 0) {
		int initRet = ini.initialize(&m_iniConfig);
		if (powerUnlock() == 0 && initRet == 0 && powerLock() == 0) {
			int createRet = ini.create(path.c_str(), "rw", 0);
			if (powerUnlock() == 0 && createRet == 0 && writeMetadata(&ini) == 0) {
				int errors = 0;
				for (paf::map<paf::string, IniKeyEntry>::iterator it = m_defaultMap.begin();
				     it != m_defaultMap.end(); ++it) {
					if (powerLock() != 0) {
						++errors;
						break;
					}
					int addRet = ini.add(it->first.c_str(), it->second.value.c_str());
					if (powerUnlock() != 0) {
						++errors;
						break;
					}
					if (addRet != 0)
						++errors;
				}
				if (errors == 0)
					ret = 0;
			}
		}
	}

	closeIniProcessor(ini, "rw");
	return ret;
}

/* 0x81004b62 */
int PreservationIniFile::removeSlotFile(int slot)
{
	paf::string path;
	if (buildFilePath(&path, slot) != 0)
		return NEAR_INI_ERROR_GENERAL;

	if (powerLock() != 0)
		return NEAR_INI_ERROR_GENERAL;

	paf::LocalFile::IsFile(path.c_str());
	int ret = (paf::LocalFile::RemoveFile(path.c_str()) == 0) ? 0 : NEAR_INI_ERROR_GENERAL;
	if (powerUnlock() != 0)
		return NEAR_INI_ERROR_GENERAL;

	return ret;
}

/* 0x81004c2c */
int PreservationIniFile::flushDirtyKeys()
{
	if (m_dirtyKeys.size() == 0)
		return 0;

	int ret = 0;
	for (unsigned int slot = 0; slot < 2; ++slot) {
		IniFileProcessor ini;
		paf::string tempPath;
		int err = buildFilePath(&tempPath, 2);
		if (err != 0)
			return err;

		removeSlotFile(2);
		if (renameSlot((int)slot, 2) != 0) {
			err = createSlotFile(2);
			if (err != 0)
				return err;
		}

		if (powerLock() != 0)
			return NEAR_INI_ERROR_GENERAL;
		int initRet = ini.initialize(&m_iniConfig);
		if (powerUnlock() != 0 || initRet != 0)
			return NEAR_INI_ERROR_GENERAL;

		if (buildFilePath(&tempPath, 2) != 0 || ini.open(tempPath.c_str(), "rw", 0) != 0) {
			ini.terminate();
			return NEAR_INI_ERROR_GENERAL;
		}

		for (paf::list<paf::string>::iterator it = m_dirtyKeys.begin();
		     it != m_dirtyKeys.end(); ++it) {
			paf::map<paf::string, IniKeyEntry>::iterator cur = m_currentMap.find(*it);
			if (cur == m_currentMap.end()) {
				if (ret == 0)
					ret = NEAR_INI_ERROR_GENERAL;
			} else {
				int lockRet = powerLock();
				if (lockRet != 0) {
					if (ret == 0)
						ret = lockRet;
				} else {
					int setRet = ini.set(it->c_str(), cur->second.value.c_str());
					int unlockRet = powerUnlock();
					if (unlockRet != 0) {
						if (ret == 0)
							ret = unlockRet;
					} else if (setRet != 0 && ret == 0) {
						ret = setRet;
					}
				}
			}
		}

		int metaRet = writeMetadata(&ini);
		if (metaRet != 0 && ret == 0)
			ret = metaRet;

		closeIniProcessor(ini, "rw");

		int renRet = renameSlot(2, (int)slot);
		if (renRet != 0 && ret == 0)
			ret = renRet;
	}

	m_dirtyKeys.clear();
	return ret;
}

/* 0x81004ec6 */
int PreservationIniFile::calcFileBodySize(int slot, paf::string *outStr, SceSize *outErrorCount)
{
	*outErrorCount = 0;
	IniFileProcessor ini;
	paf::string path;
	int ret = 0;

	if (powerLock() != 0) {
		ret = NEAR_INI_ERROR_GENERAL;
	} else {
		int initRet = ini.initialize(&m_iniConfig);
		if (powerUnlock() != 0 || initRet != 0) {
			ret = NEAR_INI_ERROR_GENERAL;
		} else if (buildFilePath(&path, slot) != 0 || ini.open(path.c_str(), "r", 0) != 0) {
			ini.terminate();
			ret = NEAR_INI_ERROR_GENERAL;
		} else {
			SceInt64 totalSize = 0;
			for (paf::map<paf::string, IniKeyEntry>::iterator it = m_defaultMap.begin();
			     it != m_defaultMap.end(); ++it) {
				char *buf = new char[it->second.maxLen];
				sce_paf_memset(buf, 0, it->second.maxLen);

				if (powerLock() != 0) {
					ret = NEAR_INI_ERROR_GENERAL;
					++(*outErrorCount);
				} else {
					int getRet = ini.get(it->first.c_str(), buf, it->second.maxLen, 0);
					if (powerUnlock() != 0) {
						ret = NEAR_INI_ERROR_GENERAL;
						++(*outErrorCount);
					} else if (getRet != 0) {
						++(*outErrorCount);
					} else if (sce_paf_strlen(buf) != 0) {
						totalSize += sce_paf_strlen(it->first.c_str());
						totalSize += sce_paf_strlen(buf);
					} else {
						ret = NEAR_INI_ERROR_GENERAL;
						++(*outErrorCount);
					}
				}

				if (buf == NULL) {
					ret = NEAR_INI_ERROR_GENERAL;
					++(*outErrorCount);
					break;
				}
				delete[] buf;
			}

			char sizeBuf[33] = { 0 };
			sce_paf_snprintf(sizeBuf, sizeof(sizeBuf), "%020lld", (long long)totalSize);
			outStr->assign(sizeBuf, sce_paf_strlen(sizeBuf));
		}
	}

	closeIniProcessor(ini, "r");
	return ret;
}

/* 0x8100515a */
int PreservationIniFile::calcFileChecksum(int slot, paf::string *outStr, SceSize *outErrorCount)
{
	*outErrorCount = 0;
	IniFileProcessor ini;
	paf::string path;
	int ret = 0;

	if (powerLock() != 0) {
		ret = NEAR_INI_ERROR_GENERAL;
	} else {
		int initRet = ini.initialize(&m_iniConfig);
		if (powerUnlock() != 0 || initRet != 0) {
			ret = NEAR_INI_ERROR_GENERAL;
		} else if (buildFilePath(&path, slot) != 0 || ini.open(path.c_str(), "r", 0) != 0) {
			ini.terminate();
			ret = NEAR_INI_ERROR_GENERAL;
		} else {
			SceInt64 sum = 0;
			for (paf::map<paf::string, IniKeyEntry>::iterator it = m_defaultMap.begin();
			     it != m_defaultMap.end(); ++it) {
				char *buf = new char[it->second.maxLen];

				if (powerLock() != 0) {
					ret = NEAR_INI_ERROR_GENERAL;
				} else {
					int getRet = ini.get(it->first.c_str(), buf, it->second.maxLen, 0);
					if (powerUnlock() != 0) {
						ret = NEAR_INI_ERROR_GENERAL;
					} else if (getRet != 0) {
						++(*outErrorCount);
					} else {
						SceSize len = sce_paf_strlen(buf);
						if (len != 0) {
							sum += buf[len - 1];
						} else {
							ret = NEAR_INI_ERROR_GENERAL;
							++(*outErrorCount);
						}
					}
				}

				if (buf == NULL) {
					ret = NEAR_INI_ERROR_GENERAL;
					++(*outErrorCount);
					break;
				}
				delete[] buf;
			}

			char sumBuf[33] = { 0 };
			sce_paf_snprintf(sumBuf, sizeof(sumBuf), "%020lld", (long long)sum);
			outStr->assign(sumBuf, sce_paf_strlen(sumBuf));
		}
	}

	closeIniProcessor(ini, "r");
	return ret;
}

/* 0x810053be */
int PreservationIniFile::selectValidSlot(SceSize *outSlot, int *outValidFiles)
{
	paf::LocalFileStat stats[2];
	paf::vector<int> validSlots;
	paf::vector<int> existingSlots;

	for (unsigned int slot = 0; slot < 2; ++slot) {
		paf::string path;
		if (buildFilePath(&path, (int)slot) == 0) {
			if (paf::LocalFile::Getstat(path.c_str(), &stats[slot]) == 0) {
				if (stats[slot].st_size > 0)
					existingSlots.push_back((int)slot);
			}
		}
	}

	*outValidFiles = (int)existingSlots.size();
	if (existingSlots.size() == 0)
		return NEAR_INI_ERROR_GENERAL;

	if (m_checksumBuf == NULL || m_versionBuf == NULL || m_bodySizeBuf == NULL)
		return NEAR_INI_ERROR_GENERAL;

	sce_paf_memset(m_checksumBuf, 0, 32);
	sce_paf_memset(m_versionBuf, 0, 32);
	sce_paf_memset(m_bodySizeBuf, 0, 32);

	paf::string expectedVersion;
	formatVersionString(&expectedVersion);

	for (paf::vector<int>::iterator it = existingSlots.begin(); it != existingSlots.end(); ++it) {
		IniFileProcessor ini;
		paf::string path;
		int slot = *it;

		if (powerLock() == 0) {
			int initRet = ini.initialize(&m_iniConfig);
			if (powerUnlock() == 0 && initRet == 0) {
				if (buildFilePath(&path, slot) != 0 || ini.open(path.c_str(), "r", 0) != 0) {
					ini.terminate();
				} else if (powerLock() == 0) {
					int r = ini.get("CHECKSUM", m_checksumBuf, 32, 0);
					if (powerUnlock() == 0 && r == 0) {
						if (ini.get("VERSION", m_versionBuf, 32, 0) == 0)
							ini.get("BODYSIZE", m_bodySizeBuf, 32, 0);
					}
				}
			}
		}

		closeIniProcessor(ini, "r");

		paf::string actualChecksum;
		SceSize checksumErrors = 0;
		if (calcFileChecksum(slot, &actualChecksum, &checksumErrors) != 0)
			continue;

		bool sameVersion = (sce_paf_strcmp(expectedVersion.c_str(),
						   paf::string(m_versionBuf).c_str()) == 0);
		if (sameVersion && checksumErrors != 0) {
			if (sce_paf_strlen(m_checksumBuf) != sce_paf_strlen(actualChecksum.c_str()) ||
			    sce_paf_strcmp(m_checksumBuf, actualChecksum.c_str()) != 0)
				continue;
		} else {
			if (sce_paf_strlen(m_checksumBuf) != sce_paf_strlen(actualChecksum.c_str()) ||
			    sce_paf_strcmp(m_checksumBuf, actualChecksum.c_str()) != 0)
				continue;
		}

		paf::string actualBodySize;
		SceSize bodyErrors = 0;
		if (calcFileBodySize(slot, &actualBodySize, &bodyErrors) != 0)
			continue;

		bool sameVersion2 = (sce_paf_strcmp(expectedVersion.c_str(),
						    paf::string(m_versionBuf).c_str()) == 0);
		if (sameVersion2 && bodyErrors != 0) {
			if (sce_paf_strlen(m_bodySizeBuf) != sce_paf_strlen(actualBodySize.c_str()) ||
			    sce_paf_strcmp(m_bodySizeBuf, actualBodySize.c_str()) != 0)
				continue;
		} else {
			if (sce_paf_strlen(m_bodySizeBuf) != sce_paf_strlen(actualBodySize.c_str()) ||
			    sce_paf_strcmp(m_bodySizeBuf, actualBodySize.c_str()) != 0)
				continue;
		}

		validSlots.push_back(slot);
	}

	if (validSlots.size() == 0)
		return NEAR_INI_ERROR_GENERAL;

	SceSize bestSlot = 0;
	paf::datetime::DateTime latestTime(0, 0, 0, 0, 0, 0, 0);
	paf::vector<int>::iterator it = validSlots.begin();
	if (it != validSlots.end()) {
		bestSlot = (SceSize)*it;
		latestTime = stats[*it].st_mtime;
		++it;
	}
	while (it != validSlots.end()) {
		if (latestTime < stats[*it].st_mtime) {
			latestTime = stats[*it].st_mtime;
			bestSlot = (SceSize)*it;
		}
		++it;
	}

	*outSlot = bestSlot;
	return 0;
}

/* 0x81005c2a */
int PreservationIniFile::loadLocked(int *outValidFiles, bool *outRecreated, int *outMissingKeys)
{
	*outMissingKeys = 0;
	IniFileProcessor ini;
	SceSize chosenSlot = 0;
	*outValidFiles = 0;
	*outRecreated = false;
	paf::string path;

	if (selectValidSlot(&chosenSlot, outValidFiles) != 0) {
		*outRecreated = true;
		for (unsigned int slot = 0; slot < 2; ++slot) {
			resetToDefaults();
			int createRet = createSlotFile((int)slot);
			if (createRet != 0)
				return createRet;
		}
		return flushDirtyKeys();
	}

	m_currentMap.clear();
	m_dirtyKeys.clear();

	int ret = 0;
	if (powerLock() != 0) {
		ret = NEAR_INI_ERROR_GENERAL;
	} else {
		int initRet = ini.initialize(&m_iniConfig);
		if (powerUnlock() != 0 || initRet != 0) {
			ret = NEAR_INI_ERROR_GENERAL;
		} else if (buildFilePath(&path, (int)chosenSlot) != 0 ||
			   ini.open(path.c_str(), "r", 0) != 0) {
			ini.terminate();
			ret = NEAR_INI_ERROR_GENERAL;
		}
	}

	if (ret != 0)
		return ret;

	for (paf::map<paf::string, IniKeyEntry>::iterator it = m_defaultMap.begin();
	     it != m_defaultMap.end(); ++it) {
		char *buf = new char[it->second.maxLen];
		if (buf == NULL) {
			ret = NEAR_INI_ERROR_OUT_OF_MEMORY;
			break;
		}

		ret = powerLock();
		if (ret != 0) {
			delete[] buf;
			break;
		}

		int getRet = ini.get(it->first.c_str(), buf, it->second.maxLen, 0);
		ret = powerUnlock();
		if (ret != 0) {
			delete[] buf;
			break;
		}

		if (getRet != 0 || sce_paf_strlen(buf) == 0) {
			++(*outMissingKeys);
			IniKeyEntry defEntry;
			defEntry.type = it->second.type;
			defEntry.value = it->second.value;
			defEntry.maxLen = it->second.maxLen;
			m_currentMap.insert(paf::pair<paf::string, IniKeyEntry>(it->first, defEntry));

			paf::list<paf::string>::iterator dit = m_dirtyKeys.begin();
			while (dit != m_dirtyKeys.end()) {
				paf::string existing(dit->c_str());
				if (sce_paf_strcmp(it->first.c_str(), existing.c_str()) == 0)
					break;
				++dit;
			}
			if (dit == m_dirtyKeys.end())
				m_dirtyKeys.push_back(it->first);
		} else {
			IniKeyEntry loadedEntry;
			loadedEntry.type = it->second.type;
			loadedEntry.value.assign(buf, sce_paf_strlen(buf));
			loadedEntry.maxLen = it->second.maxLen;
			m_currentMap.insert(paf::pair<paf::string, IniKeyEntry>(it->first, loadedEntry));
		}

		delete[] buf;
	}

	closeIniProcessor(ini, "r");
	return ret;
}

/* 0x810060ec */
__attribute__((noinline))
int PreservationIniFile::Load(int *outValidFiles, bool *outRecreated, int *outMissingKeys)
{
	m_mutex.Lock();
	int ret = loadLocked(outValidFiles, outRecreated, outMissingKeys);
	m_mutex.Unlock();
	return ret;
}

/* 0x8100611c */
int PreservationIniFile::GetInt(const char *key, int *outVal)
{
	m_mutex.Lock();
	int ret;
	{
		paf::string valStr;
		{
			paf::string keyStr(key);
			paf::map<paf::string, IniKeyEntry>::iterator it = m_currentMap.find(keyStr);
			if (it == m_currentMap.end()) {
				paf::map<paf::string, IniKeyEntry>::iterator defIt = m_defaultMap.find(keyStr);
				if (defIt == m_currentMap.end())
					valStr = defIt->second.value;
				ret = NEAR_INI_ERROR_GENERAL;
			} else {
				valStr = it->second.value;
				ret = 0;
			}
		}
		if (ret == 0)
			*outVal = sce_paf_atoi(valStr.c_str());
	}
	m_mutex.Unlock();
	return ret;
}

/* 0x81006234 */
int PreservationIniFile::GetString(const char *key, paf::string *outVal)
{
	m_mutex.Lock();
	int ret;
	{
		paf::string keyStr(key);
		paf::map<paf::string, IniKeyEntry>::iterator it = m_currentMap.find(keyStr);
		if (it == m_currentMap.end()) {
			paf::map<paf::string, IniKeyEntry>::iterator defIt = m_defaultMap.find(keyStr);
			if (defIt == m_currentMap.end())
				*outVal = defIt->second.value;
			ret = NEAR_INI_ERROR_GENERAL;
		} else {
			*outVal = it->second.value;
			ret = 0;
		}
	}
	m_mutex.Unlock();
	return ret;
}

/* 0x81006302 */
void *PreservationIniFile::allocCallback(SceSize size, void *context)
{
	if (context != NULL)
		return static_cast<PreservationIniFile *>(context)->m_heap->sce_paf_malloc(size);
	return NULL;
}

/* 0x81006318 */
void PreservationIniFile::freeCallback(void *ptr, void *context)
{
	if (context != NULL)
		static_cast<PreservationIniFile *>(context)->m_heap->sce_paf_free(ptr);
}

} /* namespace near_common */

