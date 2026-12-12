/*
 * The music path conversion and the cleanup job ("SceAvchCleanupJob"): every few days the
 * job walks the content root and removes the partial files (".part") and the other files
 * that are older than three days and that no folder handler keeps, then the directories it
 * emptied. Its progress is saved through HostAvchCleanupParam ("CleanupContextData").
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <std/string>
#include <dir/dir.h>
#include <common/path.h>
#include <rtc.h>
#include <libkernel/libkernel.h>
#include <sysmodule/sysmodule.h>
#include <sysmodule/sysmodule_ids.h>
#include "avch_internal.h"
#include "../../../../../shell/console_info/console_info.h"

/* the cleanup context's magic ("50") */
#define HOST_AVCH_CLEANUP_MAGIC		0x3035
/* the size of the saved cleanup context */
#define HOST_AVCH_CLEANUP_DATA_SIZE	1024
/* where the checksum sits in the saved context */
#define HOST_AVCH_CLEANUP_CHECKSUM_POS	1020
/* how old a file is before the job removes it, and how often the job runs: 3 days in us */
#define HOST_AVCH_CLEANUP_PERIOD	259200000000ULL
/* the sleep between two steps of the walk, in us */
#define HOST_AVCH_CLEANUP_STEP_SLEEP	3000
/* the directories visited between two saves of the context */
#define HOST_AVCH_CLEANUP_SAVE_INTERVAL	10

/* the music directory on ux0: and the device that maps it */
#define AVCH_MUSIC_DIR			"ux0:/music/"
#define AVCH_MUSIC_DEVICE		"music0:/"

/* the nesting of the directories the walk is in; the job goes as deep as its mode says */
static int s_cleanupDepth = 1;
/* the directories visited since the context was saved */
static int s_cleanupDirCount;

/* moves path from ux0:/music/ to music0:/ (to 1: back); -1 when it is in neither */
int avchConvertMusicPath(paf::string *path, int to)
{
	const char *dst = AVCH_MUSIC_DEVICE;
	const char *src = AVCH_MUSIC_DIR;

	if (to == 1) {
		dst = AVCH_MUSIC_DIR;
		src = AVCH_MUSIC_DEVICE;
	}

	paf::string orig(*path);
	int ret = 0;

	if (orig.find(dst) != 0) {
		if (orig.find(src) == 0) {
			path->clear();
			path->assign(dst);
			path->append(orig.substr(sce_paf_strlen(src), paf::string::npos));
		} else {
			ret = -1;
		}
	}
	return ret;
}

int avchToMusicDevicePath(paf::string *path)
{
	return avchConvertMusicPath(path, 2);
}

/* the XOR of the saved context's little-endian words up to the checksum */
/* the little-endian word at pos */
static inline SceUInt32 avchCleanupWord(HostAvchSerialBuffer &data, SceUInt32 pos)
{
	SceUInt32 word = data.at(pos + 2) << 16;

	word |= data.at(pos + 3) << 24;
	word |= data.at(pos);
	word |= data.at(pos + 1) << 8;
	return word;
}

static inline SceUInt32 avchCleanupChecksum(HostAvchSerialBuffer &data)
{
	SceUInt32 checksum = avchCleanupWord(data, 0);

	for (SceUInt32 pos = 4; pos < HOST_AVCH_CLEANUP_CHECKSUM_POS; pos += 4)
		checksum ^= avchCleanupWord(data, pos);
	return checksum;
}

int HostAvchCleanupJob::loadContext(HostAvchCleanupContext *context)
{
	HostAvchSerialBuffer data;

	data.reserve(HOST_AVCH_CLEANUP_DATA_SIZE);
	data.resize(HOST_AVCH_CLEANUP_DATA_SIZE);
	sce_paf_memcpy(&data.at(0), m_param.m_contextData, HOST_AVCH_CLEANUP_DATA_SIZE);
	sce_paf_memcpy(&context->m_magic, &data.at(0), sizeof(context->m_magic));
	sce_paf_memcpy(&context->m_resume, &data.at(2), sizeof(context->m_resume));
	sce_paf_memcpy(&context->m_tick, &data.at(6), sizeof(context->m_tick));
	sce_paf_memcpy(context->m_mid, &data.at(14), sizeof(context->m_mid));
	sce_paf_memcpy(context->m_lastName, &data.at(47), sizeof(context->m_lastName));
	sce_paf_memcpy(&context->m_checksum, &data.at(HOST_AVCH_CLEANUP_CHECKSUM_POS),
		       sizeof(context->m_checksum));

	SceUInt32 checksum = avchCleanupChecksum(data);

	if (context->m_magic == HOST_AVCH_CLEANUP_MAGIC && context->m_checksum == checksum &&
	    sce_paf_strcmp(context->m_mid, m_mid.c_str()) == 0)
		return 0;
	context->m_tick = 0;
	context->m_resume = 0;
	return SCE_AVCH_ERROR_INVALID_CONTENT;
}

void HostAvchCleanupJob::saveContext(HostAvchCleanupContext *context, bool reset)
{
	HostAvchSerialBuffer data;

	data.reserve(HOST_AVCH_CLEANUP_DATA_SIZE);
	data.resize(HOST_AVCH_CLEANUP_DATA_SIZE);
	if (!reset) {
		context->m_magic = HOST_AVCH_CLEANUP_MAGIC;
		if (m_mid.size() != 0)
			sce_paf_strncpy(context->m_mid, m_mid.c_str(), sizeof(context->m_mid));
	}
	sce_paf_memcpy(&data.at(0), &context->m_magic, sizeof(context->m_magic));
	sce_paf_memcpy(&data.at(2), &context->m_resume, sizeof(context->m_resume));
	sce_paf_memcpy(&data.at(6), &context->m_tick, sizeof(context->m_tick));
	sce_paf_memcpy(&data.at(14), context->m_mid, sizeof(context->m_mid));
	sce_paf_memcpy(&data.at(47), context->m_lastName, sizeof(context->m_lastName));

	SceUInt32 checksum = avchCleanupChecksum(data);

	sce_paf_memcpy(&data.at(HOST_AVCH_CLEANUP_CHECKSUM_POS), &checksum, sizeof(checksum));
	if (m_param.m_saveCb != NULL)
		m_param.m_saveCb(&data.at(0), m_param.m_saveArg);
}

bool HostAvchCleanupJob::isExpired(const paf::string &path)
{
	bool expired = false;
	paf::string base;
	paf::string ext;
	SceIoStat stat;

	if (sceIoGetstat(path.c_str(), &stat) == 0) {
		SceDateTime time = stat.st_ctime;
		bool old;

		if (sceRtcCheckValid(&time) != 0) {
			old = false;
		} else {
			SceRtcTick tick;

			sceRtcGetTick(&time, &tick);

			SceUInt64 age = m_startTick - tick.tick;

			if (m_startTick < tick.tick)
				age = 0;
			old = age > HOST_AVCH_CLEANUP_PERIOD;
		}
		paf::common::path::SplitExt(path, base, ext);
		if (ext == ".part") {
			if (old)
				expired = true;
		} else if (!g_avContentHandler->isRegisteredPath(path) && old) {
			expired = true;
		}
	}
	return expired;
}

int HostAvchCleanupJob::cleanupDir(const HostAvchCleanupContext *context, const paf::string &dir,
				   int resume)
{
	paf::Dir handle;
	paf::DirEnt entry;

	if (handle.Open(dir.c_str()) != 0)
		return 1;

	SceUInt32 removable = 0;
	SceUInt32 fileCount = 0;

	int readResult = 0;
	if (resume == 1) {
		do
			paf::thread::Sleep(HOST_AVCH_CLEANUP_STEP_SLEEP);
		while (handle.Read(&entry) == 0 &&
		       sce_paf_strncmp(entry.name.c_str(), context->m_lastName,
				       HOST_AVCH_CLEANUP_DATA_SIZE) != 0);
	} else {
		readResult = handle.Read(&entry);
	}
	while (readResult == 0) {
		paf::thread::Sleep(HOST_AVCH_CLEANUP_STEP_SLEEP);
		if (entry.type == paf::DirEnt::Type_Dir) {
			if (s_cleanupDepth <= m_mode) {
				if (s_cleanupDirCount == HOST_AVCH_CLEANUP_SAVE_INTERVAL) {
					SceRtcTick tick;

					s_cleanupDirCount = 0;
					if (sceRtcGetCurrentTick(&tick) == 0)
						m_startTick = tick.tick;

					HostAvchCleanupContext saved;

					saved.m_resume = 1;
					saved.m_tick = m_startTick;
					sce_paf_strncpy(saved.m_lastName, entry.name.c_str(),
							sizeof(saved.m_lastName));
					saveContext(&saved, false);
				}
				s_cleanupDepth++;
				cleanupDir(context, paf::common::path::Join(dir, entry.name), 0);
				s_cleanupDepth--;
				s_cleanupDirCount++;
			}
		} else {
			paf::string path;

			path = paf::common::path::Join(dir, entry.name);
			if (g_avContentHandler->isCompanionFile(path) == 1) {
				removable++;
			} else if (isExpired(path)) {
				sceClibPrintf("AVCH Cleanup: Deleting: \"%s\" !! \n", entry.name.c_str());

				paf::string target(path.c_str());

				g_avContentHandler->removeCompanionFiles(target);
				paf::thread::Sleep(HOST_AVCH_CLEANUP_STEP_SLEEP);
				paf::Dir::Remove(target.c_str());
				paf::thread::Sleep(HOST_AVCH_CLEANUP_STEP_SLEEP);
				removable++;
			}
			fileCount++;
		}
		readResult = handle.Read(&entry);
	}
	handle.Close();
	if (fileCount == removable && !(dir == m_dir)) {
		sceClibPrintf("AVCH Cleanup: Deleting the entire directory: \"%s\" \n", dir.c_str());
		paf::Dir::Remove(dir.c_str());
		paf::thread::Sleep(HOST_AVCH_CLEANUP_STEP_SLEEP);
	}
	return 0;
}

HostAvchCleanupJob::HostAvchCleanupJob(int contentType, const HostAvchCleanupParam *param,
				       int mode)
	: paf::job::JobItem("SceAvchCleanupJob", NULL),
	  m_contentType(contentType),
	  m_mode(mode),
	  m_param(*param)
{
	SceRtcTick tick;

	if (sceRtcGetCurrentTick(&tick) == 0)
		m_startTick = tick.tick;
	if (m_mode == 0) {
		switch (contentType) {
		case 1:
			m_mode = 6;
			break;
		case 2:
		case 3:
			m_mode = 7;
			break;
		}
	}

	bool loaded = false;
	bool wasLoaded = false;

	if (sceSysmoduleIsLoadedInternal(SCE_SYSMODULE_INTERNAL_INI_FILE_PROCESSOR) != 0) {
		if (sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_INI_FILE_PROCESSOR) == 0)
			loaded = true;
	} else {
		wasLoaded = true;
	}
	if (loaded || wasLoaded) {
		ShellActivationInfo info;

		if (shellActivationRead(&info, NULL) == 0)
			m_mid = info.mid;
	}
	if (loaded)
		sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_INI_FILE_PROCESSOR);
}

HostAvchCleanupJob::~HostAvchCleanupJob()
{
}

void HostAvchCleanupJob::Cancel()
{
}

/* saves an empty context: the next run starts over */
inline void HostAvchCleanupJob::resetContext()
{
	HostAvchCleanupContext context;

	saveContext(&context, true);
}

int HostAvchCleanupJob::Run()
{
	SceRtcTick tick;
	SceDateTime time;

	sceRtcSetTick(&time, (const SceRtcTick *)&m_startTick);
	if (time.year == 2000 && time.month == 1 && time.day == 1) {
		sceClibPrintf("AVCH Cleanup: Reset CleanupContextData. \n");
		resetContext();
		return 0;
	}
	if (time.year == 2099 && time.month == 12 && time.day == 31) {
		sceClibPrintf("AVCH Cleanup: Cleanup dose not run anymore. \n");

		HostAvchCleanupContext context;

		context.m_tick = m_startTick;
		context.m_resume = 0;
		sce_paf_memcpy(context.m_lastName, "NA", 3);
		saveContext(&context, false);
		return 0;
	}
	switch (m_contentType) {
	case 1:
		m_dir = "ux0:/picture/ALL";
		break;
	case 2:
		m_dir = AVCH_MUSIC_DIR;
		break;
	case 3:
		m_dir = "ux0:/video/";
		break;
	default:
		return SCE_AVCH_ERROR_NOT_SUPPORTED;
	}

	HostAvchCleanupContext context;
	int ret = loadContext(&context);

	if (ret == 0) {
		SceUInt64 elapsed = m_startTick - context.m_tick;
		SceRtcTick lastTick;
		SceDateTime last;

		lastTick.tick = context.m_tick;
		if (m_startTick < context.m_tick)
			elapsed = 0;
		sceRtcSetTick(&last, &lastTick);
		if (last.year == 2099 && last.month == 12 && last.day == 31)
			return 0;
		if (elapsed >= HOST_AVCH_CLEANUP_PERIOD)
			context.m_resume = 0;
		else if (context.m_resume != 1)
			return 0;
	}
	paf::thread::Sleep(10000);
	if (cleanupDir(&context, m_dir, context.m_resume) == 0) {
		sceClibPrintf("AVCH Cleanup: Saving completed status. \n");
		if (sceRtcGetCurrentTick(&tick) == 0)
			m_startTick = tick.tick;

		HostAvchCleanupContext done;

		done.m_tick = m_startTick;
		done.m_resume = 0;
		sce_paf_memcpy(done.m_lastName, "NA", 3);
		saveContext(&done, false);
	}
	return ret;
}

void HostAvchCleanupJob::Finish(int result)
{
	sceClibPrintf("AVCH Cleanup: CleanupJob Finished. \n");
}

void HostAvchCleanupJob::Start(HostAvchCleanupJob *job)
{
	paf::common::SharedPtr<paf::job::JobItem> item(job);
	paf::job::JobQueue *queue = AvContentHandlerBase::getJobQueue(2);

	if (queue != NULL)
		queue->Enqueue(item);
}
