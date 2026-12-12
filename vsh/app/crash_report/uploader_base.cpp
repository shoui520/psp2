/*
 * uploader_base.cpp: UploaderBase, the shared upload thread, status and progress of both uploaders.
 */
#include "corefile_uploader.h"

#include <datetime/datetime.h>

using namespace paf;

/* UploaderThread */

UploaderThread::UploaderThread(IUploaderTask *task)
	: thread::Thread(0x10000100, 0x8000, "corefile_uploader", NULL), m_task(task)
{
}

void UploaderThread::EntryFunction()
{
	m_task->Execute();
}

/* UploaderBase */

UploaderBase::UploaderBase()
	: m_thread(NULL), m_statusMutex("crepo_uploader_status_mtx", 0),
	  m_totalBytes(0), m_sentBytes(0), m_startTimeSec(0)
{
}

UploaderBase::~UploaderBase()
{
	if (m_thread != NULL)
		delete m_thread;
}

int UploaderBase::Start(const UploadRequest *request)
{
	m_corefilePath = (request->corefilePath != NULL) ? request->corefilePath : "";
	m_titleId = (request->titleId != NULL) ? request->titleId : "";
	m_comment = (request->comment != NULL) ? request->comment : "";

	if (m_thread != NULL)
		delete m_thread;
	m_thread = new UploaderThread(this);

	m_statusMutex.Lock();
	m_status.state = UPLOAD_STATE_IDLE;
	m_status.errorCode = 0;
	m_status.progress = 0;
	m_status.remainingSec = 0;
	m_totalBytes = 0;
	m_sentBytes = 0;
	m_startTimeSec = 0;
	m_statusMutex.Unlock();

	return m_thread->Start();
}

int UploaderBase::Cancel()
{
	m_http.Cancel();
	return 0;
}

void UploaderBase::GetStatus(UploadStatus *status)
{
	m_statusMutex.Lock();
	*status = m_status;
	m_statusMutex.Unlock();
}

uint32_t UploaderBase::GetCurrentTimeSec()
{
	datetime::DateTime now = datetime::DateTime::Now();
	uint64_t tick = datetime::DateTime::ConvertDateTimeToRtcTick(now);
	return (uint32_t)(tick / 1000000ULL);
}

void UploaderBase::BeginProgress(uint32_t totalBytes)
{
	m_startTimeSec = GetCurrentTimeSec();
	m_statusMutex.Lock();
	m_totalBytes = totalBytes;
	m_status.state = UPLOAD_STATE_UPLOADING;
	m_statusMutex.Unlock();
}

void UploaderBase::AdvanceProgress(uint32_t deltaBytes)
{
	m_sentBytes += deltaBytes;
	uint32_t now = GetCurrentTimeSec();
	if (now == m_startTimeSec || m_totalBytes == 0)
		return;

	uint32_t elapsed = now - m_startTimeSec;
	uint32_t rate = m_sentBytes / elapsed;
	if (rate == 0)
		return;

	m_statusMutex.Lock();
	uint32_t sent = m_sentBytes;
	uint32_t total = m_totalBytes;
	m_status.progress = (int)((100ULL * sent) / total);
	m_status.remainingSec = (total - sent) / rate;
	m_statusMutex.Unlock();
}

void UploaderBase::SetDone()
{
	m_statusMutex.Lock();
	m_status.state = UPLOAD_STATE_DONE;
	m_status.errorCode = 0;
	m_status.progress = 100;
	m_status.remainingSec = 0;
	m_statusMutex.Unlock();
}

void UploaderBase::SetError(int errorCode)
{
	m_statusMutex.Lock();
	m_status.errorCode = errorCode;
	m_status.state = UPLOAD_STATE_ERROR;
	m_statusMutex.Unlock();
}
