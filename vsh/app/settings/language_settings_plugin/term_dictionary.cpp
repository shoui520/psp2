#include "term_dictionary.h"
#include "language_settings_handler.h"
#include <std/stdlib.h>
#include <std/string.h>
#include <ime/ime.h>
#include <common/shared_ptr.h>
#include <widget/w_file_list.h>

#define TERM_DIC_MAX_WORDS	50
#define TERM_DIC_WORD_LEN	25
#define TERM_DIC_LANG_JP	15

#define SCE_IME_ERROR_DIC_NO_WORDS	((int)0x80100781)
#define SCE_IME_ERROR_DIC_DUPLICATE	((int)0x80100786)
#define SCE_IME_ERROR_NO_MEMORY		((int)0x80100800)

struct ImeDicWordPair {
	wchar_t yomi[26];
	wchar_t tango[26];
};

namespace {

class DictionaryLoadJob : public paf::job::JobItem {
public:
	DictionaryLoadJob(int langId, TermDictListener *listener);

	virtual ~DictionaryLoadJob()
	{
		if (m_words != NULL)
			sce_paf_free(m_words);
	}

	virtual int Run()
	{
		if (IsCanceled())
			return 0;
		if (m_words == NULL)
			return SCE_IME_ERROR_NO_MEMORY;

		int result = 0;
		sce_paf_memset(m_words, 0, sizeof(ImeDicWordPair) * TERM_DIC_MAX_WORDS);
		SceUInt64 imeLang = languageSettingsGetImeLanguage(m_langId);
		int ret = sceImeDicGetWords(imeLang, m_words);
		if (ret < 0) {
			if (ret == SCE_IME_ERROR_DIC_NO_WORDS)
				m_wordCount = 0;
			else
				result = ret;
		} else {
			m_wordCount = ret;
		}
		return result;
	}

	virtual void Finish(int result)
	{
		if (IsCanceled())
			return;

		for (int i = 0; i < m_wordCount; ++i) {
			const wchar_t *tango = m_words[i].tango;
			if (m_langId == TERM_DIC_LANG_JP) {
				const wchar_t *yomi = m_words[i].yomi;
				TermEntry entry(yomi, tango, false);
				TermDictManager::GetInstance()->insertSorted(entry);
			} else {
				TermEntry entry(NULL, tango, false);
				TermDictManager::GetInstance()->insertSorted(entry);
			}
		}

		if (m_listener != NULL)
			m_listener->onLoadComplete(result);
	}

private:
	int m_langId;
	ImeDicWordPair *m_words;
	int m_wordCount;
	TermDictListener *m_listener;
};

class DictionaryAddJob : public paf::job::JobItem {
public:
	DictionaryAddJob(int langId, const TermEntry &entry, TermDictListener *listener);

	virtual ~DictionaryAddJob() {}

	virtual int Run()
	{
		if (IsCanceled())
			return 0;

		ImeDicWordPair word;
		sce_paf_memset(&word, 0, sizeof(word));
		if (m_langId == TERM_DIC_LANG_JP)
			sce_paf_wcsncpy(word.yomi, m_entry.yomi.c_str(), TERM_DIC_WORD_LEN);
		else
			sce_paf_wcsncpy(word.yomi, m_entry.tango.c_str(), TERM_DIC_WORD_LEN);
		sce_paf_wcsncpy(word.tango, m_entry.tango.c_str(), TERM_DIC_WORD_LEN);

		SceUInt64 imeLang = languageSettingsGetImeLanguage(m_langId);
		int ret = sceImeDicAddWord(imeLang, (const SceImeDicWord *)&word);
		if (ret == SCE_IME_ERROR_DIC_DUPLICATE)
			ret = 0;
		return ret;
	}

	virtual void Finish(int result)
	{
		if (IsCanceled())
			return;
		if (result != 0)
			TermDictManager::GetInstance()->resetLastEntry();
		if (m_listener != NULL)
			m_listener->onAddComplete(result);
	}

private:
	int m_langId;
	TermEntry m_entry;
	TermDictListener *m_listener;
};

class DictionaryDelJob : public paf::job::JobItem {
public:
	DictionaryDelJob(int langId, TermDictListener *listener);

	virtual ~DictionaryDelJob() {}

	virtual int Run()
	{
		if (IsCanceled())
			return 0;

		int ret = 0;
		for (paf::vector<TermEntry>::iterator it = m_deleteList.begin();
		     it != m_deleteList.end(); ++it) {
			TermEntry entry = *it;
			ImeDicWordPair word;
			sce_paf_memset(&word, 0, sizeof(word));
			if (m_langId == TERM_DIC_LANG_JP)
				sce_paf_wcsncpy(word.yomi, entry.yomi.c_str(), TERM_DIC_WORD_LEN);
			else
				sce_paf_wcsncpy(word.yomi, entry.tango.c_str(), TERM_DIC_WORD_LEN);
			sce_paf_wcsncpy(word.tango, entry.tango.c_str(), TERM_DIC_WORD_LEN);

			SceUInt64 imeLang = languageSettingsGetImeLanguage(m_langId);
			ret = sceImeDicDeleteWord(imeLang, (const SceImeDicWord *)&word);
			if (IsCanceled())
				break;
			if (ret != 0)
				break;
		}
		return ret;
	}

	virtual void Finish(int result)
	{
		if (IsCanceled())
			return;
		if (m_listener != NULL)
			m_listener->onDeleteComplete(result);
	}

private:
	int m_langId;
	paf::vector<TermEntry> m_deleteList;
	int m_reserved;
	TermDictListener *m_listener;
};

class DictionaryModJob : public paf::job::JobItem {
public:
	DictionaryModJob(int langId, const TermEntry &oldEntry, const TermEntry &newEntry,
			 TermDictListener *listener);

	virtual ~DictionaryModJob() {}

	virtual int Run()
	{
		if (IsCanceled())
			return 0;
		if (sce_paf_wcscmp(m_newEntry.yomi.c_str(), m_oldEntry.yomi.c_str()) == 0 &&
		    sce_paf_wcscmp(m_newEntry.tango.c_str(), m_oldEntry.tango.c_str()) == 0) {
			return 0;
		}

		ImeDicWordPair oldWord;
		ImeDicWordPair newWord;
		sce_paf_memset(&oldWord, 0, sizeof(oldWord));
		sce_paf_memset(&newWord, 0, sizeof(newWord));
		if (m_langId == TERM_DIC_LANG_JP) {
			sce_paf_wcsncpy(oldWord.yomi, m_oldEntry.yomi.c_str(), TERM_DIC_WORD_LEN);
			sce_paf_wcsncpy(newWord.yomi, m_newEntry.yomi.c_str(), TERM_DIC_WORD_LEN);
		} else {
			sce_paf_wcsncpy(oldWord.yomi, m_oldEntry.tango.c_str(), TERM_DIC_WORD_LEN);
			sce_paf_wcsncpy(newWord.yomi, m_newEntry.tango.c_str(), TERM_DIC_WORD_LEN);
		}
		sce_paf_wcsncpy(oldWord.tango, m_oldEntry.tango.c_str(), TERM_DIC_WORD_LEN);
		sce_paf_wcsncpy(newWord.tango, m_newEntry.tango.c_str(), TERM_DIC_WORD_LEN);

		SceUInt64 imeLang = languageSettingsGetImeLanguage(m_langId);
		int ret = sceImeDicReplaceWord(imeLang, (const SceImeDicWord *)&oldWord,
					       (const SceImeDicWord *)&newWord);
		if (ret == SCE_IME_ERROR_DIC_DUPLICATE) {
			ImeDicWordPair delWord;
			sce_paf_memset(&delWord, 0, sizeof(delWord));
			if (m_langId == TERM_DIC_LANG_JP)
				sce_paf_wcsncpy(delWord.yomi, m_oldEntry.yomi.c_str(), TERM_DIC_WORD_LEN);
			else
				sce_paf_wcsncpy(delWord.yomi, m_oldEntry.tango.c_str(), TERM_DIC_WORD_LEN);
			sce_paf_wcsncpy(delWord.tango, m_oldEntry.tango.c_str(), TERM_DIC_WORD_LEN);
			ret = sceImeDicDeleteWord(imeLang, (const SceImeDicWord *)&delWord);
		}
		return ret;
	}

	virtual void Finish(int result)
	{
		if (IsCanceled())
			return;
		if (result != 0)
			TermDictManager::GetInstance()->resetLastEntry();
		if (m_listener != NULL)
			m_listener->onModifyComplete(result);
	}

private:
	int m_langId;
	TermEntry m_oldEntry;
	TermEntry m_newEntry;
	TermDictListener *m_listener;
};

DictionaryLoadJob::DictionaryLoadJob(int langId, TermDictListener *listener)
	: paf::job::JobItem("DictionaryLoadJob", NULL),
	  m_langId(langId),
	  m_words(NULL),
	  m_wordCount(0),
	  m_listener(listener)
{
	m_words = (ImeDicWordPair *)sce_paf_malloc(sizeof(ImeDicWordPair) * TERM_DIC_MAX_WORDS);
}

DictionaryAddJob::DictionaryAddJob(int langId, const TermEntry &entry, TermDictListener *listener)
	: paf::job::JobItem("DictionaryAddJob", NULL),
	  m_langId(langId),
	  m_listener(listener)
{
	m_entry = entry;
}

DictionaryDelJob::DictionaryDelJob(int langId, TermDictListener *listener)
	: paf::job::JobItem("DictionaryDelJob", NULL),
	  m_langId(langId),
	  m_reserved(0),
	  m_listener(listener)
{
	m_deleteList.clear();
	paf::vector<TermEntry> &entries = TermDictManager::GetInstance()->getEntries();
	for (paf::vector<TermEntry>::iterator it = entries.begin(); it != entries.end(); ++it) {
		TermEntry entry = *it;
		if (entry.selected)
			m_deleteList.push_back(entry);
	}
}

DictionaryModJob::DictionaryModJob(int langId, const TermEntry &oldEntry, const TermEntry &newEntry,
				   TermDictListener *listener)
	: paf::job::JobItem("DictionaryModJob", NULL),
	  m_langId(langId),
	  m_listener(listener)
{
	m_oldEntry = oldEntry;
	m_newEntry = newEntry;
}

} /* namespace */

TermDictManager *TermDictManager::s_instance = NULL;

TermDictManager::TermDictManager(int langId)
	: m_reserved(0),
	  m_langId(langId)
{
	m_entries.clear();
	m_lastEntry = TermEntry();
}

void TermDictManager::Create(int langId)
{
	if (s_instance == NULL)
		s_instance = new TermDictManager(langId);
}

void TermDictManager::Destroy()
{
	if (s_instance != NULL) {
		s_instance->m_entries.clear();
		paf::job::JobQueue *q =
			paf::ui::filelist::Manager::GetJobQueue(paf::ui::filelist::Manager::QUEUE_TYPE_NORMAL);
		q->CancelAllItems();
		delete s_instance;
		s_instance = NULL;
	}
}

void TermDictManager::enqueueJob(paf::job::JobItem *item)
{
	paf::common::SharedPtr<paf::job::JobItem> sp(item);
	paf::job::JobQueue *q =
		paf::ui::filelist::Manager::GetJobQueue(paf::ui::filelist::Manager::QUEUE_TYPE_NORMAL);
	q->Enqueue(sp);
}

void TermDictManager::loadWords(TermDictListener *listener)
{
	s_instance->m_entries.clear();
	enqueueJob(new DictionaryLoadJob(m_langId, listener));
}

void TermDictManager::addWord(const TermEntry &entry, TermDictListener *listener)
{
	m_lastEntry = entry;
	enqueueJob(new DictionaryAddJob(m_langId, entry, listener));
}

void TermDictManager::deleteSelectedWords(TermDictListener *listener)
{
	m_lastEntry = TermEntry();
	enqueueJob(new DictionaryDelJob(m_langId, listener));
}

void TermDictManager::modifyWord(unsigned int index, const TermEntry &newEntry,
				 TermDictListener *listener)
{
	m_lastEntry = newEntry;
	enqueueJob(new DictionaryModJob(m_langId, m_entries.at(index), newEntry, listener));
}

TermEntry &TermDictManager::getEntry(unsigned int index)
{
	return m_entries.at(index);
}

void TermDictManager::clearAllSelected()
{
	for (paf::vector<TermEntry>::iterator it = m_entries.begin(); it != m_entries.end(); ++it)
		it->selected = false;
}

void TermDictManager::selectAll()
{
	for (paf::vector<TermEntry>::iterator it = m_entries.begin(); it != m_entries.end(); ++it)
		it->selected = true;
}

int TermDictManager::getSelectedCount()
{
	int count = 0;
	for (paf::vector<TermEntry>::iterator it = m_entries.begin(); it != m_entries.end(); ++it) {
		if (it->selected)
			++count;
	}
	return count;
}

int TermDictManager::findEntry(const TermEntry &entry)
{
	int idx = 0;
	for (paf::vector<TermEntry>::iterator it = m_entries.begin(); it != m_entries.end(); ++it, ++idx) {
		if (sce_paf_wcscmp(it->yomi.c_str(), entry.yomi.c_str()) == 0 &&
		    sce_paf_wcscmp(it->tango.c_str(), entry.tango.c_str()) == 0) {
			return idx;
		}
	}
	return -1;
}

int TermDictManager::findLastEntry()
{
	return findEntry(m_lastEntry);
}

void TermDictManager::insertSorted(const TermEntry &entry)
{
	if (m_langId == TERM_DIC_LANG_JP) {
		for (paf::vector<TermEntry>::iterator it = m_entries.begin(); it != m_entries.end(); ++it) {
			if (entry.yomi.c_str()[0] < it->yomi.c_str()[0] ||
			    sce_paf_wcscmp(entry.yomi.c_str(), it->yomi.c_str()) < 0) {
				m_entries.insert(it, entry);
				return;
			}
		}
		m_entries.push_back(entry);
	} else {
		for (paf::vector<TermEntry>::iterator it = m_entries.begin(); it != m_entries.end(); ++it) {
			if (entry.tango.c_str()[0] < it->tango.c_str()[0] ||
			    sce_paf_wcscmp(entry.tango.c_str(), it->tango.c_str()) < 0) {
				m_entries.insert(it, entry);
				return;
			}
		}
		m_entries.push_back(entry);
	}
}
