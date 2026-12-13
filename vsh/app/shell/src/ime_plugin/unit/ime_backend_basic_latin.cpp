#include "ime_backend_common.h"

ImeBasicLatinBackend::ImeBasicLatinBackend() : m_mutex("SceImeBasicLatinBackendUnit", 0)
{
}

ImeBasicLatinBackend::~ImeBasicLatinBackend()
{
}

void ImeBasicLatinBackend::OpenBackend()
{
}

void ImeBasicLatinBackend::CloseBackend()
{
}

void ImeBasicLatinBackend::OnKeyChar(uint16_t ch)
{
	m_mutex.Lock();
	m_framework->OnInsertChar(ch);
	m_mutex.Unlock();
}

void ImeBasicLatinBackend::OnEnterKey()
{
	m_mutex.Lock();
	m_framework->OnEnterKey();
	m_mutex.Unlock();
}

void ImeBasicLatinBackend::SetAutoCaps(bool enabled)
{
	(void)enabled;
}

void ImeBasicLatinBackend::OnSubmit()
{
	m_mutex.Lock();
	m_framework->OnSubmit();
	m_mutex.Unlock();
}

void ImeBasicLatinBackend::OnAbort()
{
	m_mutex.Lock();
	m_framework->Abort();
	m_mutex.Unlock();
}

void ImeBasicLatinBackend::OnCaretMove(int dir)
{
	ImeForwardCaretMove(m_framework, dir);
}

void ImeBasicLatinBackend::OnBackspace()
{
	m_mutex.Lock();
	m_framework->OnBackspace();
	m_mutex.Unlock();
}

void ImeBasicLatinBackend::OnDelete()
{
	m_mutex.Lock();
	m_framework->OnDelete();
	m_mutex.Unlock();
}

void ImeBasicLatinBackend::OnDeleteToStart()
{
}

void ImeBasicLatinBackend::OnCaretChanged(uint32_t caret)
{
	(void)caret;
}

void ImeBasicLatinBackend::OnCaretMoved()
{
}

void ImeBasicLatinBackend::OnClear()
{
}

bool ImeBasicLatinBackend::IsPredictionReady()
{
	return false;
}

int ImeBasicLatinBackend::SetDictionaryLanguage(int langCode)
{
	m_mutex.Lock();
	int res = m_candStore.SetLimit(static_cast<uint32_t>(langCode));
	m_mutex.Unlock();
	return res;
}

int ImeBasicLatinBackend::SelectCandidate(const ImeCandidateEntry *entry)
{
	(void)entry;
	return 0;
}

int ImeBasicLatinBackend::StartPrediction()
{
	return IME_BACKEND_ERR_NOT_READY;
}

int ImeBasicLatinBackend::GetNextCandidate(ImeCandidateEntry *outEntry)
{
	(void)outEntry;
	return IME_BACKEND_ERR_NOT_READY;
}

void ImeBasicLatinBackend::OnDeadKeyCompose(const uint16_t *str)
{
	m_mutex.Lock();
	m_framework->SetPreeditCaret(str, 1);
	m_framework->CommitCurrent();
	m_mutex.Unlock();
}
