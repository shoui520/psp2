#ifndef IME_PLUGIN_FRAMEWORK_IME_SYMBOLS_H
#define IME_PLUGIN_FRAMEWORK_IME_SYMBOLS_H

#include <stdint.h>
#include <job/job.h>
#include <thread/thread.h>

struct ImeSymbolEntry {
	uint16_t ch[2];
	uint8_t flags;
	uint8_t used;
	uint8_t reserved[2];
};

class ImeSymbols {
public:
	ImeSymbols();
	~ImeSymbols();

	void StartLoad();
	int Save();
	void Flush();
	void Destroy();
	int LoadFromResource();
	int LoadFromFile();
	int TouchSymbol(const uint16_t *ch);
	int BuildCandidateList(uint8_t mask);
	void NotifyIfLoaded();

private:
	friend class ImeSymbolsLoadJobItem;
	paf::thread::Mutex m_mutex;
	ImeSymbolEntry *m_entries;
	uint16_t m_count;
	bool m_dirty;
	bool m_loaded;
};

class ImeSymbolsLoadJobItem : public paf::job::JobItem {
public:
	ImeSymbolsLoadJobItem(ImeSymbols *symbols);
	virtual ~ImeSymbolsLoadJobItem();
	virtual int Run();
	virtual void Finish(int result);

private:
	ImeSymbols *m_symbols;
};

#endif
