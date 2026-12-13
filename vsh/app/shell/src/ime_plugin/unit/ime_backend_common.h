#ifndef IME_PLUGIN_UNIT_IME_BACKEND_COMMON_H
#define IME_PLUGIN_UNIT_IME_BACKEND_COMMON_H

#include <stdint.h>
#include <std/string.h>
#include <thread/thread.h>
#include "osk_common.h"
#include "ime_iwnn_c_api.h"

#define IME_BACKEND_ERR_BUSY		((int)0x801007A3)
#define IME_BACKEND_ERR_NO_CAND		((int)0x801007A4)
#define IME_BACKEND_ERR_NOT_READY	((int)0x801007A9)
#define IME_BACKEND_ERR_LIMIT		((int)0x801007AB)
#define IME_BACKEND_ERR_INVALID		((int)0x801007AC)

struct ImeBackendCandidateStore {
	ImeBackendCandidateStore();
	void Allocate();
	void Free();
	int SetLimit(uint32_t limit);
	void ResetCursor();
	IwnnWordResult *NextSlot();
	void Advance();

	IwnnWordResult *entries;
	uint32_t maxCount;
	uint32_t cursor;
};

class ImeUnitKeyHandlerBase : public ImeUnitKeyHandler {
public:
	ImeUnitKeyHandlerBase() : m_framework(NULL)
	{
	}

	virtual ~ImeUnitKeyHandlerBase()
	{
	}

	int MapBackendToDicId(int backendId);

	void ForwardCaretMove(int dir)
	{
		switch (dir) {
		case 0:
			m_framework->OnCaretMove(0);
			break;
		case 1:
			m_framework->OnCaretMove(1);
			break;
		case 2:
			m_framework->OnCaretMove(2);
			break;
		case 3:
			m_framework->OnCaretMove(3);
			break;
		default:
			break;
		}
	}

	ImeFrameworkInterface *m_framework;
	int m_mode;
	ImeBackendCandidateStore m_candStore;
};


static inline int ImeCalcDicModeForInputType(SceUInt32 inputType, bool checkBackend10,
					     int backendId)
{
	if (inputType > 4) {
		if (inputType <= 5)
			return 45;
		return 15;
	}
	if (inputType > 3) {
		if (checkBackend10 && backendId == 10)
			return 29;
		return 31;
	}
	return 15;
}

class ImeFuzzyCharFilter {
public:
	explicit ImeFuzzyCharFilter(int layoutMode) : m_layoutMode(layoutMode)
	{
	}

	virtual ~ImeFuzzyCharFilter()
	{
	}

	virtual void BuildForPreedit(const ImeString &preedit) = 0;
	virtual void *GetTable() = 0;

	int m_layoutMode;
};

ImeFuzzyCharFilter *ImeCreateFuzzyFilter(int layoutMode);
struct ImeJpKanaConverter;

class ImeEuropeanBackend : public ImeUnitKeyHandlerBase {
public:
	explicit ImeEuropeanBackend(int backendId);
	virtual ~ImeEuropeanBackend();

	virtual void OpenBackend();
	virtual void CloseBackend();
	virtual void OnKeyChar(uint16_t ch);
	virtual void OnEnterKey();
	virtual void SetDirectMode(int mode);
	virtual void OnSubmit();
	virtual void OnAbort();
	virtual void OnCaretMove(int dir);
	virtual void OnBackspace();
	virtual void OnDelete();
	virtual void OnDeleteToStart();
	virtual void OnCaretChanged(uint32_t caret);
	virtual void OnCaretMoved();
	virtual void OnClear();
	virtual bool IsPredictionReady();
	virtual int SetDictionaryLanguage(int langCode);
	virtual int SelectCandidate(const ImeCandidateEntry *entry);
	virtual int StartPrediction();
	virtual int GetNextCandidate(ImeCandidateEntry *outEntry);
	virtual void OnDeadKeyCompose(const uint16_t *str);

private:
	void ProcessNonSpaceKeyChar(uint16_t ch);

	ImeFuzzyCharFilter *m_charFilter;
	ImeDictionaryBase *m_dic;
	int m_backendId;
	bool m_autoCapsNext;
	bool m_isPredictionReady;
	bool m_hasAutoSpace;
	bool m_hasConfirmed;
	paf::thread::RMutex m_mutex;
};

class ImeJapaneseBackend : public ImeUnitKeyHandlerBase {
public:
	ImeJapaneseBackend();
	virtual ~ImeJapaneseBackend();

	virtual void OpenBackend();
	virtual void CloseBackend();
	virtual void OnKeyChar(uint16_t ch);
	virtual void OnEnterKey();
	virtual void SetDirectMode(int mode);
	virtual void OnSubmit();
	virtual void OnAbort();
	virtual void OnCaretMove(int dir);
	virtual void OnBackspace();
	virtual void OnDelete();
	virtual void OnDeleteToStart();
	virtual void OnCaretChanged(uint32_t caret);
	virtual void OnCaretMoved();
	virtual void OnClear();
	virtual bool IsPredictionReady();
	virtual int SetDictionaryLanguage(int langCode);
	virtual int SelectCandidate(const ImeCandidateEntry *entry);
	virtual int StartPrediction();
	virtual int GetNextCandidate(ImeCandidateEntry *outEntry);
	virtual void OnDeadKeyCompose(const uint16_t *str);

	bool GetConversionText(int mode, paf::wstring *outText);

private:
	bool AllowKanaPreedit(uint16_t ch) const;
	int IsPureKana(const uint16_t *str, size_t maxLen);
	int NextDictCandidate(ImeCandidateEntry *outEntry);

	uint32_t m_maxCand;
	bool m_isPredictionReady;
	int m_directMode;
	bool m_hasConfirmed;
	ImeDictionaryBase *m_dic;
	ImeJpKanaConverter *m_converter;
	int m_candStage;
	uint32_t m_candStageMask;
	uint16_t m_dictCandCount;
	paf::thread::RMutex m_mutex;
};

struct ImeHangulComposer {
	uint32_t activeFlag;
	uint32_t phase;
	uint32_t jamoSlots[3];
	uint32_t policyFlags;
	uint32_t *history;
	uint16_t historyLen;
	uint16_t historyCap;
	uint32_t *backupHistory;
	uint16_t backupLen;
	uint16_t backupCap;

	__attribute__((noinline)) void InitDefaults();
	__attribute__((noinline)) void ResetAll();
	__attribute__((noinline)) void FreeBuffers();
	void RebuildSlots();
	void UpdatePhase();
	__attribute__((noinline)) int PopLast();
	int PushJamo(uint32_t jamo);
};

class ImeKoreanBackend : public ImeUnitKeyHandlerBase {
public:
	ImeKoreanBackend();
	virtual ~ImeKoreanBackend();

	virtual void OpenBackend();
	virtual void CloseBackend();
	virtual void OnKeyChar(uint16_t ch);
	virtual void OnEnterKey();
	virtual void SetDirectMode(int mode);
	virtual void OnSubmit();
	virtual void OnAbort();
	virtual void OnCaretMove(int dir);
	virtual void OnBackspace();
	virtual void OnDelete();
	virtual void OnDeleteToStart();
	virtual void OnCaretChanged(uint32_t caret);
	virtual void OnCaretMoved();
	virtual void OnClear();
	virtual bool IsPredictionReady();
	virtual int SetDictionaryLanguage(int langCode);
	virtual int SelectCandidate(const ImeCandidateEntry *entry);
	virtual int StartPrediction();
	virtual int GetNextCandidate(ImeCandidateEntry *outEntry);
	virtual void OnDeadKeyCompose(const uint16_t *str);

private:
	int ProcessKeyInput(uint16_t ch, uint16_t **outBuf, uint16_t *outLen);
	int ComputeReadingCaretOffset();
	void HandleKeyCharInternal(uint16_t ch);
	__attribute__((noinline)) void ResetComposer();
	__attribute__((noinline)) int EraseJamoFromReading(uint16_t targetCh, int pos);
	int ProcessBackspaceStep();

	ImeHangulComposer m_composer;
	ImeString m_reading;
	uint16_t m_preeditBuf[3];
	uint16_t m_preeditLen;
	bool m_isHangulInput;
	bool m_didSplitSyllable;
	int m_directMode;
	ImeDictionaryBase *m_dic;
	bool m_isPredictionReady;
	bool m_hasConfirmed;
	paf::thread::RMutex m_mutex;
};

class ImeChineseBackend : public ImeUnitKeyHandlerBase {
public:
	explicit ImeChineseBackend(int backendId);
	virtual ~ImeChineseBackend();

	virtual void OpenBackend();
	virtual void CloseBackend();
	virtual void OnKeyChar(uint16_t ch);
	virtual void OnEnterKey();
	virtual void SetDirectMode(int mode);
	virtual void OnSubmit();
	virtual void OnAbort();
	virtual void OnCaretMove(int dir);
	virtual void OnBackspace();
	virtual void OnDeleteToStart();
	virtual void OnCaretChanged(uint32_t caret);
	virtual void OnCaretMoved();
	virtual void OnClear();
	virtual bool IsPredictionReady();
	virtual int SetDictionaryLanguage(int langCode);
	virtual int SelectCandidate(const ImeCandidateEntry *entry);
	virtual int StartPrediction();
	virtual int GetNextCandidate(ImeCandidateEntry *outEntry);
	virtual void OnDeadKeyCompose(const uint16_t *str);

private:
	bool IsZhuyinToneOrSpace(uint16_t ch) const;
	bool IsCangjieKey(uint16_t ch) const;
	bool IsBopomofoOrTone(uint16_t ch) const;
	bool IsPinYin6AlnumKey(uint16_t ch) const;
	bool IsStroke4AlnumKey(uint16_t ch) const;

	uint32_t m_maxCand;
	bool m_isPredictionReady;
	bool m_hasConfirmed;
	ImeString m_preedit;
	int m_caret;
	int m_directMode;
	int m_backendId;
	ImeDictionaryBase *m_dic;
	uint16_t m_candStage;
	uint16_t m_candCount;
	paf::thread::RMutex m_mutex;
};

class ImeBasicLatinBackend : public ImeUnitKeyHandlerBase {
public:
	ImeBasicLatinBackend();
	virtual ~ImeBasicLatinBackend();

	virtual void OpenBackend();
	virtual void CloseBackend();
	virtual void OnKeyChar(uint16_t ch);
	virtual void OnEnterKey();
	virtual void SetDirectMode(int mode);
	virtual void OnSubmit();
	virtual void OnAbort();
	virtual void OnCaretMove(int dir);
	virtual void OnBackspace();
	virtual void OnDelete();
	virtual void OnDeleteToStart();
	virtual void OnCaretChanged(uint32_t caret);
	virtual void OnCaretMoved();
	virtual void OnClear();
	virtual bool IsPredictionReady();
	virtual int SetDictionaryLanguage(int langCode);
	virtual int SelectCandidate(const ImeCandidateEntry *entry);
	virtual int StartPrediction();
	virtual int GetNextCandidate(ImeCandidateEntry *outEntry);
	virtual void OnDeadKeyCompose(const uint16_t *str);

private:
	paf::thread::RMutex m_mutex;
};

#endif
