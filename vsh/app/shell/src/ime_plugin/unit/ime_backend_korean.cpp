#include "ime_backend_common.h"

namespace {

static const uint32_t kCompatCho[19] = {
	0x3131, 0x3132, 0x3134, 0x3137, 0x3138, 0x3139, 0x3141, 0x3142,
	0x3143, 0x3145, 0x3146, 0x3147, 0x3148, 0x3149, 0x314A, 0x314B,
	0x314C, 0x314D, 0x314E
};

static const uint32_t kCompatJong[27] = {
	0x3131, 0x3132, 0x3133, 0x3134, 0x3135, 0x3136, 0x3137, 0x3139,
	0x313A, 0x313B, 0x313C, 0x313D, 0x313E, 0x313F, 0x3140, 0x3141,
	0x3142, 0x3144, 0x3145, 0x3146, 0x3147, 0x3148, 0x314A, 0x314B,
	0x314C, 0x314D, 0x314E
};

static int SplitHangulSyllable(uint16_t *outJamo, uint16_t ch)
{
	unsigned int rel = static_cast<unsigned int>(ch - 0xAC00u);
	unsigned int choIdx = rel / 588u;
	int jongIdx = static_cast<int>((rel % 588u) % 28u);
	unsigned int jungIdx = (rel % 588u) / 28u;

	const unsigned char choTable[19] = {
		'1', '2', '4', '7', '8', '9', 'A', 'B', 'C', 'E',
		'F', 'G', 'H', 'I', 'J', 'K', 'L', 'M', 'N'
	};
	uint16_t cho = 0;
	if (choIdx <= 18u)
		cho = static_cast<uint16_t>(choTable[choIdx] + 12544u);

	uint16_t jung = 0;
	if (jungIdx <= 20u)
		jung = static_cast<uint16_t>(jungIdx + 12623u);

	const unsigned char jongTable[27] = {
		'1', '2', '3', '4', '5', '6', '7', '9', ':', ';',
		'<', '=', '>', '?', '@', 'A', 'B', 'D', 'E', 'F',
		'G', 'H', 'J', 'K', 'L', 'M', 'N'
	};
	uint16_t jong = 0;
	if (jongIdx > 0 && jongIdx <= 27)
		jong = static_cast<uint16_t>(jongTable[jongIdx - 1] + 12544u);

	if (cho != 0u) {
		outJamo[0] = cho;
		outJamo[1] = jung;
		outJamo[2] = jong;
		return 0;
	}
	outJamo[0] = 0;
	outJamo[1] = 0;
	outJamo[2] = 0;
	return IME_BACKEND_ERR_INVALID;
}

static int SplitCompoundJamo(uint16_t *outParts, uint16_t jamo)
{
	if (outParts == NULL)
		return IME_BACKEND_ERR_BUSY;
	outParts[2] = 0;
	switch (jamo) {
	case 0x3133: outParts[0] = 0x3131; outParts[1] = 0x3145; return 0;
	case 0x3135: outParts[0] = 0x3134; outParts[1] = 0x3148; return 0;
	case 0x3136: outParts[0] = 0x3134; outParts[1] = 0x314E; return 0;
	case 0x313A: outParts[0] = 0x3139; outParts[1] = 0x3131; return 0;
	case 0x313B: outParts[0] = 0x3139; outParts[1] = 0x3141; return 0;
	case 0x313C: outParts[0] = 0x3139; outParts[1] = 0x3142; return 0;
	case 0x313D: outParts[0] = 0x3139; outParts[1] = 0x3145; return 0;
	case 0x313E: outParts[0] = 0x3139; outParts[1] = 0x314C; return 0;
	case 0x313F: outParts[0] = 0x3139; outParts[1] = 0x314D; return 0;
	case 0x3140: outParts[0] = 0x3139; outParts[1] = 0x314E; return 0;
	case 0x3144: outParts[0] = 0x3142; outParts[1] = 0x3145; return 0;
	case 0x3150: outParts[0] = 0x314F; outParts[1] = 0x3163; return 0;
	case 0x3152: outParts[0] = 0x3151; outParts[1] = 0x3163; return 0;
	case 0x3154: outParts[0] = 0x3153; outParts[1] = 0x3163; return 0;
	case 0x3156: outParts[0] = 0x3155; outParts[1] = 0x3163; return 0;
	case 0x3158: outParts[0] = 0x3157; outParts[1] = 0x314F; return 0;
	case 0x3159:
		outParts[0] = 0x3157; outParts[1] = 0x314F; outParts[2] = 0x3163;
		return 0;
	case 0x315A: outParts[0] = 0x3157; outParts[1] = 0x3163; return 0;
	case 0x315D: outParts[0] = 0x315C; outParts[1] = 0x3153; return 0;
	case 0x315E:
		outParts[0] = 0x315C; outParts[1] = 0x3153; outParts[2] = 0x3163;
		return 0;
	case 0x315F: outParts[0] = 0x315C; outParts[1] = 0x3163; return 0;
	case 0x3162: outParts[0] = 0x3161; outParts[1] = 0x3163; return 0;
	default:
		outParts[0] = 0;
		outParts[1] = 0;
		return IME_BACKEND_ERR_INVALID;
	}
}

__attribute__((noinline)) static uint16_t JamoToCompat(uint16_t ch)
{
	int c = ch;
	if (c >= 0x1100 && c <= 0x1112)
		return static_cast<uint16_t>(kCompatCho[c - 0x1100]);
	if (c >= 0x1161 && c <= 0x1175)
		return static_cast<uint16_t>(c + 8174);
	if (c >= 0x11A8 && c <= 0x11C2)
		return static_cast<uint16_t>(kCompatJong[c - 0x11A8]);
	return 0;
}

__attribute__((noinline)) static uint32_t ComposeUnicodeJamo(uint32_t cho, uint32_t jung,
							      uint32_t jong)
{
	if (jong < 0x11A7u || jong > 0x11C2u)
		jong = 0x11A7u;
	if (cho > 0x1112u) {
		if (jung == 0x1160u)
			return jong;
		if (jung >= 0x1161u && jung <= 0x1175u)
			return jung;
		return 0;
	}
	if (jung == 0x1160u)
		return cho;
	if (jung >= 0x1161u && jung <= 0x1175u)
		return 0xAC00u + (cho - 0x1100u) * 588u + (jung - 0x1161u) * 28u + (jong - 0x11A7u);
	return 0;
}

static int ClassifyJamoKind(uint32_t jamo)
{
	if (jamo >= 0x1100u && jamo <= 0x115Fu)
		return 1;
	if (jamo >= 0x1160u && jamo <= 0x11A7u)
		return 2;
	if (jamo >= 0x11A8u && jamo <= 0x11FFu)
		return 3;
	return 0;
}

static uint32_t CombineCompoundJung(uint32_t a, uint32_t b)
{
	switch (a) {
	case 0x1161: return (b == 0x1175) ? 0x1162u : 0u;
	case 0x1163: return (b == 0x1175) ? 0x1164u : 0u;
	case 0x1165: return (b == 0x1175) ? 0x1166u : 0u;
	case 0x1167: return (b == 0x1175) ? 0x1168u : 0u;
	case 0x1169:
		switch (b) {
		case 0x1161: return 0x116Au;
		case 0x1162: return 0x116Bu;
		case 0x1175: return 0x116Cu;
		default:     return 0u;
		}
	case 0x116A: return (b == 0x1175) ? 0x116Bu : 0u;
	case 0x116E:
		switch (b) {
		case 0x1165: return 0x116Fu;
		case 0x1166: return 0x1170u;
		case 0x1175: return 0x1171u;
		default:     return 0u;
		}
	case 0x116F: return (b == 0x1175) ? 0x1170u : 0u;
	case 0x1173: return (b == 0x1175) ? 0x1174u : 0u;
	default:     return 0u;
	}
}

static uint32_t MapLeadingChoToJong(uint32_t jamo)
{
	switch (jamo) {
	case 0x1100: return 0x11A8u;
	case 0x1101: return 0x11A9u;
	case 0x1102: return 0x11ABu;
	case 0x1103: return 0x11AEu;
	case 0x1105: return 0x11AFu;
	case 0x1106: return 0x11B7u;
	case 0x1107: return 0x11B8u;
	case 0x1109: return 0x11BAu;
	case 0x110A: return 0x11BBu;
	case 0x110B: return 0x11BCu;
	case 0x110C: return 0x11BDu;
	case 0x110E: return 0x11BEu;
	case 0x110F: return 0x11BFu;
	case 0x1110: return 0x11C0u;
	case 0x1111: return 0x11C1u;
	case 0x1112: return 0x11C2u;
	default:     return 0u;
	}
}

static inline uint32_t MapJongToLeadingCho(uint32_t jong)
{
	switch (jong) {
	case 0x11A8: return 0x1100u;
	case 0x11A9: return 0x1101u;
	case 0x11AB: return 0x1102u;
	case 0x11AE: return 0x1103u;
	case 0x11AF: return 0x1105u;
	case 0x11B7: return 0x1106u;
	case 0x11B8: return 0x1107u;
	case 0x11BA: return 0x1109u;
	case 0x11BB: return 0x110Au;
	case 0x11BC: return 0x110Bu;
	case 0x11BD: return 0x110Cu;
	case 0x11BE: return 0x110Eu;
	case 0x11BF: return 0x110Fu;
	case 0x11C0: return 0x1110u;
	case 0x11C1: return 0x1111u;
	case 0x11C2: return 0x1112u;
	default:     return 0u;
	}
}

static uint32_t CombineCompoundJong(uint32_t prevJong, uint32_t nextJamo)
{
	switch (prevJong) {
	case 0x1100:
	case 0x11A8:
		switch (nextJamo) {
		case 0x1109: case 0x11BA: return 0x11AAu;
		case 0x1101: case 0x11A8: return 0x11A9u;
		default: return 0u;
		}
	case 0x1102:
	case 0x11AB:
		switch (nextJamo) {
		case 0x1112: case 0x11C2: return 0x11ADu;
		case 0x110C: case 0x11BD: return 0x11ACu;
		default: return 0u;
		}
	case 0x1105:
	case 0x11AF:
		switch (nextJamo) {
		case 0x1100: case 0x11A8: return 0x11B0u;
		case 0x1106: case 0x11B7: return 0x11B1u;
		case 0x1107: case 0x11B8: return 0x11B2u;
		case 0x1109: case 0x11BA: return 0x11B3u;
		case 0x1110: case 0x11C0: return 0x11B4u;
		case 0x1111: case 0x11C1: return 0x11B5u;
		case 0x1112: case 0x11C2: return 0x11B6u;
		default: return 0u;
		}
	case 0x1107:
	case 0x11B8:
		switch (nextJamo) {
		case 0x1109: case 0x11BA: return 0x11B9u;
		default: return 0u;
		}
	default:
		return 0u;
	}
}

} // namespace

void ImeHangulComposer::InitDefaults()
	{
		activeFlag = 1;
		phase = 1;
		jamoSlots[0] = 0x115Fu;
		jamoSlots[1] = 0x11A7u;
		policyFlags = 0x10001u;
	}

void ImeHangulComposer::ResetAll()
	{
		for (int i = 0; i < historyCap; ++i)
			history[i] = 0;
		historyLen = 0;
		jamoSlots[0] = 0x115Fu;
		jamoSlots[1] = 0x1160u;
		jamoSlots[2] = 0x11A7u;
		phase = 1;
	}

void ImeHangulComposer::FreeBuffers()
	{
		if (this == NULL)
			return;
		if (backupHistory != NULL) {
			sce_paf_free(backupHistory);
			backupHistory = NULL;
		}
		backupLen = 0;
		backupCap = 0;
		if (history != NULL) {
			sce_paf_free(history);
			history = NULL;
		}
		historyLen = 0;
		historyCap = 0;
	}

void ImeHangulComposer::RebuildSlots()
{
	jamoSlots[0] = 0x115Fu;
	jamoSlots[1] = 0x1160u;
	jamoSlots[2] = 0x11A7u;
	uint32_t prevJung = 0;
	int jungCount = 0;
	int count = historyLen;
	for (int i = 0; i < count; ++i) {
		uint32_t ch = (static_cast<uint32_t>(i) < historyCap) ? history[i] : 0u;
		int kind = ClassifyJamoKind(ch);
		int slotIdx;
		if (kind == 1) {
			slotIdx = 1;
		} else if (kind == 2) {
			if (jungCount++ == 0) {
				prevJung = ch;
			} else {
				ch = CombineCompoundJung(prevJung, ch);
				prevJung = ch;
			}
			slotIdx = 2;
		} else if (kind == 3) {
			if (jamoSlots[2] != 0x11A7u)
				ch = CombineCompoundJong(jamoSlots[2], ch);
			jamoSlots[2] = ch;
			continue;
		} else {
			continue;
		}
		jamoSlots[slotIdx - 1] = ch;
	}
}

void ImeHangulComposer::UpdatePhase()
{
	uint32_t nextPhase = 1;
	for (int i = 0; i < historyLen; ++i) {
		if (static_cast<uint32_t>(i) >= historyCap)
			continue;
		int kind = ClassifyJamoKind(history[i]);
		if (kind == 1) {
			nextPhase = (i == 0) ? 2u : 1u;
		} else if (kind == 2) {
			switch (i) {
			case 0:
				nextPhase = 3u;
				break;
			case 1:
				nextPhase = (nextPhase == 2u) ? 3u : 4u;
				break;
			case 2:
				nextPhase = (nextPhase == 3u) ? 4u : 9u;
				break;
			case 3:
				nextPhase = 9u;
				break;
			default:
				nextPhase = 1u;
				break;
			}
		} else if (kind == 3) {
			switch (i) {
			case 0:
				break;
			case 1:
				if (nextPhase == 2u)
					nextPhase = 6u;
				break;
			case 2:
				nextPhase = 5u;
				break;
			case 3:
				if (nextPhase == 3u || nextPhase == 4u) {
					nextPhase = 5u;
					break;
				}
				/* fallthrough */
			case 4:
				if (nextPhase == 3u || nextPhase == 4u || nextPhase == 9u) {
					nextPhase = 5u;
					break;
				}
				/* fallthrough */
			case 5:
				nextPhase = 6u;
				break;
			default:
				nextPhase = 1u;
				break;
			}
		}
	}
	phase = nextPhase;
}

int ImeHangulComposer::PopLast()
	{
		if (phase == 1)
			return 0;
		if (history != NULL && historyLen > 0u)
			history[--historyLen] = 0;
		RebuildSlots();
		UpdatePhase();
		return 1;
	}

int ImeHangulComposer::PushJamo(uint32_t jamo)
	{
		uint16_t cap = historyCap;
		uint16_t len = historyLen;
		uint32_t prevLast = 0;
		if (len != 0u)
			prevLast = history[len - 1u];

		for (int i = 0; i < historyCap; ++i)
			backupHistory[i] = history[i];
		backupLen = len;
		backupCap = cap;

		int kind = ClassifyJamoKind(jamo);
		bool isVowelOrCompoundCons = false;
		bool canConvertChoToJong = false;
		if (kind != 2) {
			isVowelOrCompoundCons = true;
			canConvertChoToJong = (jamo != 0x1104u && jamo != 0x1108u && jamo != 0x110Du);
		}

		uint32_t combined = 0;
		switch (static_cast<uint16_t>(phase)) {
		case 1:
			jamoSlots[0] = 0x115Fu;
			jamoSlots[1] = 0x1160u;
			jamoSlots[2] = 0x11A7u;
			break;
		case 2:
			combined = CombineCompoundJong(prevLast, jamo);
			if (isVowelOrCompoundCons) {
				if (combined != 0u) {
					jamoSlots[0] = 0x115Fu;
					jamo = MapLeadingChoToJong(jamo);
					kind = ClassifyJamoKind(combined);
				} else {
					phase = 8;
				}
			}
			break;
		case 3:
			combined = CombineCompoundJung(prevLast, jamo);
			if (isVowelOrCompoundCons && canConvertChoToJong) {
				if (jamoSlots[0] == 0x115Fu) {
					phase = 8;
				} else {
					jamo = MapLeadingChoToJong(jamo);
					kind = ClassifyJamoKind(jamo);
				}
			} else if (combined == 0u) {
				phase = 8;
			}
			break;
		case 4: {
			uint32_t prev2 = (static_cast<uint32_t>(len - 2u) < cap)
						 ? history[len - 2u] : 0u;
			combined = CombineCompoundJung(CombineCompoundJung(prev2, prevLast), jamo);
			if (isVowelOrCompoundCons && canConvertChoToJong) {
				if (jamoSlots[0] == 0x115Fu) {
					phase = 8;
				} else {
					jamo = MapLeadingChoToJong(jamo);
					kind = ClassifyJamoKind(jamo);
				}
			} else if (combined == 0u) {
				phase = 8;
			}
			break;
		}
		case 5:
			if (isVowelOrCompoundCons) {
				combined = CombineCompoundJong(prevLast, jamo);
				if (combined != 0u) {
					jamo = MapLeadingChoToJong(jamo);
					kind = ClassifyJamoKind(combined);
				} else {
					phase = 8;
				}
			} else {
				phase = 7;
			}
			break;
		case 6:
			phase = isVowelOrCompoundCons ? 8u : 7u;
			break;
		case 9:
			if (isVowelOrCompoundCons && jamoSlots[0] == 0x115Fu) {
				phase = 8;
			} else if (canConvertChoToJong) {
				jamo = MapLeadingChoToJong(jamo);
				kind = ClassifyJamoKind(jamo);
			} else {
				phase = 8;
			}
			break;
		default:
			break;
		}

		if (phase == 7) {
			uint32_t popped = 0;
			if (history != NULL && historyLen > 0) {
				--historyLen;
				popped = history[historyLen];
				history[historyLen] = 0;
			}
			uint32_t splitCho = MapJongToLeadingCho(popped);
			RebuildSlots();
			uint16_t curCap = historyCap;
			uint32_t *curHist = history;
			for (int i = 0; i < historyCap; ++i)
				history[i] = 0;
			historyLen = 0;
			if (curHist != NULL) {
				if (curCap > 0) {
					curHist[0] = splitCho;
					historyLen = 1;
				}
				if (historyLen < historyCap)
					curHist[historyLen++] = jamo;
			}
			UpdatePhase();
			return 1;
		}
		if (phase == 8) {
			uint16_t curCap = historyCap;
			for (int i = 0; i < historyCap; ++i)
				history[i] = 0;
			historyLen = 0;
			if (history != NULL && curCap > 0) {
				history[0] = jamo;
				historyLen = 1;
			}
			UpdatePhase();
			return 1;
		}
		if (history != NULL && historyLen < historyCap)
			history[historyLen++] = jamo;
		UpdatePhase();
		if (combined != 0u)
			jamo = combined;
		jamoSlots[static_cast<uint32_t>(kind - 1)] = jamo;
		return 0;
	}
ImeKoreanBackend::ImeKoreanBackend()
	: m_preeditLen(0),
	  m_isHangulInput(false),
	  m_didSplitSyllable(false),
	  m_directMode(0),
	  m_dic(NULL),
	  m_isPredictionReady(false),
	  m_hasConfirmed(false),
	  m_mutex("SceImeKoreanBackendUnit", 0)
{
	m_reading.Reserve(180);
	m_reading.ZeroBuffer();
	sce_paf_memset(m_preeditBuf, 0, 2);
}

ImeKoreanBackend::~ImeKoreanBackend()
{
	m_reading.Clear();
}

void ImeKoreanBackend::ResetComposer()
{
	m_didSplitSyllable = false;
	m_isHangulInput = false;
	m_preeditBuf[0] = 0;
	m_preeditLen = 0;
	sce_paf_memset(&m_composer, 0, sizeof(m_composer));
	m_composer.historyCap = 6;
	m_composer.history = ImeAllocPodArray<uint32_t>(6, ImeGetHeap());
	for (int i = 0; i < m_composer.historyCap; ++i)
		m_composer.history[i] = 0;
	m_composer.historyLen = 0;
	m_composer.backupCap = 6;
	m_composer.backupHistory = ImeAllocPodArray<uint32_t>(6, ImeGetHeap());
	for (int i = 0; i < m_composer.backupCap; ++i)
		m_composer.backupHistory[i] = 0;
	m_composer.backupLen = 0;
	m_composer.InitDefaults();
	m_composer.ResetAll();
}

void ImeKoreanBackend::OpenBackend()
{
	paf::thread::RMutexLock lock(&m_mutex);
	ImeFrameworkInterface *fw = m_framework;
	m_isPredictionReady = false;
	if (fw->GetInputType() == 4 || fw->GetInputType() == 5)
		m_directMode = 1;

	ResetComposer();

	if (!fw->QueryState(1)) {
		m_dic = NULL;
		return;
	}

	m_candStore.Allocate();
	switch (fw->GetInputType()) {
	case 4:
		fw->LoadUnitDictionary(&m_dic, 15, 63, 29);
		break;
	case 5:
		fw->LoadUnitDictionary(&m_dic, 15, 63, 45);
		break;
	default:
		fw->LoadUnitDictionary(&m_dic, 15, 63, 15);
		break;
	}
}

void ImeKoreanBackend::CloseBackend()
	{
		m_mutex.Lock();
		m_candStore.Free();
		m_dic = NULL;
		if (m_composer.history != NULL) {
			delete[] m_composer.history;
			m_composer.history = NULL;
		}
		if (m_composer.backupHistory != NULL) {
			delete[] m_composer.backupHistory;
			m_composer.backupHistory = NULL;
		}
		m_composer.FreeBuffers();
		m_mutex.Unlock();
	}

void ImeKoreanBackend::OnKeyChar(uint16_t ch)
{
	m_mutex.Lock();
	if (m_framework->IsKeyInputActive()) {
		m_framework->OnInsertChar(ch);
		m_mutex.Unlock();
	} else if (ch == ' ') {
		if (!m_framework->GetPreedit()->IsEmpty()) {
			ImeString *fwPreedit = m_framework->GetPreedit();
			if (m_dic != NULL && fwPreedit->Data() != NULL) {
				m_dic->LearnWord(m_reading, *fwPreedit, m_hasConfirmed);
				m_hasConfirmed = true;
			}
			m_framework->CommitCurrent();
			m_isPredictionReady = true;
			m_framework->OnInsertChar(ch);
		} else {
			m_isPredictionReady = false;
			m_framework->OnInsertChar(ch);
		}
		m_reading.ZeroBuffer();
		sce_paf_memset(m_preeditBuf, 0, sizeof(m_preeditBuf));
		m_composer.ResetAll();
		m_mutex.Unlock();
	} else {
		HandleKeyCharInternal(ch);
		m_mutex.Unlock();
	}
}

void ImeKoreanBackend::OnEnterKey()
	{
		m_mutex.Lock();
		if (!m_framework->GetPreedit()->IsEmpty()) {
			ImeString *fwPreedit = m_framework->GetPreedit();
			if (m_dic != NULL && fwPreedit->Data() != NULL) {
				m_dic->LearnWord(m_reading, *fwPreedit, m_hasConfirmed);
				m_hasConfirmed = true;
			}
			m_framework->CommitCurrent();
		}
		m_isPredictionReady = false;
		m_hasConfirmed = false;
		m_framework->OnEnterKey();
		m_reading.ZeroBuffer();
		sce_paf_memset(m_preeditBuf, 0, sizeof(m_preeditBuf));
		m_composer.ResetAll();
		m_mutex.Unlock();
	}

void ImeKoreanBackend::SetDirectMode(int mode)
	{
		m_mutex.Lock();
		if (!m_framework->GetPreedit()->IsEmpty())
			m_framework->CommitCurrent();
		m_directMode = mode;
		m_isPredictionReady = false;
		m_reading.ZeroBuffer();
		sce_paf_memset(m_preeditBuf, 0, sizeof(m_preeditBuf));
		m_composer.ResetAll();
		m_mutex.Unlock();
	}

void ImeKoreanBackend::OnSubmit()
	{
		m_mutex.Lock();
		if (!m_framework->GetPreedit()->IsEmpty())
			m_framework->CommitCurrent();
		m_reading.ZeroBuffer();
		sce_paf_memset(m_preeditBuf, 0, sizeof(m_preeditBuf));
		m_composer.ResetAll();
		m_isPredictionReady = false;
		m_framework->OnSubmit();
		m_mutex.Unlock();
	}

void ImeKoreanBackend::OnAbort()
	{
		m_mutex.Lock();
		m_framework->Abort();
		m_isPredictionReady = false;
		m_reading.ZeroBuffer();
		sce_paf_memset(m_preeditBuf, 0, sizeof(m_preeditBuf));
		m_composer.ResetAll();
		m_mutex.Unlock();
	}

void ImeKoreanBackend::OnCaretMove(int dir)
{
	paf::thread::RMutexLock lock(&m_mutex);
	ForwardCaretMove(dir);
	if (m_framework->GetPreedit()->IsEmpty()) {
		m_isPredictionReady = false;
		m_hasConfirmed = false;
		m_reading.ZeroBuffer();
	}
}

void ImeKoreanBackend::OnBackspace()
{
	m_mutex.Lock();
	if (m_framework->QueryState(1)) {
		int jamoPos = ComputeReadingCaretOffset();
		if (ProcessBackspaceStep() == 0) {
			const uint16_t *fwBuf = m_framework->GetPreedit()->Data();
			uint32_t caret = m_framework->GetPreeditCaret();
			if (caret != 0) {
				uint32_t idx = caret - 1u;
				uint16_t parts[3];
				if (SplitHangulSyllable(parts, fwBuf[idx]) != 0) {
					if (jamoPos != 0) {
						uint32_t pos = static_cast<uint32_t>(jamoPos - 1);
						if (EraseJamoFromReading(fwBuf[idx], static_cast<int>(pos)) == 0)
							m_reading.EraseRange(pos, 1u);
					}
				} else {
					int erPos = jamoPos - 1;
					int erCount = 0;
					if (parts[2] != 0) {
						erCount = EraseJamoFromReading(parts[2], erPos);
						erPos = jamoPos - erCount - 1;
					}
					if (parts[1] != 0) {
						int jungEraseCount = EraseJamoFromReading(parts[1], erPos);
						erPos = jamoPos - (erCount + jungEraseCount) - 1;
					}
					if (parts[0] == m_reading.CharAt(static_cast<uint32_t>(erPos)))
						m_reading.EraseRange(static_cast<uint32_t>(erPos), 1u);
				}
			}
			m_framework->OnBackspace();
		}
	} else if (ProcessBackspaceStep() == 0) {
		m_framework->OnBackspace();
	}

	if (m_framework->GetPreedit()->IsEmpty()) {
		m_isPredictionReady = false;
		m_hasConfirmed = false;
		m_reading.ZeroBuffer();
	} else {
		m_isPredictionReady = true;
	}
	m_mutex.Unlock();
}

void ImeKoreanBackend::OnDelete()
	{
		m_mutex.Lock();
		if (m_framework->IsKeyInputActive())
			m_framework->OnDelete();
		m_mutex.Unlock();
	}

void ImeKoreanBackend::OnDeleteToStart()
	{
		m_mutex.Lock();
		if (!m_framework->GetPreedit()->IsEmpty()) {
			m_framework->OnDeleteToStart();
			m_isPredictionReady = false;
			m_hasConfirmed = false;
		}
		m_mutex.Unlock();
	}

void ImeKoreanBackend::OnCaretChanged(uint32_t caret)
	{
		(void)caret;
		m_mutex.Lock();
		if (m_framework->QueryState(1) == 0 && !m_framework->GetPreedit()->IsEmpty()) {
			m_framework->CommitCurrent();
			m_reading.ZeroBuffer();
		}
		sce_paf_memset(m_preeditBuf, 0, sizeof(m_preeditBuf));
		m_composer.ResetAll();
		m_mutex.Unlock();
	}

void ImeKoreanBackend::OnCaretMoved()
	{
		m_mutex.Lock();
		m_reading.ZeroBuffer();
		sce_paf_memset(m_preeditBuf, 0, sizeof(m_preeditBuf));
		m_composer.ResetAll();
		m_hasConfirmed = false;
		m_mutex.Unlock();
	}

void ImeKoreanBackend::OnClear()
	{
		static const uint16_t kEmptyWstr[] = { 0 };
		m_mutex.Lock();
		m_framework->SetPreedit(kEmptyWstr);
		m_reading.ZeroBuffer();
		sce_paf_memset(m_preeditBuf, 0, sizeof(m_preeditBuf));
		m_composer.ResetAll();
		m_mutex.Unlock();
	}

bool ImeKoreanBackend::IsPredictionReady()
	{
		m_mutex.Lock();
		bool ready = (m_dic != NULL) ? m_isPredictionReady : false;
		m_mutex.Unlock();
		return ready;
	}

int ImeKoreanBackend::SetDictionaryLanguage(int langCode)
	{
		m_mutex.Lock();
		int res = m_candStore.SetLimit(static_cast<uint32_t>(langCode));
		m_mutex.Unlock();
		return res;
	}

int ImeKoreanBackend::SelectCandidate(const ImeCandidateEntry *entry)
	{
		m_mutex.Lock();
		void *wordResult = reinterpret_cast<void *>(entry->extra);
		if (wordResult != NULL) {
			m_dic->ConfirmCandidate(wordResult, m_hasConfirmed);
			m_hasConfirmed = true;
			m_framework->SetPreeditStr(entry->text);
			m_framework->CommitCurrent();
			m_isPredictionReady = true;
		}
		m_reading.ZeroBuffer();
		sce_paf_memset(m_preeditBuf, 0, sizeof(m_preeditBuf));
		m_composer.ResetAll();
		m_mutex.Unlock();
		return 0;
	}

int ImeKoreanBackend::StartPrediction()
	{
		m_mutex.Lock();
		m_isPredictionReady = false;
		m_candStore.ResetCursor();
		if (m_framework->QueryState(1) != 0) {
			if (m_directMode == 1)
				m_dic->BeginLookup(*m_framework->GetPreedit());
			else
				m_dic->BeginLookup(m_reading);
		}
		m_mutex.Unlock();
		return 0;
	}

int ImeKoreanBackend::GetNextCandidate(ImeCandidateEntry *outEntry)
{
	paf::thread::RMutexLock lock(&m_mutex);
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

void ImeKoreanBackend::OnDeadKeyCompose(const uint16_t *str)
	{
		m_mutex.Lock();
		uint32_t fwLen = m_framework->GetPreedit()->Length();
		bool overLimit = (fwLen + 1u) >= 30u;
		m_framework->InsertPreeditString(str, 1);
		if (!overLimit)
			m_framework->OnCaretMove(0);
		if (m_framework->QueryState(1) != 0) {
			for (unsigned int i = 0; i < sce_paf_wcsnlen(reinterpret_cast<const wchar_t *>(str), 2); ++i)
				m_reading.InsertChar(static_cast<int>(m_reading.Length()), str[i]);
			if (!m_framework->GetPreedit()->IsEmpty())
				m_isPredictionReady = true;
		} else {
			m_framework->CommitCurrent();
			m_reading.ZeroBuffer();
		}
		m_mutex.Unlock();
	}

int ImeKoreanBackend::ProcessKeyInput(uint16_t ch, uint16_t **outBuf, uint16_t *outLen)
{
	ImeFrameworkInterface *fw = m_framework;
	*outBuf = m_preeditBuf;
	m_preeditLen = 0;

	if ((ch < 0xAC00u || ch > 0xD7AFu) &&
	    (ch < 0x1100u || ch > 0x11FFu) &&
	    (ch < 0x3130u || ch > 0x318Fu)) {
		m_composer.ResetAll();
		m_preeditBuf[m_preeditLen++] = ch;
		m_preeditBuf[m_preeditLen] = 0;
		m_isHangulInput = false;
		if (fw->GetInputType() != 4 && fw->GetInputType() != 5 &&
		    sce_paf_wcsnlen(reinterpret_cast<const wchar_t *>(m_preeditBuf), 2) != 0u) {
			if (!fw->QueryState(1)) {
				fw->CommitCurrent();
				m_reading.ZeroBuffer();
				fw->CommitAndInsertString(m_preeditBuf);
			} else {
				fw->InsertPreeditString(m_preeditBuf, 1);
				if (ch == '.' || ch == ',' || ch == '!' || ch == '?') {
					ImeString *fwPreedit = m_framework->GetPreedit();
					if (m_dic != NULL && fwPreedit->Data() != NULL) {
						m_dic->LearnWord(m_reading, *fwPreedit, m_hasConfirmed);
						m_hasConfirmed = true;
					}
					fw->CommitCurrent();
					m_reading.ZeroBuffer();
				}
			}
		}
		sce_paf_memset(m_preeditBuf, 0, sizeof(m_preeditBuf));
		return 0;
	}

	m_isHangulInput = true;
	m_didSplitSyllable = false;
	int split = m_composer.PushJamo(ch);
	int composed = static_cast<uint16_t>(ComposeUnicodeJamo(
		m_composer.jamoSlots[0], m_composer.jamoSlots[1], m_composer.jamoSlots[2]));
	uint16_t &preeditCh = m_preeditBuf[m_preeditLen++];
	preeditCh = (composed >= 0x1100 && composed <= 0x11F9)
		? JamoToCompat(static_cast<uint16_t>(composed))
		: static_cast<uint16_t>(composed);
	m_preeditBuf[m_preeditLen] = 0;

	if (split != 0) {
		m_didSplitSyllable = true;
		uint16_t mergedBuf[5];
		sce_paf_memset(mergedBuf, 0, sizeof(mergedBuf));
		if (m_framework->QueryState(1)) {
			for (int i = 0; i < 2 && m_preeditBuf[i] != 0; ++i)
				mergedBuf[i] = m_preeditBuf[i];
		} else {
			fw->SetPreedit(m_preeditBuf);
			fw->CommitCurrent();
		}
		m_preeditLen = 0;
		m_composer.RebuildSlots();
		int nextComp = static_cast<uint16_t>(ComposeUnicodeJamo(
			m_composer.jamoSlots[0], m_composer.jamoSlots[1], m_composer.jamoSlots[2]));
		uint16_t &nextPreeditCh = m_preeditBuf[m_preeditLen++];
		nextPreeditCh = (nextComp >= 0x1100 && nextComp <= 0x11F9)
			? JamoToCompat(static_cast<uint16_t>(nextComp))
			: static_cast<uint16_t>(nextComp);
		m_preeditBuf[m_preeditLen] = 0;

		if (m_framework->QueryState(1)) {
			if (!m_framework->GetPreedit()->IsEmpty() &&
			    m_framework->GetPreedit()->Length() < 30u) {
				m_framework->OnBackspace();
			}
			uint16_t *dstPtr = &mergedBuf[sce_paf_wcsnlen(
				reinterpret_cast<const wchar_t *>(mergedBuf), 4)];
			for (int i = 0; i < 2; ++i) {
				if (m_preeditBuf[i] == 0) {
					*dstPtr = 0;
					break;
				}
				*dstPtr++ = m_preeditBuf[i];
			}
			mergedBuf[sce_paf_wcsnlen(reinterpret_cast<const wchar_t *>(mergedBuf), 4)] = 0;
			*outLen = static_cast<uint16_t>(
				sce_paf_wcsnlen(reinterpret_cast<const wchar_t *>(mergedBuf), 4));
			fw->InsertPreeditString(mergedBuf, 1);
			return 0;
		}
	}

	*outLen = m_preeditLen;
	return 1;
}

int ImeKoreanBackend::ComputeReadingCaretOffset()
	{
		uint32_t caret = m_framework->GetPreeditCaret();
		const uint16_t *fwBuf = m_framework->GetPreedit()->Data();
		if (caret == m_framework->GetPreedit()->Length())
			return static_cast<int>(m_reading.Length());

		int pos = 0;
		uint16_t parts[3];
		uint16_t sub[3];
		for (uint32_t i = 0; i < caret; ++i) {
			if (m_reading.CharAt(static_cast<uint32_t>(pos)) == fwBuf[i]) {
				++pos;
			} else if (SplitHangulSyllable(parts, fwBuf[i]) != 0) {
				if (SplitCompoundJamo(sub, fwBuf[i]) == 0) {
					for (int k = 0; k < 3 && sub[k] != 0; ++k) {
						if (m_reading.CharAt(static_cast<uint32_t>(pos)) == sub[k])
							++pos;
					}
				}
			} else {
				if (m_reading.CharAt(static_cast<uint32_t>(pos)) == parts[0])
					++pos;
				if (parts[1] != 0) {
					if (m_reading.CharAt(static_cast<uint32_t>(pos)) == parts[1]) {
						++pos;
					} else if (SplitCompoundJamo(sub, parts[1]) == 0) {
						for (int k = 0; k < 3 && sub[k] != 0; ++k) {
							if (m_reading.CharAt(static_cast<uint32_t>(pos)) == sub[k])
								++pos;
						}
					}
				}
				if (parts[2] != 0) {
					if (m_reading.CharAt(static_cast<uint32_t>(pos)) == parts[2]) {
						++pos;
					} else if (SplitCompoundJamo(sub, parts[2]) == 0) {
						for (int k = 0; k < 3 && sub[k] != 0; ++k) {
							if (m_reading.CharAt(static_cast<uint32_t>(pos)) == sub[k])
								++pos;
						}
					}
				}
			}
		}
		return pos;
	}

void ImeKoreanBackend::HandleKeyCharInternal(uint16_t ch)
	{
		if (m_framework->GetPreedit()->Length() < 30u) {
			int jamoCh = ch;
			int insertAt = ComputeReadingCaretOffset();
			if (jamoCh >= 0x1100 && jamoCh <= 0x11F9)
				jamoCh = JamoToCompat(static_cast<uint16_t>(jamoCh));
			uint16_t sub[3];
			if (SplitCompoundJamo(sub, static_cast<uint16_t>(jamoCh)) == 0) {
				for (int i = 0; i < 3; ++i) {
					if (sub[i] == 0)
						break;
					m_reading.InsertChar(insertAt + i, sub[i]);
				}
			} else {
				m_reading.InsertChar(insertAt, static_cast<uint16_t>(jamoCh));
			}
		}

		if ((m_framework->GetInputType() == 5 || m_framework->GetInputType() == 4) && ch == '.') {
			if (!m_framework->GetPreedit()->IsEmpty()) {
				ImeString *fwPreedit = m_framework->GetPreedit();
				if (m_dic != NULL && fwPreedit->Data() != NULL) {
					m_dic->LearnWord(m_reading, *fwPreedit, m_hasConfirmed);
					m_hasConfirmed = true;
				}
				m_framework->CommitCurrent();
				m_reading.ZeroBuffer();
				sce_paf_memset(m_preeditBuf, 0, sizeof(m_preeditBuf));
				m_composer.ResetAll();
			}
		}

		bool replaceExisting = true;
		if (m_preeditBuf[0] == 0 ||
		    m_framework->GetPreedit()->Length() == 0u ||
		    m_framework->GetPreedit()->Length() >= 30u) {
			replaceExisting = false;
		}

		uint16_t *outPtr;
		uint16_t outLen;
		if (ProcessKeyInput(ch, &outPtr, &outLen) != 0) {
			const uint16_t *curPreedit = m_framework->GetPreedit()->Data();
			if (curPreedit[0] == '.') {
				ImeString *fwPreedit = m_framework->GetPreedit();
				if (m_dic != NULL && fwPreedit->Data() != NULL) {
					m_dic->LearnWord(m_reading, *fwPreedit, m_hasConfirmed);
					m_hasConfirmed = true;
				}
				m_framework->CommitCurrent();
				m_reading.ZeroBuffer();
			}
			if (m_framework->QueryState(1) != 0) {
				if (replaceExisting)
					m_framework->OnBackspace();
				m_framework->InsertPreeditString(outPtr, 1);
			} else {
				m_framework->SetPreedit(outPtr);
			}
		} else {
			if ((m_framework->GetInputType() == 5 || m_framework->GetInputType() == 4) &&
			    !m_isHangulInput) {
				if (!m_framework->QueryState(1))
					m_framework->OnInsertChar(ch);
				else
					m_framework->InsertPreeditChar(ch, 0);
			}
		}

		if (!m_framework->GetPreedit()->IsEmpty())
			m_isPredictionReady = true;
	}

int ImeKoreanBackend::EraseJamoFromReading(uint16_t targetCh, int pos)
	{
		uint16_t sub[3];
		int erased = 0;
		int ret = SplitCompoundJamo(sub, targetCh);
		if (ret == 0) {
			for (int i = 2; i >= 0; --i) {
				if (sub[i] != 0 &&
				    m_reading.CharAt(static_cast<uint32_t>(pos - erased)) == sub[i]) {
					m_reading.EraseRange(static_cast<uint32_t>(pos - erased), 1u);
					++erased;
				}
			}
		} else if (ret == IME_BACKEND_ERR_INVALID) {
			m_reading.EraseRange(static_cast<uint32_t>(pos), 1u);
			erased = 1;
		}
		return erased;
	}

int ImeKoreanBackend::ProcessBackspaceStep()
{
	ImeFrameworkInterface *fw = m_framework;
	int rPos = ComputeReadingCaretOffset();
	int erasedCount = 0;
	if (m_composer.phase == 3u) {
		int ch = static_cast<uint16_t>(m_composer.jamoSlots[1]);
		if (ch >= 0x1100 && ch <= 0x11F9)
			ch = JamoToCompat(static_cast<uint16_t>(ch));
		erasedCount = EraseJamoFromReading(static_cast<uint16_t>(ch), rPos - 1);
	} else if (m_composer.phase == 5u) {
		int ch = static_cast<uint16_t>(m_composer.jamoSlots[2]);
		if (ch >= 0x1100 && ch <= 0x11F9)
			ch = JamoToCompat(static_cast<uint16_t>(ch));
		erasedCount = EraseJamoFromReading(static_cast<uint16_t>(ch), rPos - 1);
	} else if (m_composer.phase == 4u) {
		int ch = static_cast<uint16_t>(m_composer.jamoSlots[1]);
		if (ch >= 0x1100 && ch <= 0x11F9)
			ch = JamoToCompat(static_cast<uint16_t>(ch));
		uint16_t parts[3];
		SplitCompoundJamo(parts, static_cast<uint16_t>(ch));
		if (parts[2] != 0) {
			m_reading.EraseRange(static_cast<uint32_t>(rPos - 2), 2u);
			erasedCount = 2;
		}
	}

	int hasState = m_composer.PopLast();
	if (hasState == 0) {
		m_isHangulInput = false;
		return 0;
	}
	uint32_t comp = ComposeUnicodeJamo(
		m_composer.jamoSlots[0], m_composer.jamoSlots[1], m_composer.jamoSlots[2]);
	m_preeditLen = 0;
	if (comp != 0x11A7u) {
		int ch = static_cast<uint16_t>(comp);
		uint16_t &slot = m_preeditBuf[m_preeditLen++];
		slot = (ch >= 0x1100 && ch <= 0x11F9)
			? JamoToCompat(static_cast<uint16_t>(ch))
			: static_cast<uint16_t>(ch);
	}
	m_preeditBuf[m_preeditLen] = 0;
	fw->OnBackspace();
	if (m_preeditBuf[0] != 0)
		fw->InsertPreeditString(m_preeditBuf, 1);
	if (erasedCount == 0)
		m_reading.EraseRange(static_cast<uint32_t>(rPos - 1), 1u);
	m_preeditLen = 0;
	m_didSplitSyllable = false;
	return hasState;
}

extern "C" int ImeKoDecomposeHangul(uint16_t *dst, unsigned int maxLen, const uint16_t *src)
{
	if (dst == NULL)
		return IME_BACKEND_ERR_BUSY;

	int srcLen = static_cast<int>(
		sce_paf_wcsnlen(reinterpret_cast<const wchar_t *>(src), 30));
	if (srcLen == 0)
		return IME_BACKEND_ERR_INVALID;

	unsigned int outIdx = 0;
	uint16_t jamo[3];
	uint16_t parts[3];
	for (int i = 0; i < srcLen; ++i) {
		if (SplitHangulSyllable(jamo, src[i]) != 0) {
			if (outIdx >= maxLen)
				return IME_BACKEND_ERR_BUSY;
			if (SplitCompoundJamo(parts, src[i]) != 0) {
				dst[outIdx++] = src[i];
			} else {
				for (int k = 0; k < 3 && parts[k] != 0; ++k) {
					if (outIdx >= maxLen)
						return IME_BACKEND_ERR_BUSY;
					dst[outIdx++] = parts[k];
				}
			}
		} else {
			if (outIdx >= maxLen)
				return IME_BACKEND_ERR_BUSY;
			dst[outIdx++] = jamo[0];
			if (jamo[1] != 0) {
				if (SplitCompoundJamo(parts, jamo[1]) != 0) {
					if (outIdx >= maxLen)
						return IME_BACKEND_ERR_BUSY;
					dst[outIdx++] = jamo[1];
				} else {
					for (int k = 0; k < 3 && parts[k] != 0; ++k) {
						if (outIdx >= maxLen)
							return IME_BACKEND_ERR_BUSY;
						dst[outIdx++] = parts[k];
					}
				}
			}
			if (jamo[2] != 0) {
				if (SplitCompoundJamo(parts, jamo[2]) != 0) {
					if (outIdx >= maxLen)
						return IME_BACKEND_ERR_BUSY;
					dst[outIdx++] = jamo[2];
				} else {
					for (int k = 0; k < 3 && parts[k] != 0; ++k) {
						if (outIdx >= maxLen)
							return IME_BACKEND_ERR_BUSY;
						dst[outIdx++] = parts[k];
					}
				}
			}
		}
	}
	if (outIdx < maxLen)
		dst[outIdx] = 0;
	return 0;
}
