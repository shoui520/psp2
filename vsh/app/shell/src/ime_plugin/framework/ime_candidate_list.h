#ifndef IME_PLUGIN_FRAMEWORK_IME_CANDIDATE_LIST_H
#define IME_PLUGIN_FRAMEWORK_IME_CANDIDATE_LIST_H

#include <stddef.h>
#include <stdint.h>
#include <std/new>
#include <allocator/heap_allocator.h>
#include <thread/thread.h>

extern "C" {
void *_ZnajPN3paf6memory13HeapAllocatorE(size_t size, paf::memory::HeapAllocator *heap);
}

class ImeUnit;

class ImeString {
public:
	ImeString();
	ImeString(int capacity);
	ImeString(const uint16_t *src, uint16_t len);
	ImeString(const ImeString &other);
	~ImeString();

	void Clear();
	void Reserve(uint16_t capacity);
	void Assign(const uint16_t *src);
	void Append(const uint16_t *src);
	void CopyTo(uint16_t *dst, int maxChars) const;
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
	void InsertChar(int pos, uint16_t ch);
	void EraseRange(uint32_t pos, uint32_t count);
	void Truncate();
	void ZeroBuffer();
	void SwapEndian();
	bool IsEmpty() const;
	bool Equals(const uint16_t *other) const;

	union {
		struct {
			uint16_t m_capacity;
			uint16_t m_inline0;
			union {
				uint16_t m_inlineTail[2];
				uint16_t *m_ptr;
			};
		};
		uint32_t m_raw[2];
	};
};

struct ImeCandidateEntry {
	ImeCandidateEntry() : text(90), extra(0) {}
	ImeCandidateEntry(uint16_t capacity, uint32_t ex = 0) : text(capacity), extra(ex) {}

	static inline void *operator new[](size_t size, paf::memory::HeapAllocator *heap)
	{
		return _ZnajPN3paf6memory13HeapAllocatorE(size, heap);
	}

	ImeString text;
	uint32_t extra;
};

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
