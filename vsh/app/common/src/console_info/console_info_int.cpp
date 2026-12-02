/*
 * 32-bit console information store (ur0:ci/file/4.dat) with synchronous and
 * SceConsoleInfoWriterJob asynchronous write / saturating-add helpers.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <job/job.h>

#include "console_info_file.h"

#define CONSOLE_INFO_JOB_OP_WRITE	0
#define CONSOLE_INFO_JOB_OP_ADD		1

#define CONSOLE_INFO_FILE_INDEX_FLAG	0
#define CONSOLE_INFO_FILE_INDEX_UINT32	1
#define CONSOLE_INFO_FILE_INDEX_UINT64	2

#define CONSOLE_INFO_ERR_NO_MEMORY	(-2147418100)	/* 0x8001000C */
#define CONSOLE_INFO_ERR_NO_QUEUE	(-2147418080)	/* 0x80010020 */

static ConsoleInfoFile s_consoleInfoFiles[3] = {
	ConsoleInfoFile("1.dat", 1),
	ConsoleInfoFile("4.dat", 4),
	ConsoleInfoFile("r.dat", 8)
};

int consoleInfoWriteInt(int index, SceUInt32 value, int mode)
{
	return s_consoleInfoFiles[CONSOLE_INFO_FILE_INDEX_UINT32].Write(index, &value, mode);
}

int consoleInfoAddInt(int index, SceUInt32 delta, int mode)
{
	SceUInt32 current = 0;
	int ret = s_consoleInfoFiles[CONSOLE_INFO_FILE_INDEX_UINT32].Read(index, &current, mode);
	if (ret < 0)
		return ret;

	SceUInt32 sum = current + delta;
	if (delta != 0 && delta > sum)
		sum = 0xFFFFFFFFu;
	return s_consoleInfoFiles[CONSOLE_INFO_FILE_INDEX_UINT32].Write(index, &sum, mode);
}

static __attribute__((noinline)) int consoleInfoAddInt64(int index, SceUInt64 delta, int mode)
{
	SceUInt64 current = 0;
	int ret = s_consoleInfoFiles[CONSOLE_INFO_FILE_INDEX_UINT64].Read(index, &current, mode);
	if (ret < 0)
		return ret;

	SceUInt64 sum = current + delta;
	if (delta != 0 && delta > sum)
		sum = static_cast<SceUInt64>(-1);
	return s_consoleInfoFiles[CONSOLE_INFO_FILE_INDEX_UINT64].Write(index, &sum, mode);
}

class ConsoleInfoWriterJob : public paf::job::JobItem {
public:
	ConsoleInfoWriterJob(int fileIndex, int op, int recordIndex, void *payload)
		: paf::job::JobItem("SceConsoleInfoWriterJob", NULL)
		, m_fileIndex(fileIndex)
		, m_op(op)
		, m_recordIndex(recordIndex)
		, m_payload(payload)
	{
	}

	virtual ~ConsoleInfoWriterJob()
	{
		operator delete(m_payload);
	}

	virtual int32_t Run()
	{
		switch (m_op) {
		case CONSOLE_INFO_JOB_OP_WRITE:
			s_consoleInfoFiles[m_fileIndex].Write(m_recordIndex, m_payload,
							      CONSOLE_INFO_WRITE_ONCE);
			break;
		case CONSOLE_INFO_JOB_OP_ADD:
			if (m_fileIndex == CONSOLE_INFO_FILE_INDEX_UINT32) {
				SceUInt32 delta = *static_cast<const SceUInt32 *>(m_payload);
				consoleInfoAddInt(m_recordIndex, delta, CONSOLE_INFO_WRITE_ONCE);
			} else if (m_fileIndex == CONSOLE_INFO_FILE_INDEX_UINT64) {
				SceUInt64 delta = *static_cast<const SceUInt64 *>(m_payload);
				consoleInfoAddInt64(m_recordIndex, delta, CONSOLE_INFO_WRITE_ONCE);
			}
			break;
		default:
			break;
		}
		return 0;
	}

	virtual void Finish(int32_t result)
	{
		(void)result;
	}

private:
	int m_fileIndex;
	int m_op;
	int m_recordIndex;
	void *m_payload;
};

static __attribute__((noinline)) int consoleInfoEnqueueJob(ConsoleInfoWriterJob *job)
{
	if (job == NULL)
		return CONSOLE_INFO_ERR_NO_MEMORY;

	paf::common::SharedPtr<paf::job::JobItem> jobRef(job);
	paf::job::JobQueue *queue = paf::job::JobQueue::default_queue;
	if (queue == NULL)
		return CONSOLE_INFO_ERR_NO_QUEUE;

	int ret = queue->Enqueue(jobRef);
	if (ret != 0)
		return ret;
	return 0;
}

static __attribute__((noinline)) int consoleInfoEnqueueInt(int op, int index, SceUInt32 value)
{
	void *copy = operator new(sizeof(SceUInt32));
	if (copy == NULL)
		return CONSOLE_INFO_ERR_NO_MEMORY;
	sce_paf_memcpy(copy, &value, sizeof(SceUInt32));

	ConsoleInfoWriterJob *job = new ConsoleInfoWriterJob(
		CONSOLE_INFO_FILE_INDEX_UINT32, op, index, copy);
	return consoleInfoEnqueueJob(job);
}

int consoleInfoWriteIntAsync(int index, SceUInt32 value)
{
	return consoleInfoEnqueueInt(CONSOLE_INFO_JOB_OP_WRITE, index, value);
}

int consoleInfoAddIntAsync(int index, SceUInt32 delta)
{
	return consoleInfoEnqueueInt(CONSOLE_INFO_JOB_OP_ADD, index, delta);
}
