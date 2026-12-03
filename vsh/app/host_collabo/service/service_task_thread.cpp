/*
 * ServiceTaskThread: worker thread polling SceMtpClient for background copy
 * tasks and driving the active HostCollaboTask lifecycle.
 */
#include <libkernel/libkernel.h>
#include "host_collabo_service.h"

ServiceTaskThread::ServiceTaskThread(MtpClient *mtpClient, void *owner)
	: m_mtpClient(mtpClient), m_owner(owner)
{
	m_threadId = sceKernelCreateThread("SceHostCollaboSvcTask", ThreadEntry,
					   100, 0x8000, 0, 0, NULL);
	m_running = false;
	m_taskFinished = false;
}

ServiceTaskThread::~ServiceTaskThread()
{
	if (m_currentTask != NULL) {
		delete m_currentTask;
		m_currentTask = NULL;
	}
	if (m_threadId >= 0) {
		Stop();
		sceKernelDeleteThread(m_threadId);
	}
}

int ServiceTaskThread::SetupTask(const char *paramData, int paramSize)
{
	m_currentTask = CreateTaskFromParam(paramData, paramSize, m_mtpClient);
	if (m_currentTask == NULL)
		return HOST_COLLABO_ERROR_NO_MEMORY;

	int ret = m_currentTask->Initialize();
	if (ret != 0)
		return ret;

	ret = m_currentTask->ParseParam(paramData, paramSize);
	m_taskFinished = false;
	return ret;
}

int ServiceTaskThread::RunTask()
{
	if (m_currentTask == NULL)
		return HOST_COLLABO_ERROR_INVALID_STATE;

	int ret = m_currentTask->Execute();
	m_taskFinished = true;
	m_currentTask->Finalize();
	return ret;
}

int ServiceTaskThread::CancelTask()
{
	if (m_currentTask == NULL)
		return HOST_COLLABO_ERROR_INVALID_STATE;

	int ret = m_currentTask->Cancel();
	m_taskFinished = true;
	return ret;
}

int ServiceTaskThread::PauseTask()
{
	if (m_currentTask != NULL)
		return m_currentTask->Pause();
	return 0;
}

int ServiceTaskThread::Start()
{
	if (m_threadId < 0)
		return HOST_COLLABO_ERROR_INVALID_STATE;

	ServiceTaskThread *self = this;
	m_running = true;
	m_taskFinished = false;
	return sceKernelStartThread(m_threadId, sizeof(self), &self);
}

int ServiceTaskThread::Stop()
{
	m_running = false;
	if (m_threadId >= 0)
		return sceKernelWaitThreadEnd(m_threadId, NULL, NULL);
	return HOST_COLLABO_ERROR_INVALID_STATE;
}

int ServiceTaskThread::ThreadEntry(SceSize args, void *argp)
{
	(void)args;
	ServiceTaskThread *self = *static_cast<ServiceTaskThread **>(argp);
	int ret = 0;

	do {
		paf::thread::Sleep(100);
		ret = SceMtpClient_310B7721(self->m_mtpClient);
		if (ret == MTP_CLIENT_ERROR_INVALID_ARGUMENT)
			continue;
		if (ret == 0) {
			SceSize bufSize = 256;
			char *buf = new char[bufSize];
			int recvSize = 0;
			int timeoutUs = 500000;
			ret = SceMtpClient_6A9B661B(self->m_mtpClient, buf, bufSize,
						    &recvSize, &timeoutUs);
			if (ret != 0) {
				if (buf != NULL) {
					delete[] buf;
					buf = NULL;
				}
			} else if (self->SetupTask(buf, recvSize) == 0) {
				ret = self->RunTask();
				if (buf != NULL) {
					delete[] buf;
					buf = NULL;
				}
				self->m_running = false;
			} else {
				if (buf != NULL) {
					delete[] buf;
					buf = NULL;
				}
				ret = HOST_COLLABO_ERROR_TASK_INIT_FAILED;
				break;
			}
		}
	} while (self->m_running);

	return ret;
}

HostCollaboTask *ServiceTaskThread::CreateTaskFromParam(const char *paramData, int paramSize,
							MtpClient *mtpClient)
{
	(void)paramSize;
	int tag = 0;
	SceSize len = 0;
	int contentType = 0;
	int taskId = 0;
	const char *ptr = paramData;

	sce_paf_memcpy(&tag, ptr, sizeof(tag));
	ptr += sizeof(tag);
	sce_paf_memcpy(&len, ptr, sizeof(len));
	ptr += sizeof(len);
	sce_paf_memcpy(&taskId, ptr, len);
	ptr += len;
	if (tag != 18)
		return NULL;

	sce_paf_memcpy(&tag, ptr, sizeof(tag));
	ptr += sizeof(tag);
	sce_paf_memcpy(&len, ptr, sizeof(len));
	ptr += sizeof(len);
	sce_paf_memcpy(&contentType, ptr, len);
	if (tag != 1)
		return NULL;

	switch (contentType) {
	case HOST_COLLABO_CONTENT_PHOTO:
	case HOST_COLLABO_CONTENT_MUSIC:
	case HOST_COLLABO_CONTENT_VIDEO:
		return new AvCopyTask(contentType, mtpClient);
	default:
		return NULL;
	}
}
