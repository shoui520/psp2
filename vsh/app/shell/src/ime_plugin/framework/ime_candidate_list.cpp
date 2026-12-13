#include "ime_candidate_list.h"
#include "ime_candidate_widget.h"
#include "ime_unit.h"
#include "ime_framework.h"
#include <std/string.h>

ImeCandidateList::ImeCandidateList(int mode, uint16_t maxCount)
	: m_mutex("SceImeCandidateList", 0), m_count(0), m_sentCount(0), m_maxCount(maxCount),
	  m_open(false)
{
	m_entries = new (ImeGetHeap()) ImeCandidateEntry[maxCount];
	if (mode == 0) {
		for (int i = 0; i < m_maxCount; ++i)
			m_entries[i].text.Reserve(2);
	}
}

ImeCandidateList::~ImeCandidateList()
{
	if (m_entries != NULL)
		delete[] m_entries;
}

void ImeCandidateList::Reset()
{
	m_mutex.Lock();
	m_count = 0;
	m_sentCount = 0;
	m_mutex.Unlock();
}

void ImeCandidateList::Begin()
{
	m_mutex.Lock();
	m_open = true;
	m_count = 0;
	m_sentCount = 0;
	m_mutex.Unlock();
}

void ImeCandidateList::End()
{
	m_mutex.Lock();
	m_open = false;
	m_mutex.Unlock();
}

void ImeCandidateList::Finish()
{
	m_mutex.Lock();
	m_open = false;
	m_count = 0;
	m_sentCount = 0;
	m_mutex.Unlock();
}

int ImeCandidateList::AddItem(const ImeCandidateEntry &entry)
{
	m_mutex.Lock();
	if (!m_open) {
		m_mutex.Unlock();
		return -2146433110;
	}
	if (m_count >= m_maxCount) {
		m_mutex.Unlock();
		return -2146433116;
	}
	ImeCandidateEntry &dst = m_entries[m_count];
	dst.text.Assign(entry.text.Data());
	dst.extra = entry.extra;
	++m_count;
	m_mutex.Unlock();
	return 0;
}

bool ImeCandidateList::FlushToView()
{
	m_mutex.Lock();
	if (m_sentCount < m_count) {
		ImeCandidateView *view = ImeGetCandidateView();
		for (int i = m_sentCount; i < m_count; ++i)
			view->AddEntry(m_entries[i]);
		m_sentCount = m_count;
	}
	bool closed = !m_open;
	m_mutex.Unlock();
	return closed;
}

void ImeCandidateList::ResetSentCount()
{
	m_mutex.Lock();
	m_sentCount = 0;
	m_mutex.Unlock();
}
