/*
 * Background gift downloader state store (NPXS10025 0x81000000..0x810003a4).
 * Wraps NearCore gift download sessions behind SceNearBGGiftDownloaderMutex.
 */
#include "auto_checkin.h"
#include "../core/near_core.h"

#include <thread/thread.h>

struct NearBgGiftDownloadState {
	void *session;
	bool completed;
	int error;
};

static NearBgGiftDownloadState *s_state = NULL;
static paf::thread::Mutex s_mutex("SceNearBGGiftDownloaderMutex", 0);

/* 0x81000000 */
bool nearBgGiftDownloadInit()
{
	if (s_state != NULL)
		return false;

	s_mutex.Lock();
	NearBgGiftDownloadState *state = new NearBgGiftDownloadState();
	if (state != NULL) {
		state->session = NULL;
		state->completed = false;
		state->error = 0;
	}
	s_state = state;
	s_mutex.Unlock();
	return state != NULL;
}

/* 0x81000056 */
bool nearBgGiftDownloadTerm()
{
	if (s_state == NULL)
		return false;

	s_mutex.Lock();
	if (s_state != NULL)
		delete s_state;
	s_state = NULL;
	s_mutex.Unlock();
	return true;
}

/* 0x8100009c */
int nearBgGiftDownloadStart(const NearGiftDownloadParam &param)
{
	NearCore *core = NearCore::GetInstance();
	if (core == NULL)
		return NEAR_AUTO_CHECKIN_ERR_ALREADY_RUNNING;
	if (s_state == NULL)
		return NEAR_AUTO_CHECKIN_ERR_ALREADY_RUNNING;

	s_mutex.Lock();
	int ret = core->OpenGiftDownloadSession(&s_state->session);
	if (ret != 0) {
		s_mutex.Unlock();
		return ret;
	}
	s_mutex.Unlock();

	NearGiftDownloadParam copy;
	copy.ownerJid = param.ownerJid;
	copy.slot = param.slot;
	copy.npCommId = param.npCommId;
	copy.giftId = param.giftId;

	ret = core->DownloadGift(&s_state->session, copy);

	s_mutex.Lock();
	int closeRet = core->CloseGiftDownloadSession(&s_state->session);
	if (ret == 0)
		ret = closeRet;
	s_mutex.Unlock();
	return ret;
}

/* 0x810001d6 */
int nearBgGiftDownloadRun(const NearGiftDownloadParam &param)
{
	return nearBgGiftDownloadStart(param);
}

/* 0x810001de */
int nearBgGiftDownloadSetError(int error)
{
	if (s_state == NULL)
		return error;

	if (s_state->completed) {
		s_state->error = NEAR_AUTO_CHECKIN_ERR_ALREADY_RUNNING;
		return NEAR_AUTO_CHECKIN_ERR_ALREADY_RUNNING;
	}

	s_mutex.Lock();
	s_state->completed = true;
	s_state->error = error;
	s_mutex.Unlock();
	return 0;
}

/* 0x81000226 */
int nearGetItemDownloadStatus(NearItemDownloadStatus *outStatus)
{
	s_mutex.Lock();
	if (s_state == NULL || NearCore::GetInstance() == NULL) {
		outStatus->inProgress = false;
		outStatus->progress = -1;
		outStatus->error = 0;
		s_mutex.Unlock();
		return NEAR_AUTO_CHECKIN_ERR_ALREADY_RUNNING;
	}

	if (s_state->completed) {
		outStatus->inProgress = true;
		int err = s_state->error;
		outStatus->progress = (err == 0) ? 100 : 0;
		outStatus->error = err;
		s_mutex.Unlock();
		return 0;
	}

	NearGiftDownloadProgress prog;
	prog.downloaded = 0;
	prog.total = 0;
	int ret = NearCore::GetInstance()->GetGiftDownloadProgress(&s_state->session, &prog);
	if (ret != 0) {
		outStatus->inProgress = false;
		outStatus->progress = -1;
		outStatus->error = 0;
		s_mutex.Unlock();
		return 0;
	}

	int pct = 0;
	if (prog.total != 0)
		pct = (int)(((float)prog.downloaded * 100.0f) / (float)prog.total);
	if (pct < 0)
		pct = 0;
	else if (pct > 100)
		pct = 100;

	outStatus->progress = pct;
	outStatus->inProgress = false;
	outStatus->error = 0;
	s_mutex.Unlock();
	return 0;
}

/* 0x81000342 */
void nearCancelItemDownload()
{
	s_mutex.Lock();
	if (s_state != NULL && !s_state->completed) {
		NearCore *core = NearCore::GetInstance();
		if (core != NULL)
			core->CancelGiftDownload(&s_state->session);
	}
	s_mutex.Unlock();
}
