#include "SearchThread.h"
#include "EventRequest.h"
#include "../Data/SearchCondition.h"
#include "../Utility/PartFileStream.h"

#include <kernel/error.h>
#include <libkernel/libkernel.h>

#define SEARCH_EVENT_START 2
#define SEARCH_EVENT_EXIT 4

#define SEARCH_PART_TEXT 0
#define SEARCH_PART_HTML 1

#define SEARCH_RESULT_MATCH 2

#define SEARCH_WAIT_TIMEOUT 60000000

EventListener::~EventListener()
{
}

SearchThread::SearchThread(const char *name, SceSize stackSize, int priority, int cpuAffinityMask,
			   int index)
	: IbisThread(name, stackSize, priority, cpuAffinityMask)
	, m_index(index)
	, m_name(name)
{
	sceClibSnprintf(m_eventFlagName, sizeof(m_eventFlagName), "%s%02d", "SceSearchThreadEventFlag",
			index + 1);
	m_eventFlag = 0;
	m_eventBits = 0;
	m_callback = NULL;
	m_callbackArg = NULL;
	m_error = 0;
	m_condition = NULL;
	m_stream = NULL;
	m_stream = new PartFileStream();
	if (m_stream == NULL)
		m_error = 0x80106A04;
	m_eventFlag = sceKernelCreateEventFlag(m_eventFlagName, SCE_KERNEL_EVF_ATTR_MULTI | SCE_KERNEL_ATTR_OPENABLE, 0, NULL);
	if (m_eventFlag < 0)
		m_error = m_eventFlag;
	m_state = m_error ? SEARCH_STATE_ERROR : SEARCH_STATE_IDLE;
	int ret = Start();
	if (ret != 0) {
		m_error = ret;
		m_state = SEARCH_STATE_ERROR;
	}
}

__attribute__((noinline)) SearchThread::~SearchThread()
{
	if (m_eventFlag > 0)
		sceKernelSetEventFlag(m_eventFlag, SEARCH_EVENT_EXIT);
	Stop();
	Join();
	sceKernelDeleteEventFlag(m_eventFlag);
	if (m_stream) {
		delete m_stream;
		m_stream = NULL;
	}
}

int SearchThread::Initialize(const char *keyword, int length, SearchThreadCallback callback, void *arg)
{
	if (m_state == SEARCH_STATE_ERROR)
		return m_error ? m_error : 0x80106A04;
	int ret = m_stream->Initialize();
	if (ret != 0)
		return ret;
	m_stream->SetKeyword(keyword, length);
	m_callback = callback;
	m_callbackArg = arg;
	return ret;
}

int SearchThread::Search(EmailSearchCondition *condition)
{
	if (condition == NULL)
		return 0x80106A04;
	m_condition = condition;
	m_state = SEARCH_STATE_SEARCHING;
	int ret = 0;
	if (m_eventFlag > 0)
		ret = sceKernelSetEventFlag(m_eventFlag, SEARCH_EVENT_START);
	return ret;
}

int SearchThread::SearchParts()
{
	int ret = 0;
	m_stream->Reset();
	int result = 0;
	if (m_condition->HasFlag(1 << SEARCH_PART_HTML)) {
		EmailSearchCondition *condition = m_condition;
		int charsetId = condition->GetMatchType(SEARCH_PART_HTML);
		if (charsetId == 0) {
			ret = 0x80106AB6;
		} else {
			m_stream->SetCharset(charsetId);
			int openRet = m_stream->Open(condition->GetKeyword(SEARCH_PART_HTML));
			if (openRet != 0) {
				ret = openRet;
			} else {
				int searchRet = m_stream->Search(SEARCH_PART_HTML, &result);
				m_stream->CloseFile();
				if (searchRet != 0) {
					ret = searchRet;
				} else if (result == SEARCH_RESULT_MATCH &&
					   (condition->matched = true,
					    searchRet = m_callback(condition->messageId, m_callbackArg), searchRet < 0)) {
					ret = searchRet;
				} else {
					if (searchRet > 0)
						searchRet = 0;
					else
						condition->searched = true;
					ret = searchRet;
				}
			}
		}
		if (ret != 0)
			return ret;
		if (result == SEARCH_RESULT_MATCH)
			return 0;
	}
	if (m_condition->HasFlag(1 << SEARCH_PART_TEXT)) {
		EmailSearchCondition *condition = m_condition;
		int charsetId = condition->GetMatchType(SEARCH_PART_TEXT);
		if (charsetId == 0) {
			ret = 0x80106AB6;
		} else {
			m_stream->SetCharset(charsetId);
			int openRet = m_stream->Open(condition->GetKeyword(SEARCH_PART_TEXT));
			if (openRet != 0) {
				ret = openRet;
			} else {
				int searchRet = m_stream->Search(SEARCH_PART_TEXT, &result);
				m_stream->CloseFile();
				if (searchRet != 0) {
					ret = searchRet;
				} else if (result == SEARCH_RESULT_MATCH &&
					   (condition->matched = true,
					    searchRet = m_callback(condition->messageId, m_callbackArg), searchRet < 0)) {
					ret = searchRet;
				} else {
					if (searchRet > 0)
						searchRet = 0;
					else
						condition->searched = true;
					ret = searchRet;
				}
			}
		}
		if (ret == 0 && result == SEARCH_RESULT_MATCH)
			return 0;
	}
	return ret;
}

void SearchThread::Run()
{
	while (!m_isFinished) {
		if (m_state == SEARCH_STATE_ERROR)
			break;
		SceUInt timeout = SEARCH_WAIT_TIMEOUT;
		m_state = SEARCH_STATE_WAITING;
		int ret = sceKernelWaitEventFlag(m_eventFlag, SEARCH_EVENT_START | SEARCH_EVENT_EXIT,
						 SCE_KERNEL_EVF_WAITMODE_OR | SCE_KERNEL_EVF_WAITMODE_CLEAR_PAT, &m_eventBits, &timeout);
		if (ret != SCE_KERNEL_ERROR_WAIT_TIMEOUT) {
			if (ret != 0) {
				m_error = ret;
				break;
			}
			if (m_eventBits & SEARCH_EVENT_START)
				SearchParts();
			if (m_eventBits & SEARCH_EVENT_EXIT)
				break;
		}
		if (m_isFinished)
			break;
	}
	m_state = m_error ? SEARCH_STATE_ERROR : SEARCH_STATE_FINISHED;
}
