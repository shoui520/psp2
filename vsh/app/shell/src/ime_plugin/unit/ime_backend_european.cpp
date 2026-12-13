#include "ime_backend_common.h"

ImeEuropeanBackend::ImeEuropeanBackend(int backendId)
	: m_charFilter(NULL),
	  m_dic(NULL),
	  m_backendId(backendId),
	  m_autoCapsNext(true),
	  m_isPredictionReady(false),
	  m_hasAutoSpace(false),
	  m_hasConfirmed(false),
	  m_mutex("SceImeEuropeanScriptsBackendUnit", 0)
{
}

ImeEuropeanBackend::~ImeEuropeanBackend()
{
}

void ImeEuropeanBackend::OpenBackend()
{
	m_mutex.Lock();
	m_autoCapsNext = (m_framework->GetInputType() == 0);
	m_isPredictionReady = false;

	if (!m_framework->QueryState(1)) {
		m_dic = NULL;
		m_mutex.Unlock();
		return;
	}

	m_candStore.Allocate();
	switch (m_framework->GetInputType()) {
	case 4:
		m_framework->LoadUnitDictionary(
			&m_dic, MapBackendToDicId(m_backendId), 191,
			(m_backendId == 10) ? 29 : 31);
		break;
	case 5:
		m_framework->LoadUnitDictionary(
			&m_dic, MapBackendToDicId(m_backendId), 191, 45);
		break;
	default:
		m_framework->LoadUnitDictionary(
			&m_dic, MapBackendToDicId(m_backendId), 191, 15);
		break;
	}

	int layoutMode;
	switch (m_mode) {
	case 0:
		layoutMode = 0;
		break;
	case 1:
		layoutMode = 2;
		break;
	case 2:
		layoutMode = 1;
		break;
	case 3:
		layoutMode = 3;
		break;
	default:
		m_mutex.Unlock();
		return;
	}
	m_charFilter = ImeCreateFuzzyFilter(layoutMode);
	m_mutex.Unlock();
}

void ImeEuropeanBackend::CloseBackend()
{
	m_mutex.Lock();
	m_candStore.Free();
	if (m_charFilter != NULL) {
		delete m_charFilter;
		m_charFilter = NULL;
	}
	m_dic = NULL;
	m_mutex.Unlock();
}

void ImeEuropeanBackend::OnKeyChar(uint16_t ch)
{
	m_mutex.Lock();
	if (ch == ' ') {
		if (!m_framework->GetPreedit()->IsEmpty()) {
			ImeString *preedit = m_framework->GetPreedit();
			if (m_dic != NULL) {
				m_dic->LearnWord(*preedit, *preedit, m_hasConfirmed);
				m_hasConfirmed = true;
			}
			m_framework->CommitCurrent();
			m_isPredictionReady = true;
		} else {
			m_isPredictionReady = false;
		}
		m_framework->OnInsertChar(ch);
		m_hasAutoSpace = false;
		m_mutex.Unlock();
	} else {
		ProcessNonSpaceKeyChar(ch);
		m_mutex.Unlock();
	}
}

void ImeEuropeanBackend::OnEnterKey()
	{
		m_mutex.Lock();
		ImeString *preedit = m_framework->GetPreedit();
		if (!preedit->IsEmpty()) {
			preedit = m_framework->GetPreedit();
			if (m_dic != NULL) {
				m_dic->LearnWord(*preedit, *preedit, m_hasConfirmed);
				m_hasConfirmed = true;
			}
			m_framework->CommitCurrent();
		} else if (m_hasAutoSpace) {
			m_framework->OnSpace();
		}
		m_hasAutoSpace = false;
		m_isPredictionReady = false;
		m_hasConfirmed = false;
		m_framework->OnEnterKey();
		m_mutex.Unlock();
	}

void ImeEuropeanBackend::SetDirectMode(int mode)
	{
		(void)mode;
		m_mutex.Lock();
		ImeString *preedit = m_framework->GetPreedit();
		if (!preedit->IsEmpty())
			m_framework->CommitCurrent();
		m_mutex.Unlock();
	}

void ImeEuropeanBackend::OnSubmit()
	{
		m_mutex.Lock();
		if (m_hasAutoSpace)
			m_framework->OnSpace();
		ImeString *preedit = m_framework->GetPreedit();
		if (!preedit->IsEmpty())
			m_framework->CommitCurrent();
		m_framework->OnSubmit();
		m_hasAutoSpace = false;
		m_mutex.Unlock();
	}

void ImeEuropeanBackend::OnAbort()
	{
		m_mutex.Lock();
		if (m_hasAutoSpace)
			m_framework->OnSpace();
		m_framework->Abort();
		m_hasAutoSpace = false;
		m_mutex.Unlock();
	}

void ImeEuropeanBackend::OnCaretMove(int dir)
{
	m_mutex.Lock();
	ForwardCaretMove(dir);
	m_hasAutoSpace = false;
	if (m_framework->GetPreedit()->IsEmpty()) {
		m_hasConfirmed = false;
		m_isPredictionReady = false;
	}
	m_mutex.Unlock();
}

void ImeEuropeanBackend::OnBackspace()
	{
		m_mutex.Lock();
		m_framework->OnBackspace();
		ImeString *preedit = m_framework->GetPreedit();
		if (!preedit->IsEmpty()) {
			m_isPredictionReady = true;
		} else {
			m_isPredictionReady = false;
			m_hasConfirmed = false;
		}
		m_hasAutoSpace = false;
		m_mutex.Unlock();
	}

void ImeEuropeanBackend::OnDelete()
{
	m_mutex.Lock();
	if (!m_framework->GetPreedit()->IsEmpty()) {
		m_framework->OnDelete();
		m_isPredictionReady = true;
		if (m_framework->GetPreedit()->IsEmpty()) {
			m_isPredictionReady = false;
			m_hasConfirmed = false;
		}
	} else {
		m_framework->OnDelete();
		m_isPredictionReady = false;
		m_hasConfirmed = false;
	}
	m_mutex.Unlock();
}

#pragma control %push relaxalias=2
void ImeEuropeanBackend::OnDeleteToStart()
	{
		m_mutex.Lock();
		ImeString *preedit = m_framework->GetPreedit();
		if (!preedit->IsEmpty()) {
			m_isPredictionReady = true;
		} else {
			m_isPredictionReady = false;
			m_hasConfirmed = false;
		}
		m_framework->OnDeleteToStart();
		m_hasAutoSpace = false;
		m_mutex.Unlock();
	}
#pragma control %pop relaxalias

void ImeEuropeanBackend::OnCaretChanged(uint32_t caret)
	{
		(void)caret;
		m_mutex.Lock();
		m_mutex.Unlock();
	}

void ImeEuropeanBackend::OnCaretMoved()
	{
		m_mutex.Lock();
		m_hasConfirmed = false;
		m_mutex.Unlock();
	}

void ImeEuropeanBackend::OnClear()
	{
		m_mutex.Lock();
		static const uint16_t kEmptyWstr[] = { 0 };
		m_framework->SetPreedit(kEmptyWstr);
		m_mutex.Unlock();
	}

bool ImeEuropeanBackend::IsPredictionReady()
{
	paf::thread::RMutexLock lock(&m_mutex);
	if (m_isPredictionReady) {
		bool ready = false;
		if (!m_framework->IsKeyInputActive())
			ready = m_framework->QueryState(1);
		return ready;
	}
	return false;
}

int ImeEuropeanBackend::SetDictionaryLanguage(int langCode)
	{
		m_mutex.Lock();
		int res = m_candStore.SetLimit(static_cast<uint32_t>(langCode));
		m_mutex.Unlock();
		return res;
	}

int ImeEuropeanBackend::SelectCandidate(const ImeCandidateEntry *entry)
	{
		m_mutex.Lock();
		void *wordResult = reinterpret_cast<void *>(entry->extra);
		if (wordResult != NULL) {
			m_dic->ConfirmCandidate(wordResult, m_hasConfirmed);
			m_hasConfirmed = true;
			if (m_hasAutoSpace && entry->text.Length() == 1) {
				uint16_t ch = entry->text.CharAt(0);
				if (ch == '.' || ch == '?' || ch == '!' || ch == 0x00BF || ch == '\n')
					m_framework->OnSpace();
			}
			m_framework->SetPreeditStr(entry->text);
			m_framework->CommitCurrent();
			if (m_autoCapsNext) {
				static const uint16_t kSpaceWstr[] = { ' ', 0 };
				m_framework->CommitAndInsertString(kSpaceWstr);
				m_hasAutoSpace = true;
			}
			m_isPredictionReady = true;
		}
		m_mutex.Unlock();
		return 0;
	}

int ImeEuropeanBackend::StartPrediction()
{
	paf::thread::RMutexLock lock(&m_mutex);
	if (m_dic == NULL)
		return IME_BACKEND_ERR_NOT_READY;
	m_isPredictionReady = false;
	m_candStore.ResetCursor();
	m_dic->BeginLookup(*m_framework->GetPreedit());
	if (m_charFilter != NULL) {
		m_charFilter->BuildForPreedit(*m_framework->GetPreedit());
		m_dic->SetStatusCallback(m_charFilter);
	}
	return 0;
}

int ImeEuropeanBackend::GetNextCandidate(ImeCandidateEntry *outEntry)
{
	paf::thread::RMutexLock lock(&m_mutex);
	if (m_dic == NULL)
		return IME_BACKEND_ERR_NOT_READY;
	ImeString candStr(41);
	IwnnWordResult *slot = m_candStore.NextSlot();
	if (slot != NULL && m_dic->NextCandidate(slot, &candStr, true) > 0) {
		outEntry->extra = reinterpret_cast<uint32_t>(slot);
		outEntry->text.Assign(candStr.Data());
		m_candStore.Advance();
		return 0;
	}
	return IME_BACKEND_ERR_NO_CAND;
}

void ImeEuropeanBackend::OnDeadKeyCompose(const uint16_t *str)
	{
		m_mutex.Lock();
		ImeString *preedit = m_framework->GetPreedit();
		bool overLimit = (preedit->Length() + 1u) >= 30u;
		m_framework->InsertPreeditString(str, 1);
		if (!overLimit)
			m_framework->OnCaretMove(0);
		if (m_framework->IsKeyInputActive() || m_framework->QueryState(1) == 0)
			m_framework->CommitCurrent();
		m_mutex.Unlock();
	}

void ImeEuropeanBackend::ProcessNonSpaceKeyChar(uint16_t ch)
{
	if (ch == '.' && (m_framework->GetInputType() == 5 || m_framework->GetInputType() == 4)) {
		if (!m_framework->GetPreedit()->IsEmpty()) {
			ImeString *preedit = m_framework->GetPreedit();
			if (m_dic != NULL) {
				m_dic->LearnWord(*preedit, *preedit, m_hasConfirmed);
				m_hasConfirmed = true;
			}
			m_framework->CommitCurrent();
			m_framework->InsertPreeditChar(ch, 0);
		} else if (!m_framework->IsKeyInputActive() && m_framework->QueryState(1)) {
			m_framework->InsertPreeditChar(ch, 2);
		} else {
			m_framework->OnInsertChar(ch);
		}
	} else if ((ch == '.' || ch == ',' || ch == '!' || ch == '?') && m_hasAutoSpace) {
		m_framework->OnSpace();
		m_framework->OnInsertChar(ch);
	} else if (ch == '.' || ch == ',' || ch == '!' || ch == '?') {
		if (!m_framework->GetPreedit()->IsEmpty()) {
			ImeString *preedit = m_framework->GetPreedit();
			if (m_dic != NULL) {
				m_dic->LearnWord(*preedit, *preedit, m_hasConfirmed);
				m_hasConfirmed = true;
			}
			m_framework->CommitCurrent();
		}
		m_framework->OnInsertChar(ch);
	} else if (!m_framework->IsKeyInputActive() && m_framework->QueryState(1)) {
		m_framework->InsertPreeditChar(ch, 2);
	} else {
		m_framework->OnInsertChar(ch);
	}
	m_hasAutoSpace = false;
	if (!m_framework->GetPreedit()->IsEmpty())
		m_isPredictionReady = true;
}
