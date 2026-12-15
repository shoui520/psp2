#include "ime_symbols.h"
#include "ime_unit.h"
#include "ime_framework.h"
#include "ime_resource.h"
#include "ime_candidate_list.h"
#include "ime_candidate_widget.h"
#include <file/localfile.h>

int ImeEnsureUserDicDir();

static const char s_userDicDir[] = "ur0:ime/user_dic/";
static const char s_symbolsFile[] = "symbols.dat";

ImeSymbols::ImeSymbols()
	: m_mutex("SceImeSymbols", 0), m_entries(NULL), m_count(0), m_dirty(false), m_loaded(false)
{
}

ImeSymbols::~ImeSymbols()
{
	m_mutex.Lock();
	m_mutex.Unlock();
}

ImeSymbolsLoadJobItem::ImeSymbolsLoadJobItem(ImeSymbols *symbols)
	: paf::job::JobItem("SceImeSymbolsLoadJobItem", NULL), m_symbols(symbols)
{
}

ImeSymbolsLoadJobItem::~ImeSymbolsLoadJobItem()
{
}

int ImeSymbolsLoadJobItem::Run()
{
	if (IsCanceled())
		return 0;
	ImeSymbols *sym = m_symbols;
	sym->m_mutex.Lock();
	if (sym->LoadFromFile() < 0)
		sym->LoadFromResource();
	sym->m_loaded = true;
	sym->m_mutex.Unlock();
	return 1;
}

void ImeSymbolsLoadJobItem::Finish(int result)
{
	(void)result;
}

void ImeSymbols::StartLoad()
{
	ImeCandidateView *view = ImeGetCandidateView();
	paf::common::SharedPtr<paf::job::JobItem> job(new (ImeGetHeap()) ImeSymbolsLoadJobItem(this));
	view->GetSetupJobQueue()->Enqueue(job);
}

int ImeSymbols::Save()
{
	char path[128];
	int32_t err = 0;

	ImeEnsureUserDicDir();
	sce_paf_strncpy(path, s_userDicDir, sizeof(path));
	sce_paf_strncat(path, s_symbolsFile, sizeof(path));

	paf::common::SharedPtr<paf::File> file = paf::LocalFile::Open(path, 0x10602, 0x186, &err);
	if (err < 0)
		return err;

	uint32_t magic = 0x21454353u;
	int written = file->Write(&magic, sizeof(magic));
	int dataBytes = m_count * (int)sizeof(ImeSymbolEntry);
	written += file->Write(m_entries, dataBytes);
	file->Close();

	if (written != dataBytes + 4) {
		paf::LocalFile::RemoveFile(path);
		return -2146433152;
	}
	return dataBytes;
}

void ImeSymbols::Flush()
{
	if (m_loaded && m_entries != NULL && m_dirty) {
		if (Save() >= 0)
			m_dirty = false;
	}
}

void ImeSymbols::Destroy()
{
	m_mutex.Lock();
	if (m_loaded) {
		if (m_entries == NULL) {
			m_mutex.Unlock();
			return;
		}
		if (m_dirty && Save() >= 0)
			m_dirty = false;
	}
	if (m_entries != NULL) {
		delete[] m_entries;
		m_entries = NULL;
	}
	m_mutex.Unlock();
}

int ImeSymbols::LoadFromResource()
{
	paf::common::SharedPtr<paf::MemFile> file =
		ImeResource::GetInstance()->GetFile(0xA00ABF72u);
	if (file.get() == NULL)
		return -2146433152;

	uint32_t size = (uint32_t)file->GetFileSize();
	if (m_entries != NULL) {
		delete[] m_entries;
		m_entries = NULL;
	}

	ImeSymbolEntry *buf = ImeAllocPodArray<ImeSymbolEntry>(size >> 3, ImeGetHeap());
	if (buf == NULL) {
		file->Close();
		return -2146433118;
	}

	file->Read(buf, size);
	file->Close();
	m_entries = buf;
	m_count = (uint16_t)(size >> 3);
	m_dirty = true;
	return 0;
}

int ImeSymbols::LoadFromFile()
{
	char path[128];
	int32_t err;

	sce_paf_strncpy(path, s_userDicDir, sizeof(path));
	sce_paf_strncat(path, s_symbolsFile, sizeof(path));

	paf::common::SharedPtr<paf::File> file = paf::LocalFile::Open(path, 1, 0, &err);
	if (err < 0)
		return err;

	uint32_t fileSize = (uint32_t)file->GetFileSize();
	uint32_t magic;
	if (file->Read(&magic, sizeof(magic)) != (int)sizeof(magic)) {
		file->Close();
		return -2146433152;
	}
	if (magic != 0x21454353u) {
		file->Close();
		return -2146433152;
	}

	uint32_t dataBytes = (fileSize - 4) & ~7u;
	uint32_t count = (fileSize - 4) >> 3;
	ImeSymbolEntry *buf = static_cast<ImeSymbolEntry *>(
		_ZnajPN3paf6memory13HeapAllocatorE(dataBytes, ImeGetHeap()));
	if (buf == NULL) {
		file->Close();
		return -2146433118;
	}

	int readBytes = file->Read(buf, dataBytes);
	file->Close();
	if ((uint32_t)readBytes != dataBytes) {
		delete[] buf;
		return -2146433152;
	}

	if (m_entries != NULL)
		delete[] m_entries;
	m_entries = buf;
	m_count = (uint16_t)count;
	return (int)count;
}

int ImeSymbols::TouchSymbol(const uint16_t *ch)
{
	if (!m_loaded || m_entries == NULL || ch == NULL || ch[0] == 0)
		return 0;

	int foundIdx = 0;
	for (ImeSymbolEntry *p = m_entries; foundIdx < m_count; ++foundIdx, ++p) {
		if (p->ch[0] == ch[0] && p->ch[1] == ch[1]) {
			p->used = 1;
			if (foundIdx > 0) {
				ImeSymbolEntry entry = m_entries[foundIdx];
				sce_paf_memmove(&m_entries[1], &m_entries[0],
						(size_t)foundIdx * sizeof(ImeSymbolEntry));
				m_entries[0] = entry;
			}
			m_dirty = true;
			return 1;
		}
	}
	return 0;
}

int ImeSymbols::BuildCandidateList(uint8_t mask)
{
	if (m_entries == NULL || !m_loaded)
		return 0;

	ImeCandidateList *list = ImeGetFramework()->SetActiveCandidateList(0);
	list->Reset();
	ImeGetCandidateView()->SetSourceList(list);
	list->Begin();

	bool anyAdded = false;
	for (int i = 0; i < m_count; ++i) {
		if (!m_entries[i].used)
			break;
		if ((m_entries[i].flags & mask) != 0) {
			ImeCandidateEntry entry(2);
			uint16_t buf[4];
			sce_paf_memset(buf, 0, sizeof(buf));
			buf[0] = m_entries[i].ch[0];
			buf[1] = m_entries[i].ch[1];
			entry.text.Assign(buf);
			if (list->AddItem(entry) == -2146433116)
				break;
			anyAdded = true;
		}
	}
	list->End();
	if (!anyAdded)
		ImeGetCandidateView()->ClearEntries();
	return 0;
}

void ImeSymbols::CloseList()
{
	if (m_entries != NULL)
		ImeGetCandidateView()->CloseSymbolList();
}
