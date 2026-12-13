#ifndef IME_PLUGIN_FRAMEWORK_IME_CANDIDATE_LIST_H
#define IME_PLUGIN_FRAMEWORK_IME_CANDIDATE_LIST_H

#include <stddef.h>
#include <stdint.h>
#include <std/new>
#include <memory/heap_allocator.h>
#include <thread/thread.h>

extern "C" {
void *ScePafStdc_3CF19248(size_t size, paf::memory::HeapAllocator *heap);
}

class ImeUnit;

class ImeString {
public:
	ImeString();
	ImeString(uint16_t capacity);
	ImeString(const uint16_t *src, uint16_t len);
	ImeString(const ImeString &other);
	~ImeString();

	void Clear();
	void Reserve(uint16_t capacity);
	int Assign(const uint16_t *src);
	int Append(const uint16_t *src);
	int CopyTo(uint16_t *dst, int maxChars) const;
	inline uint16_t *Data()
	{
		if (m_capacity > 2)
			return m_ptr;
		return &m_inline0;
	}
	inline const uint16_t *Data() const
	{
		if (m_capacity > 2)
			return m_ptr;
		return &m_inline0;
	}
	uint32_t Length() const;
	uint16_t CharAt(uint32_t index) const;
	int InsertChar(int pos, uint16_t ch);
	uint32_t EraseRange(uint32_t pos, uint32_t count);
	uint16_t *Truncate();
	void ZeroBuffer();
	void SwapEndian();
	bool IsEmpty() const;
	bool Equals(const uint16_t *other) const;

	uint16_t m_capacity;
	uint16_t m_inline0;
	union {
		uint16_t m_inlineTail[2];
		uint16_t *m_ptr;
	};
};

struct ImeCandidateEntry {
	ImeString text;
	uint32_t extra;
};

struct ImeCandidateArrayBlock {
	uint32_t elemSize;
	uint32_t count;
	uint8_t items[1];
};

static inline ImeCandidateEntry *ImeAllocCandidateArray(uint32_t count,
							paf::memory::HeapAllocator *heap)
{
	size_t bytes = sizeof(ImeCandidateEntry) * count + 8u;
	ImeCandidateArrayBlock *blk =
		static_cast<ImeCandidateArrayBlock *>(ScePafStdc_3CF19248(bytes, heap));
	if (blk == NULL)
		return NULL;
	blk->elemSize = sizeof(ImeCandidateEntry);
	blk->count = count;
	ImeCandidateEntry *arr = reinterpret_cast<ImeCandidateEntry *>(blk->items);
	for (uint32_t i = 0; i < count; ++i)
		new (&arr[i]) ImeCandidateEntry();
	return arr;
}

class ImeCandidateList {
public:
	ImeCandidateList(int mode, uint16_t maxCount);
	~ImeCandidateList();

	void Reset();
	void Begin();
	void End();
	void Finish();
	int AddItem(const ImeCandidateEntry &entry);
	bool FlushToView();
	void ResetSentCount();

	ImeUnit *m_ownerUnit;
	paf::thread::Mutex m_mutex;
	uint16_t m_count;
	uint16_t m_sentCount;
	uint16_t m_maxCount;
	bool m_open;
	ImeCandidateEntry *m_entries;
	uint32_t m_mode;
};

#endif
