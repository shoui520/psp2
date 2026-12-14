/*
 * dbutil's values outside a statement: a Value that owns copies of its name, text and blob
 * (OwnedValue), a column's "database.table.column" name in its parts (ColumnName), and a
 * counted column value whose names are shared strings of a set (ColumnValue). Exported by NID
 * only: the class and member names are ours.
 */
#ifndef DBUTIL_VALUE_H
#define DBUTIL_VALUE_H

#include <stddef.h>
#include <scetypes.h>
#include <sce_atomic.h>
#include <std/string>
#include <std/memory>
#include <common/shared_string.h>
#include <allocator/heap_allocator.h>
#include "statement.h"

/* paf's default heap (ScePafStdc), exported by its C name; libpaf declares it in its own
   src/std/stdlib.h */
extern "C" void *GetGlobalHeapAllocator(void);

namespace dbutil {

/* from the given heap, or paf's without one */
static inline void *Allocate(void *heap, SceSize size)
{
	if (heap != NULL)
		return ((paf::memory::HeapAllocator *)heap)->sce_paf_malloc(size);
	return sce_paf_malloc(size);
}

static inline void Free(void *heap, void *ptr)
{
	if (heap != NULL)
		((paf::memory::HeapAllocator *)heap)->sce_paf_free(ptr);
	else
		sce_paf_free(ptr);
}

/* a container allocator over one paf heap (the default heap unless given one) */
template<class _Ty>
class Allocator {
public:
	Allocator() : m_heap((paf::memory::HeapAllocator *)GetGlobalHeapAllocator())
	{
	}

	Allocator(const Allocator &other) : m_heap(other.m_heap)
	{
	}

	/* over heap, or the default heap without one */
	explicit Allocator(void *heap)
		: m_heap((paf::memory::HeapAllocator *)(heap != NULL ? heap : GetGlobalHeapAllocator()))
	{
	}

#ifdef DBUTIL_ALLOCATOR_DTOR
	~Allocator()
	{
	}
#endif

	_Ty *allocate(size_t count)
	{
		return (_Ty *)m_heap->sce_paf_malloc(count * sizeof(_Ty));
	}

#ifdef PAF_VECTOR_COPY_ALLOCATE_HINT
	_Ty *allocate(size_t count, const void *)
	{
		return (_Ty *)m_heap->sce_paf_malloc(count * sizeof(_Ty));
	}
#endif

	void deallocate(_Ty *ptr, size_t)
	{
		m_heap->sce_paf_free(ptr);
	}

	void construct(_Ty *ptr, const _Ty &val)
	{
		new ((void *)ptr) _Ty(val);
	}

	/* a failed allocation is not reported */
	void report_failure()
	{
	}

	paf::memory::HeapAllocator *m_heap;
};

/* a Value whose name, text and blob are its own copies, on its heap */
class OwnedValue : public Value {
public:
	OwnedValue();
	OwnedValue(const OwnedValue &other);
	OwnedValue(const Value &value, void *heap);
	~OwnedValue();

	void Assign(const Value &value, void *heap);
	OwnedValue &operator=(const OwnedValue &other);

	void *m_heap;		/* NULL for paf's heap */
};

/* a column's name: "column", "table.column" or "database.table.column" */
class ColumnName {
public:
	ColumnName(const paf::string &name);
	ColumnName(const paf::string &database, const paf::string &table,
		   const paf::string &column);

	void Parse(const paf::string &name);
	bool IsEmpty();

	paf::string m_database;
	paf::string m_table;
	paf::string m_column;
};

/* a column's value with its names shared from a set; counts its references */
class ColumnValue {
public:
	typedef paf::intrusive_ptr<paf::common::SharedStringBody> Name;

	ColumnValue();
	ColumnValue(const Value &value, void *heap, paf::common::SharedStringSet *names,
		    const char *database, const char *table);
	~ColumnValue();

	int Release();
#ifdef DBUTIL_IMPORT_ADDREF
	int AddRef();
#else
	/* exported, and inlined by every caller in Sony's build */
	__declspec(dllexport) int AddRef()
	{
		return sceAtomicIncrement32AcqRel(&m_refCount) + 1;
	}
#endif

	bool operator==(const ColumnValue &other);
	bool operator!=(const ColumnValue &other);
	void GetColumnName(ColumnName *name);
	paf::string ToString();

	void *m_heap;		/* the text's and the blob's; NULL for paf's heap */
	Name m_database;
	Name m_table;
	Name m_name;
	bool m_marked : 1;
	int m_type;
	int m_size;
	union {
		SceInt64 integer;
		double real;
		char *text;
		void *blob;
	} m_data;
	int m_refCount;
};

}

#endif
