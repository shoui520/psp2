#ifndef _LANGUAGE_SETTINGS_TERM_DICTIONARY_H_
#define _LANGUAGE_SETTINGS_TERM_DICTIONARY_H_

#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <std/string.h>
#include <job/job.h>

struct TermEntry {
	paf::wstring yomi;
	paf::wstring tango;
	bool selected;

	TermEntry()
		: selected(false)
	{
		yomi.assign((const wchar_t *)NULL, 0);
		tango.assign((const wchar_t *)NULL, 0);
	}

	TermEntry(const wchar_t *y, const wchar_t *t, bool sel = false)
		: selected(sel)
	{
		yomi.assign(y, y != NULL ? sce_paf_wcslen(y) : 0);
		tango.assign(t, t != NULL ? sce_paf_wcslen(t) : 0);
	}
};

class TermDictListener {
public:
	virtual ~TermDictListener() {}
	virtual void onLoadComplete(int result) { (void)result; }
	virtual void onAddComplete(int result) { (void)result; }
	virtual void onModifyComplete(int result) { (void)result; }
	virtual void onDeleteComplete(int result) { (void)result; }
};

class TermDictManager {
public:
	static void Create(int langId);
	static void Destroy();
	static TermDictManager *GetInstance() { return s_instance; }

	TermDictManager(int langId);

	void enqueueJob(paf::job::JobItem *item);
	void loadWords(TermDictListener *listener);
	void addWord(const TermEntry &entry, TermDictListener *listener);
	void deleteSelectedWords(TermDictListener *listener);
	void modifyWord(unsigned int index, const TermEntry &newEntry, TermDictListener *listener);

	TermEntry &getEntry(unsigned int index);
	void clearAllSelected();
	void selectAll();
	int getSelectedCount();
	int findEntry(const TermEntry &entry);
	int findLastEntry();
	void insertSorted(const TermEntry &entry);

	int getCount() const { return (int)m_entries.size(); }
	paf::vector<TermEntry> &getEntries() { return m_entries; }
	void clearEntries() { m_entries.clear(); }
	void resetLastEntry() { m_lastEntry = TermEntry(); }

private:
	paf::vector<TermEntry> m_entries;
	int m_reserved;
	int m_langId;
	TermEntry m_lastEntry;

	static TermDictManager *s_instance;
};

#endif /* _LANGUAGE_SETTINGS_TERM_DICTIONARY_H_ */
