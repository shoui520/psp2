#include "ime_backend_common.h"

namespace {

} // namespace

ImeChineseBackend::ImeChineseBackend(int backendId)
	: m_maxCand(100),
	  m_isPredictionReady(false),
	  m_hasConfirmed(false),
	  m_caret(0),
	  m_directMode(0),
	  m_backendId(backendId),
	  m_dic(NULL),
	  m_candStage(0),
	  m_candCount(0),
	  m_mutex("SceImeChineseBackendUnit", 0)
{
}

ImeChineseBackend::~ImeChineseBackend()
{
}

void ImeChineseBackend::OpenBackend()
{
	m_mutex.Lock();
	m_maxCand = 100;
	m_hasConfirmed = false;
	m_isPredictionReady = false;
	m_caret = 0;
	m_preedit.Reserve(30);
	m_candStore.Allocate();

	SceUInt32 inputType = m_framework->GetInputType();
	m_directMode = (inputType > 3 && inputType <= 5) ? 1 : 0;

	int dicId = MapBackendToDicId(m_backendId);
	int dicMode = ImeCalcDicModeForInputType(m_framework->GetInputType(), false, m_backendId);
	m_framework->LoadUnitDictionary(&m_dic, dicId, 63, dicMode);
	m_mutex.Unlock();
}

void ImeChineseBackend::CloseBackend()
{
	m_mutex.Lock();
	m_candStore.Free();
	m_isPredictionReady = false;
	m_dic = NULL;
	m_maxCand = 100;
	m_caret = 0;
	m_directMode = 0;
	m_preedit.Clear();
	m_mutex.Unlock();
}

void ImeChineseBackend::OnKeyChar(uint16_t ch)
	{
		m_mutex.Lock();
		if (m_dic == NULL ||
		    (m_directMode == 1 && m_framework->GetInputType() != 5 &&
		     m_framework->GetInputType() != 4)) {
			m_framework->OnInsertChar(ch);
			m_mutex.Unlock();
			return;
		}

		if (ch == '.' && m_directMode == 1 &&
		    (m_framework->GetInputType() == 5 || m_framework->GetInputType() == 4)) {
			ImeString *fwPreedit = m_framework->GetPreedit();
			if (!fwPreedit->IsEmpty()) {
				int tailLen = static_cast<int>(m_preedit.Length()) - m_caret;
				m_framework->CommitCurrent();
				if (tailLen == 0) {
					m_dic->LearnWord(m_preedit, m_preedit, m_hasConfirmed);
					m_hasConfirmed = true;
				}
				m_preedit.Truncate();
				m_caret = 0;
			}
		}

		if (ch == ' ' && (m_directMode == 1 || (m_directMode == 0 && !m_preedit.IsEmpty()))) {
			int tailLen = static_cast<int>(m_preedit.Length()) - m_caret;
			m_framework->CommitCurrent();
			if (tailLen == 0 && m_directMode == 1) {
				m_dic->LearnWord(m_preedit, m_preedit, m_hasConfirmed);
				m_hasConfirmed = true;
			}
			m_preedit.Truncate();
			m_caret = 0;
			m_framework->OnInsertChar(ch);
			m_mutex.Unlock();
			return;
		}

		if (m_framework->QueryState(1) == 0 && m_directMode == 1) {
			m_framework->OnInsertChar(ch);
			m_preedit.Truncate();
			m_caret = 0;
		} else if (m_directMode == 1) {
			if (m_preedit.Length() >= 30u) {
				m_mutex.Unlock();
				return;
			}
			m_preedit.InsertChar(m_caret, ch);
			++m_caret;
		} else if ((m_backendId == 16 || m_backendId == 17) ? !IsStroke4AlnumKey(ch) :
			   (m_backendId == 20 ? !IsPinYin6AlnumKey(ch) :
			    (m_backendId == 18 ? !IsBopomofoOrTone(ch) :
			     (m_backendId == 19 ? !IsCangjieKey(ch) : true)))) {
			uint32_t preLen = m_preedit.Length();
			m_framework->SetPreedit(m_preedit.Data());
			m_framework->CommitCurrent();
			if (preLen != static_cast<uint32_t>(m_caret)) {
				for (int i = static_cast<int>(preLen) - m_caret; i > 0; --i)
					m_framework->OnCaretMove(0);
			}
			m_framework->OnInsertChar(ch);
			m_preedit.Truncate();
			m_caret = 0;
			m_hasConfirmed = false;
		} else {
			bool replacedTone = false;
			if (m_backendId == 18) {
				uint16_t *buf = m_preedit.Data();
				if (m_caret > 0 && IsZhuyinToneOrSpace(buf[m_caret - 1]) &&
				    IsZhuyinToneOrSpace(ch)) {
					buf[m_caret - 1] = ch;
					replacedTone = true;
				} else if (static_cast<uint32_t>(m_caret) < m_preedit.Length() &&
					   IsZhuyinToneOrSpace(buf[m_caret]) &&
					   IsZhuyinToneOrSpace(ch)) {
					buf[m_caret++] = ch;
					replacedTone = true;
				}
			}
			if (!replacedTone && m_preedit.Length() < 30u) {
				m_preedit.InsertChar(m_caret, ch);
				++m_caret;
			}
		}

		m_isPredictionReady = true;
		m_framework->SetPreeditCaret(m_preedit.Data(), m_caret);
		m_mutex.Unlock();
	}

void ImeChineseBackend::OnEnterKey()
	{
		m_mutex.Lock();
		ImeString emptyCheck(30);
		ImeString *fwPreedit = m_framework->GetPreedit();
		if (!fwPreedit->IsEmpty()) {
			m_framework->CommitCurrent();
			if (m_directMode == 1) {
				m_dic->LearnWord(m_preedit, m_preedit, m_hasConfirmed);
				m_hasConfirmed = true;
			}
			m_preedit.Truncate();
			m_caret = 0;
			m_isPredictionReady = true;
		} else {
			m_framework->OnEnterKey();
		}
		m_mutex.Unlock();
	}

void ImeChineseBackend::SetAutoCaps(bool enabled)
	{
		m_mutex.Lock();
		int mode = enabled ? 1 : 0;
		if (m_directMode != mode) {
			if (m_dic == NULL) {
				m_mutex.Unlock();
				return;
			}
			if (mode == 0) {
				m_directMode = 0;
				m_dic->SetMode(15);
			} else if (mode == 1) {
				m_directMode = 1;
				SceUInt32 inputType = m_framework->GetInputType();
				int dicMode = (inputType > 4) ? ((inputType <= 5) ? 45 : 15)
							      : ((inputType > 3) ? 29 : 15);
				m_dic->SetMode(dicMode);
			} else {
				m_mutex.Unlock();
				return;
			}
		}
		if (!m_framework->GetPreedit()->IsEmpty())
			m_framework->CommitCurrent();
		m_preedit.Truncate();
		m_caret = 0;
		m_mutex.Unlock();
	}

void ImeChineseBackend::OnSubmit()
	{
		m_mutex.Lock();
		if (!m_framework->GetPreedit()->IsEmpty())
			m_framework->CommitCurrent();
		m_framework->OnSubmit();
		m_mutex.Unlock();
	}

void ImeChineseBackend::OnAbort()
	{
		m_mutex.Lock();
		m_framework->Abort();
		m_mutex.Unlock();
	}

void ImeChineseBackend::OnCaretMove(int dir)
	{
		m_mutex.Lock();
		if (dir <= 0) {
			if (dir >= 0) {
				if (!m_framework->GetPreedit()->IsEmpty()) {
					if (--m_caret < 0)
						m_caret = 0;
					m_framework->SetPreeditCaret(m_preedit.Data(), m_caret);
					if (m_directMode == 0)
						m_isPredictionReady = true;
					m_mutex.Unlock();
					return;
				}
				m_hasConfirmed = false;
			}
			ImeForwardCaretMove(m_framework, dir);
		} else if (dir <= 1) {
			if (!m_framework->GetPreedit()->IsEmpty()) {
				++m_caret;
				uint32_t fwLen = m_framework->GetPreedit()->Length();
				if (static_cast<uint32_t>(m_caret) > fwLen)
					m_caret = static_cast<int>(m_framework->GetPreedit()->Length());
				m_framework->SetPreeditCaret(m_preedit.Data(), m_caret);
				if (m_directMode == 0)
					m_isPredictionReady = true;
				m_mutex.Unlock();
				return;
			}
			m_hasConfirmed = false;
			ImeForwardCaretMove(m_framework, dir);
		} else {
			ImeForwardCaretMove(m_framework, dir);
		}
		m_mutex.Unlock();
	}

void ImeChineseBackend::OnBackspace()
	{
		m_mutex.Lock();
		if (!m_framework->GetPreedit()->IsEmpty()) {
			if (m_caret > 0) {
				if (m_preedit.IsEmpty())
					m_hasConfirmed = false;
				m_preedit.EraseRange(static_cast<uint32_t>(m_caret - 1), 1);
				--m_caret;
				m_framework->SetPreeditCaret(m_preedit.Data(), m_caret);
				m_isPredictionReady = true;
			}
		} else {
			m_framework->OnBackspace();
			m_hasConfirmed = false;
			m_isPredictionReady = true;
		}
		m_mutex.Unlock();
	}

void ImeChineseBackend::OnDeleteToStart()
	{
		m_mutex.Lock();
		if (!m_framework->GetPreedit()->IsEmpty()) {
			m_preedit.EraseRange(0, m_preedit.Length());
			m_framework->OnDeleteToStart();
			m_hasConfirmed = false;
			m_caret = 0;
		}
		m_mutex.Unlock();
	}

void ImeChineseBackend::OnCaretChanged(uint32_t caret)
	{
		m_mutex.Lock();
		uint32_t prevCaret = static_cast<uint32_t>(m_caret);
		if (caret <= m_framework->GetPreedit()->Length())
			m_caret = static_cast<int>(caret);
		if (static_cast<uint32_t>(m_caret) != prevCaret) {
			m_framework->SetPreeditCaret(m_preedit.Data(), static_cast<unsigned int>(m_caret));
			if (m_directMode == 0)
				m_isPredictionReady = true;
		}
		m_mutex.Unlock();
	}

void ImeChineseBackend::OnCaretMoved()
	{
		m_mutex.Lock();
		m_hasConfirmed = false;
		m_mutex.Unlock();
	}

void ImeChineseBackend::OnClear()
	{
		m_mutex.Lock();
		if (m_preedit.IsEmpty()) {
			m_mutex.Unlock();
			return;
		}
		static const uint16_t kEmptyWstr[] = { 0 };
		m_preedit.Truncate();
		m_caret = 0;
		m_framework->SetPreedit(kEmptyWstr);
		m_isPredictionReady = true;
		m_mutex.Unlock();
	}

bool ImeChineseBackend::IsPredictionReady()
	{
		m_mutex.Lock();
		bool ready = m_isPredictionReady;
		m_mutex.Unlock();
		return ready;
	}

int ImeChineseBackend::SetDictionaryLanguage(int langCode)
	{
		m_mutex.Lock();
		if (m_candStore.SetLimit(static_cast<uint32_t>(langCode)) == 0)
			m_maxCand = static_cast<uint32_t>(langCode);
		m_mutex.Unlock();
		return 0;
	}

int ImeChineseBackend::SelectCandidate(const ImeCandidateEntry *entry)
	{
		m_mutex.Lock();
		if (m_dic == NULL) {
			m_mutex.Unlock();
			return IME_BACKEND_ERR_NOT_READY;
		}
		void *wordResult = reinterpret_cast<void *>(entry->extra);
		if (wordResult != NULL) {
			m_dic->ConfirmCandidate(wordResult, m_hasConfirmed);
			m_hasConfirmed = true;
		} else if (m_directMode == 1) {
			ImeString copyStr(entry->text);
			m_dic->LearnWord(copyStr, copyStr, m_hasConfirmed);
			m_hasConfirmed = true;
		}

		m_framework->SetPreedit(entry->text.Data());
		m_framework->CommitCurrent();
		if (m_directMode != 0)
			m_preedit.Truncate();
		else
			m_preedit.EraseRange(0, static_cast<uint32_t>(m_caret));

		m_caret = static_cast<int>(m_preedit.Length());
		m_framework->SetPreeditCaret(m_preedit.Data(), m_caret);
		m_isPredictionReady = true;
		m_mutex.Unlock();
		return 0;
	}

int ImeChineseBackend::StartPrediction()
	{
		m_mutex.Lock();
		if (m_dic == NULL) {
			m_mutex.Unlock();
			return IME_BACKEND_ERR_NOT_READY;
		}
		m_isPredictionReady = false;
		m_candStore.ResetCursor();
		ImeString lookupStr(30);
		lookupStr.Assign(m_preedit.Data());
		if (m_directMode == 0)
			lookupStr.EraseRange(static_cast<uint32_t>(m_caret),
					     lookupStr.Length() - static_cast<uint32_t>(m_caret));
		lookupStr.Equals(m_preedit.Data());
		m_dic->BeginLookup(lookupStr);
		m_framework->QueryState(1);
		m_dic->SetSearchType(0);
		if (m_hasConfirmed || !lookupStr.IsEmpty())
			m_candStage = 0;
		else
			m_candStage = 2;
		m_candCount = 0;
		m_mutex.Unlock();
		return 0;
	}

int ImeChineseBackend::GetNextCandidate(ImeCandidateEntry *outEntry)
	{
		m_mutex.Lock();
		if (m_dic == NULL) {
			m_mutex.Unlock();
			return IME_BACKEND_ERR_NOT_READY;
		}
		ImeString candStr(41);
		if (m_candStage == 0) {
			IwnnWordResult *slot = m_candStore.NextSlot();
			if (slot == NULL) {
				m_mutex.Unlock();
				return IME_BACKEND_ERR_NO_CAND;
			}
			if (m_dic->NextCandidate(slot, &candStr, true) > 0) {
				m_candStore.Advance();
			} else if (!m_preedit.IsEmpty()) {
				m_candStage = 2;
			} else if (m_candCount != 0) {
				m_candStage = 1;
			} else {
				m_candStage = 2;
			}
			if (m_candStage == 0) {
				outEntry->extra = reinterpret_cast<uint32_t>(slot);
				outEntry->text.Assign(candStr.Data());
				if (++m_candCount == static_cast<uint16_t>(m_maxCand - 1u))
					m_candStage = 1;
				m_mutex.Unlock();
				return 0;
			}
		}

		if (m_candStage == 1) {
			outEntry->extra = 0;
			ImeString tailStr(m_preedit);
			if (m_directMode == 0) {
				int subLen = static_cast<int>(m_preedit.Length()) - m_caret;
				tailStr.EraseRange(static_cast<uint32_t>(m_caret),
						   static_cast<uint32_t>(subLen));
			}
			if (!tailStr.IsEmpty()) {
				outEntry->text.Assign(tailStr.Data());
				++m_candCount;
				m_candStage = 2;
				m_mutex.Unlock();
				return 0;
			}
			m_candStage = 2;
		} else if (m_candStage != 2) {
			m_candStage = 2;
		}
		m_mutex.Unlock();
		return IME_BACKEND_ERR_NO_CAND;
	}

void ImeChineseBackend::OnDeadKeyCompose(const uint16_t *str)
	{
		m_mutex.Lock();
		m_framework->CommitCurrent();
		m_preedit.Truncate();
		m_hasConfirmed = false;
		m_caret = 0;
		m_isPredictionReady = true;
		m_framework->SetPreeditCaret(str, 1);
		m_framework->CommitCurrent();
		m_mutex.Unlock();
	}

bool ImeChineseBackend::IsZhuyinToneOrSpace(uint16_t ch) const
{
	switch (m_backendId) {
	case 16:
	case 17:
		return ch >= '1' && ch <= '4';
	case 18:
		return ch == ' ' || ch == 0x02C7 || ch == 0x02CA ||
		       ch == 0x02CB || ch == 0x02D9;
	case 20:
		return ch >= '1' && ch <= '6';
	default:
		return false;
	}
}

bool ImeChineseBackend::IsCangjieKey(uint16_t ch) const
{
	switch (ch) {
	case 0x4E00: case 0x4E2D: case 0x4EBA: case 0x5341: case 0x535C:
	case 0x53E3: case 0x571F: case 0x5927: case 0x5973: case 0x5C38:
	case 0x5C71: case 0x5F13: case 0x5FBF: case 0x5FC3: case 0x6208:
	case 0x624B: case 0x65E5: case 0x6708: case 0x6728: case 0x6C34:
	case 0x706B: case 0x7530: case 0x7AF9: case 0x91CD: case 0x91D1:
	case 0x96E3:
		return true;
	default:
		return false;
	}
}

bool ImeChineseBackend::IsBopomofoOrTone(uint16_t ch) const
{
	if (ch <= 0x02C6u)
		return ch == ' ';
	if (ch <= 0x3104u) {
		if (ch <= 0x02D9u) {
			switch (ch) {
			case 0x02C7:
			case 0x02CA:
			case 0x02CB:
			case 0x02D9:
				return true;
			default:
				return false;
			}
		}
		return false;
	}
	if (ch <= 0x3129u)
		return true;
	return false;
}

__attribute__((noinline))
bool ImeChineseBackend::IsPinYin6AlnumKey(uint16_t ch) const
{
	switch (ch) {
	case '1': case '2': case '3': case '4': case '5': case '6':
	case 'A': case 'B': case 'C': case 'D': case 'E': case 'F': case 'G':
	case 'H': case 'I': case 'J': case 'K': case 'L': case 'M': case 'N':
	case 'O': case 'P': case 'Q': case 'R': case 'S': case 'T': case 'U':
	case 'V': case 'W': case 'X': case 'Y': case 'Z':
	case 'a': case 'b': case 'c': case 'd': case 'e': case 'f': case 'g':
	case 'h': case 'i': case 'j': case 'k': case 'l': case 'm': case 'n':
	case 'o': case 'p': case 'q': case 'r': case 's': case 't': case 'u':
	case 'v': case 'w': case 'x': case 'y': case 'z':
		return true;
	default:
		return false;
	}
}

__attribute__((noinline))
bool ImeChineseBackend::IsStroke4AlnumKey(uint16_t ch) const
{
	switch (ch) {
	case '1': case '2': case '3': case '4':
	case 'A': case 'B': case 'C': case 'D': case 'E': case 'F': case 'G':
	case 'H': case 'I': case 'J': case 'K': case 'L': case 'M': case 'N':
	case 'O': case 'P': case 'Q': case 'R': case 'S': case 'T': case 'U':
	case 'V': case 'W': case 'X': case 'Y': case 'Z':
	case 'a': case 'b': case 'c': case 'd': case 'e': case 'f': case 'g':
	case 'h': case 'i': case 'j': case 'k': case 'l': case 'm': case 'n':
	case 'o': case 'p': case 'q': case 'r': case 's': case 't': case 'u':
	case 'v': case 'w': case 'x': case 'y': case 'z':
		return true;
	default:
		return false;
	}
}
