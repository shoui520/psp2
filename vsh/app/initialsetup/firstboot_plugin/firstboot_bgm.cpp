/*
 * SceFirstBootBgm: plays and fades out the first-boot background music via the shell BGM
 * player IPC client on a dedicated PAF job queue.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <kernel/iofilemgr.h>
#include <std/new>
#include <std/stdio.h>
#include <std/string.h>
#include <common/shared_ptr.h>
#include <job/job.h>
#include <thread/thread.h>
#include "../initialsetup_plugin/initialsetup_plugin.h"

using namespace paf;

/* BGM IPC client helpers (0x8103b67c..0x8103baa6) */
struct BgmPlayerStatus {
	uint8_t reserved[0x34];
	int32_t volume;
	uint8_t tail[0x08];
};

struct BgmPlayerEvent {
	int32_t type;
	int32_t result;
};

struct BgmPlayerOpenParam {
	int32_t loopCount;
	int32_t reserved[3];
};

int32_t bgmPlayerInit(uint8_t mode);
int32_t bgmPlayerTerm();
int32_t bgmPlayerControl(uint8_t cmd, int32_t arg);
int32_t bgmPlayerGetStatus(BgmPlayerStatus *status);
int32_t bgmPlayerSetVolume(uint32_t volume);
int32_t bgmPlayerSetFile(const char *path, const BgmPlayerOpenParam *param, uint16_t flags);
int32_t bgmPlayerGetEvent(BgmPlayerEvent *event);

class FirstBootBgmJob : public job::JobItem {
public:
	explicit FirstBootBgmJob(SceFirstBootBgm *owner)
		: JobItem("SceFirstBootBgm", NULL), m_mode(0), m_owner(owner)
	{
	}
	virtual ~FirstBootBgmJob();
	virtual int Run();
	virtual void Finish(int result);
	int32_t FadeOut();
	int32_t OpenFile(const char *path);

private:
	int32_t m_mode;
	SceFirstBootBgm *m_owner;
};

FirstBootBgmJob::~FirstBootBgmJob()
{
}

int32_t FirstBootBgmJob::FadeOut()
{
	BgmPlayerStatus status;

	thread::Sleep(500);
	sce_paf_memset(&status, 0, sizeof(status));
	int32_t ret = bgmPlayerGetStatus(&status);
	if (ret != 0) {
		sce_paf_printf_dummy();
		return ret;
	}

	int32_t origVol = status.volume;
	float elapsed = 0.0f;
	float origVolF = static_cast<float>(origVol);
	do {
		float ratio = (2000.0f - elapsed) / 2000.0f;
		int32_t vol = static_cast<int32_t>(ratio * ratio * origVolF);
		if (bgmPlayerSetVolume(static_cast<uint32_t>(vol)) != 0)
			sce_paf_printf_dummy();
		thread::Sleep(50);
		elapsed += 50.0f;
	} while (elapsed <= 2000.0f);

	int32_t stopRet = bgmPlayerControl(2, 0);
	if (stopRet != 0)
		sce_paf_printf_dummy();

	thread::Sleep(50);
	bgmPlayerSetVolume(static_cast<uint32_t>(origVol));
	thread::Sleep(50);
	return stopRet;
}

int32_t FirstBootBgmJob::OpenFile(const char *path)
{
	BgmPlayerOpenParam openParam;
	char pathBuf[0x401];
	BgmPlayerEvent ev;

	sce_paf_memset(&openParam, 0, sizeof(openParam));
	openParam.loopCount = 0x7FFFFFFF;
	sce_paf_memset(pathBuf, 0, sizeof(pathBuf));
	sce_paf_strncpy(pathBuf, path, 0x400);

	int32_t ret = bgmPlayerSetFile(pathBuf, &openParam, 1);
	if (ret != 0) {
		sce_paf_printf_dummy();
		return ret;
	}

	int32_t retry = 0;
	for (;;) {
		int32_t evRet = bgmPlayerGetEvent(&ev);
		if (evRet != 0) {
			sce_paf_printf_dummy();
			return evRet;
		}
		if (ev.type == 0x20001) {
			if (ev.result != 0)
				sce_paf_printf_dummy();
			return ev.result;
		}
		if (retry++ >= 10) {
			sce_paf_printf_dummy();
			return -1;
		}
		thread::Sleep(100);
	}
}

#pragma control %push autoinlinesize=0
int FirstBootBgmJob::Run()
{
	const char *path = NULL;
	SceIoStat statPd0;
	SceIoStat statVs0;

	if (m_mode == 0) {
		if (sceIoGetstat("pd0:data/systembgm/initialsetup.at9", &statPd0) == 0) {
			path = "pd0:data/systembgm/initialsetup.at9";
		} else if (sceIoGetstat("vs0:vsh/initialsetup/bgm01.at9", &statVs0) == 0) {
			path = "vs0:vsh/initialsetup/bgm01.at9";
		} else {
			sce_paf_printf_dummy();
			return -1;
		}
	} else {
		sce_paf_printf_dummy();
		return -1;
	}

	if (path == NULL)
		return -1;

	int32_t ret = bgmPlayerInit(0);
	if (ret != 0) {
		sce_paf_printf_dummy();
		return ret;
	}

	ret = OpenFile(path);
	if (ret == 0) {
		ret = bgmPlayerControl(0, 0);
		if (ret != 0) {
			sce_paf_printf_dummy();
		} else {
			do {
				thread::Sleep(100);
			} while (!IsCanceled());
			ret = FadeOut();
		}
	}
	bgmPlayerTerm();
	return ret;
}
#pragma control %pop autoinlinesize

void FirstBootBgmJob::Finish(int result)
{
	(void)result;
	if (m_owner->m_callback != NULL)
		m_owner->m_callback(12, m_owner->m_userdata);
}

SceFirstBootBgm::SceFirstBootBgm()
	: m_callback(NULL), m_userdata(NULL), m_queue(NULL)
{
	job::JobQueue::Option opt;
	opt.numThreads = 1;
	opt.priority = 0x10000104;
	opt.stackSize = 0x4000;
	m_queue = new job::JobQueue("SceFirstBootBgm", &opt);
}

SceFirstBootBgm::~SceFirstBootBgm()
{
	if (m_queue != NULL)
		delete m_queue;
}

void SceFirstBootBgm::Play()
{
	common::SharedPtr<job::JobItem> item(new FirstBootBgmJob(this));
	m_queue->Enqueue(item);
}

void SceFirstBootBgm::Stop()
{
	if (m_queue != NULL)
		m_queue->CancelAllItems();
}
