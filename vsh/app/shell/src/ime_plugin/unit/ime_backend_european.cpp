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

	if (m_framework->QueryState(1) == 0) {
		m_dic = NULL;
		m_mutex.Unlock();
		return;
	}

	m_candStore.Allocate();
	int dicId = MapBackendToDicId(m_backendId);
	int dicMode = ImeCalcDicModeForInputType(m_framework->GetInputType(), true, m_backendId);
	m_framework->LoadUnitDictionary(&m_dic, dicId, 191, dicMode);

	int layoutMode = -1;
	if (m_mode <= 1) {
		if (m_mode >= 0)
			layoutMode = (m_mode <= 0) ? 0 : 2;
	} else if (m_mode <= 2) {
		layoutMode = 1;
	} else if (m_mode <= 3) {
		layoutMode = 3;
	}
	if (layoutMode >= 0)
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
			ImeString *preedit = m_framework->GetPreedit();
			if (!preedit->IsEmpty()) {
				preedit = m_framework->GetPreedit();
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
			return;
		}
		ProcessNonSpaceKeyChar(ch);
		m_mutex.Unlock();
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

void ImeEuropeanBackend::SetAutoCaps(bool enabled)
	{
		(void)enabled;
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
		ImeForwardCaretMove(m_framework, dir);
		m_hasAutoSpace = false;
		ImeString *preedit = m_framework->GetPreedit();
		if (preedit->IsEmpty()) {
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
		ImeString *preedit = m_framework->GetPreedit();
		if (!preedit->IsEmpty()) {
			m_framework->OnDelete();
			m_isPredictionReady = true;
			preedit = m_framework->GetPreedit();
			if (preedit->IsEmpty()) {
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
		m_mutex.Lock();
		bool ready = false;
		if (m_isPredictionReady && !m_framework->IsKeyInputActive() &&
		    m_framework->QueryState(1) != 0) {
			ready = true;
		}
		m_mutex.Unlock();
		return ready;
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
		m_mutex.Lock();
		if (m_dic == NULL) {
			m_mutex.Unlock();
			return IME_BACKEND_ERR_NOT_READY;
		}
		m_isPredictionReady = false;
		m_candStore.ResetCursor();
		ImeString *preedit = m_framework->GetPreedit();
		m_dic->BeginLookup(*preedit);
		if (m_charFilter != NULL) {
			preedit = m_framework->GetPreedit();
			m_charFilter->BuildForPreedit(*preedit);
			m_dic->SetStatusCallback(m_charFilter);
		}
		m_mutex.Unlock();
		return 0;
	}

int ImeEuropeanBackend::GetNextCandidate(ImeCandidateEntry *outEntry)
	{
		m_mutex.Lock();
		if (m_dic == NULL) {
			m_mutex.Unlock();
			return IME_BACKEND_ERR_NOT_READY;
		}
		ImeString candStr(41);
		IwnnWordResult *slot = m_candStore.NextSlot();
		if (slot != NULL && m_dic->NextCandidate(slot, &candStr, true) > 0) {
			outEntry->extra = reinterpret_cast<uint32_t>(slot);
			outEntry->text.Assign(candStr.Data());
			m_candStore.Advance();
			m_mutex.Unlock();
			return 0;
		}
		m_mutex.Unlock();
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
		SceUInt32 inputType = m_framework->GetInputType();
		if (ch != '.' || (inputType != 5 && inputType != 4)) {
			if ((ch == '.' || ch == ',' || ch == '!' || ch == '?') && m_hasAutoSpace) {
				m_framework->OnSpace();
				m_framework->OnInsertChar(ch);
			} else if (ch == '.' || ch == ',' || ch == '!' || ch == '?') {
				ImeString *preedit = m_framework->GetPreedit();
				if (!preedit->IsEmpty()) {
					preedit = m_framework->GetPreedit();
					if (m_dic != NULL) {
						m_dic->LearnWord(*preedit, *preedit, m_hasConfirmed);
						m_hasConfirmed = true;
					}
					m_framework->CommitCurrent();
				}
				m_framework->OnInsertChar(ch);
			} else if (!m_framework->IsKeyInputActive() &&
				   m_framework->QueryState(1) != 0) {
				m_framework->InsertPreeditChar(ch, 2);
			} else {
				m_framework->OnInsertChar(ch);
			}
		} else {
			ImeString *preedit = m_framework->GetPreedit();
			if (!preedit->IsEmpty()) {
				preedit = m_framework->GetPreedit();
				if (m_dic != NULL) {
					m_dic->LearnWord(*preedit, *preedit, m_hasConfirmed);
					m_hasConfirmed = true;
				}
				m_framework->CommitCurrent();
				m_framework->InsertPreeditChar(ch, 0);
			} else if (!m_framework->IsKeyInputActive() &&
				   m_framework->QueryState(1) != 0) {
				m_framework->InsertPreeditChar(ch, 2);
			} else {
				m_framework->OnInsertChar(ch);
			}
		}
		m_hasAutoSpace = false;
		if (!m_framework->GetPreedit()->IsEmpty())
			m_isPredictionReady = true;
	}
