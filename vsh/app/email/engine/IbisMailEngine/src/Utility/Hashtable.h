#pragma once

#include "Mutex.h"
#include "Object.h"
#include "StringBase.h"
#include "../IbisMailEngine/PRXMain.h"
#include <stddef.h>

template <typename T>
class IbisPointerVector : public IbisObject {
public:
	explicit IbisPointerVector(bool ownElements = false, bool threadSafe = false)
		: m_items(NULL)
		, m_count(0)
		, m_capacity(16)
		, m_mutex(NULL)
	{
		m_ownElements = ownElements;
		if (threadSafe)
			m_mutex = new IbisMutex("SceEmailEngineVector");
	}

	virtual ~IbisPointerVector()
	{
		{
			IbisScopedLock lock(m_mutex);
			if (m_items) {
				for (int i = 0; i < m_count; ++i) {
					if (m_items[i]) {
						delete m_items[i];
						m_items[i] = NULL;
					}
				}
				if (m_items) {
					emailFree(m_items);
					m_items = NULL;
				}
			}
			m_count = 0;
		}
		if (m_mutex) {
			delete m_mutex;
			m_mutex = NULL;
		}
	}

	int GetCount() const
	{
		IbisScopedLock lock(m_mutex);
		return m_count;
	}

	T *GetAt(int index) const
	{
		IbisScopedLock lock(m_mutex);
		if (!m_items)
			return NULL;
		if (index < 0 || index >= m_count)
			return NULL;
		return m_items[index];
	}

	void SetAt(int index, T *item)
	{
		IbisScopedLock lock(m_mutex);
		if (!m_items || index < 0 || index >= m_count)
			return;
		m_items[index] = item;
	}

	void EnsureCapacity(int required)
	{
		IbisScopedLock lock(m_mutex);
		if (required <= m_capacity && m_items)
			return;
		int newCap = m_capacity;
		while (newCap < required)
			newCap *= 2;
		T **newItems = (T **)emailRealloc(m_items, (SceSize)(newCap * sizeof(T *)));
		if (!newItems)
			return;
		m_items = newItems;
		m_capacity = newCap;
	}

	void SetSize(int newSize)
	{
		IbisScopedLock lock(m_mutex);
		if (newSize > m_count) {
			EnsureCapacity(newSize);
			email_memset(m_items + m_count, 0, (SceSize)((newSize - m_count) * sizeof(T *)));
		} else if (newSize < m_count) {
			for (int i = m_count - 1; i >= newSize; --i) {
				if (m_items[i])
					delete m_items[i];
			}
		}
		m_count = newSize;
	}

	void ClearNulls(int count)
	{
		IbisScopedLock lock(m_mutex);
		if (!m_items)
			return;
		if (count > m_count)
			count = m_count;
		if (count <= 0)
			return;
		email_memset(m_items, 0, (SceSize)(count * sizeof(T *)));
	}

	void InsertAt(int index, T *item)
	{
		IbisScopedLock lock(m_mutex);
		if (index < 0 || index > m_count)
			return;
		EnsureCapacity(m_count + 1);
		if (!m_items)
			return;
		if (index < m_count) {
			for (int i = m_count - 1; i >= index; --i)
				m_items[i + 1] = m_items[i];
		}
		m_items[index] = item;
		++m_count;
	}

	void Add(T *item)
	{
		InsertAt(m_count, item);
	}

	void RemoveRange(int start, int end)
	{
		IbisScopedLock lock(m_mutex);
		if (!m_items)
			return;
		if (start < 0 || end > m_count)
			return;
		int tail = m_count - end;
		if (tail > 0) {
			for (int i = 0; i < tail; ++i)
				m_items[start + i] = m_items[end + i];
		}
		m_count -= (end - start);
	}

	void DeleteRange(int start, int end)
	{
		IbisScopedLock lock(m_mutex);
		if (!m_items)
			return;
		if (start < 0 || end > m_count)
			return;
		for (int i = start; i < end; ++i) {
			if (m_items[i])
				delete m_items[i];
		}
		int tail = m_count - end;
		if (tail > 0) {
			for (int i = 0; i < tail; ++i)
				m_items[start + i] = m_items[end + i];
		}
		m_count -= (end - start);
	}

	void RemoveAt(int index, bool deleteElement)
	{
		IbisScopedLock lock(m_mutex);
		if (!m_items)
			return;
		int end = index + 1;
		if (index < 0 || end > m_count)
			return;
		if (deleteElement) {
			for (int i = index; i < end; ++i) {
				if (m_items[i])
					delete m_items[i];
			}
		}
		int tail = m_count - end;
		if (tail > 0) {
			for (int i = 0; i < tail; ++i)
				m_items[index + i] = m_items[end + i];
		}
		m_count -= (end - index);
	}

	void DeleteAll()
	{
		IbisScopedLock lock(m_mutex);
		if (m_items) {
			for (int i = 0; i < m_count; ++i) {
				if (m_items[i]) {
					delete m_items[i];
					m_items[i] = NULL;
				}
			}
			if (m_items) {
				emailFree(m_items);
				m_items = NULL;
			}
		}
		m_count = 0;
	}

	void Clear()
	{
		IbisScopedLock lock(m_mutex);
		if (m_items) {
			for (int i = 0; i < m_count; ++i) {
				if (m_items[i]) {
					delete m_items[i];
					m_items[i] = NULL;
				}
			}
		}
		m_count = 0;
	}

private:
	T **m_items;
	int m_count;
	int m_capacity;
	bool m_ownElements;
	IbisMutex *m_mutex;
};

template <typename K, typename V>
class IbisHashtable : public IbisObject {
public:
	struct Entry {
		Entry(K *entryKey, V *entryValue) : key(entryKey), value(entryValue) {}

		K *key;
		V *value;
	};

	typedef IbisPointerVector<Entry> Bucket;
	typedef IbisPointerVector<Bucket> BucketList;

	IbisHashtable();

	virtual ~IbisHashtable()
	{
		{
			IbisScopedLock lock(m_mutex);
			for (int i = 0; i < m_buckets->GetCount(); ++i) {
				Bucket *bucket = m_buckets->GetAt(i);
				if (bucket) {
					for (int j = 0; j < bucket->GetCount(); ++j) {
						Entry *entry = bucket->GetAt(j);
						if (entry->key)
							delete entry->key;
						if (entry->value)
							delete entry->value;
					}
				}
			}
			int size = m_buckets->GetCount();
			m_buckets->DeleteAll();
			m_buckets->SetSize(size);
		}
		if (m_buckets)
			delete m_buckets;
		if (m_mutex)
			delete m_mutex;
	}

	void Put(K *key, V *value)
	{
		static const int kPrimes[25] = {
			13, 29, 53, 97, 193, 389, 769, 1543, 3079, 6151,
			12289, 24593, 49157, 98317, 196613, 393241, 786433,
			1572869, 3145739, 6291469, 12582917, 25165843,
			50331653, 100663319, 201326611
		};
		IbisScopedLock lock(m_mutex);
		Bucket *bucket = FindOrUpdateBucket(key, value, m_buckets);
		if (bucket) {
			bucket->Add(new Entry(key, value));
		}
		++m_count;
		if (m_count > m_buckets->GetCount()) {
			++m_primeIndex;
			BucketList *newBuckets = new BucketList(kPrimes[m_primeIndex] != 0, false);
			newBuckets->SetSize(kPrimes[m_primeIndex]);
			newBuckets->ClearNulls(kPrimes[m_primeIndex]);
			for (int i = 0; i < m_buckets->GetCount(); ++i) {
				Bucket *oldBucket = m_buckets->GetAt(i);
				if (!oldBucket)
					continue;
				for (int j = 0; j < oldBucket->GetCount(); ++j) {
					Entry *entry = oldBucket->GetAt(j);
					Bucket *dstBucket = FindOrUpdateBucket(entry->key, entry->value, newBuckets);
					if (dstBucket) {
						dstBucket->Add(entry);
						oldBucket->SetAt(j, NULL);
					} else {
						entry->key = NULL;
						entry->value = NULL;
					}
				}
			}
			if (m_buckets)
				delete m_buckets;
			m_buckets = newBuckets;
		}
	}

	void Put(const char *key, V *value)
	{
		Put(new StringBase(key, -1), value);
	}

	__attribute__((always_inline)) inline V *Get(const K *key) const
	{
		static const int kPrimes[25] = {
			13, 29, 53, 97, 193, 389, 769, 1543, 3079, 6151,
			12289, 24593, 49157, 98317, 196613, 393241, 786433,
			1572869, 3145739, 6291469, 12582917, 25165843,
			50331653, 100663319, 201326611
		};
		IbisScopedLock lock(m_mutex);
		unsigned int idx = key->GetHashCode() % (unsigned int)kPrimes[m_primeIndex];
		Bucket *bucket = m_buckets->GetAt((int)idx);
		if (!bucket)
			return NULL;
		for (int i = 0; i < bucket->GetCount(); ++i) {
			Entry *entry = bucket->GetAt(i);
			if (*entry->key == *key)
				return entry->value;
		}
		return NULL;
	}

	V *Get(K *key)
	{
		IbisScopedLock lock(m_mutex);
		Entry *entry = FindEntry(key);
		if (entry)
			return entry->value;
		return NULL;
	}

	V *Get(const char *key) const
	{
		StringBase *keyString = new StringBase(key, -1);
		V *value;
		{
			IbisScopedLock lock(m_mutex);
			value = Get(keyString);
		}
		delete keyString;
		return value;
	}

	int GetCount() const
	{
		IbisScopedLock lock(m_mutex);
		return m_count;
	}

	__attribute__((always_inline)) inline Entry *FindFirstEntry()
	{
		int bucketIdx = 0;
		int entryIdx = 0;
		{
			IbisScopedLock lock(m_mutex);
			while (bucketIdx < m_buckets->GetCount()) {
				Bucket *bucket = m_buckets->GetAt(bucketIdx);
				if (bucket) {
					while (entryIdx < bucket->GetCount()) {
						if (bucket->GetAt(entryIdx))
							break;
						++entryIdx;
					}
					if (entryIdx < bucket->GetCount())
						break;
					entryIdx = 0;
				}
				++bucketIdx;
			}
		}
		IbisScopedLock lock(m_mutex);
		Bucket *bucket = m_buckets->GetAt(bucketIdx);
		Entry *entry = bucket->GetAt(entryIdx);
		bool first = true;
		while (bucketIdx < m_buckets->GetCount()) {
			Bucket *cur = m_buckets->GetAt(bucketIdx);
			if (cur) {
				while (entryIdx < cur->GetCount()) {
					if (!first && cur->GetAt(entryIdx))
						return entry;
					first = false;
					++entryIdx;
				}
				entryIdx = 0;
			}
			++bucketIdx;
		}
		return entry;
	}

	class IteratorBase {
	public:
		virtual ~IteratorBase() {}
		virtual bool HasNext() = 0;
		virtual Entry *Next() = 0;
	};

	class Iterator : public IteratorBase {
	public:
		explicit Iterator(IbisHashtable<K, V> *table)
			: m_table(table)
			, m_bucketIndex(0)
			, m_entryIndex(0)
		{
			IbisScopedLock lock(m_table->m_mutex);
			AdvanceToValid();
		}

		virtual ~Iterator() {}

		virtual bool HasNext()
		{
			IbisHashtable<K, V> *table = m_table;
			IbisScopedLock lock(table->m_mutex);
			return m_bucketIndex < table->m_buckets->GetCount();
		}

		virtual Entry *Next()
		{
			IbisHashtable<K, V> *table = m_table;
			IbisScopedLock lock(table->m_mutex);
			Bucket *bucket = table->m_buckets->GetAt(m_bucketIndex);
			Entry *entry = bucket->GetAt(m_entryIndex);
			++m_entryIndex;
			AdvanceToValid();
			return entry;
		}

	private:
		void AdvanceToValid()
		{
			IbisHashtable<K, V> *table = m_table;
			while (m_bucketIndex < table->m_buckets->GetCount()) {
				Bucket *bucket = table->m_buckets->GetAt(m_bucketIndex);
				if (bucket) {
					while (m_entryIndex < bucket->GetCount()) {
						if (bucket->GetAt(m_entryIndex))
							return;
						++m_entryIndex;
					}
					m_entryIndex = 0;
				}
				++m_bucketIndex;
			}
		}

		IbisHashtable<K, V> *m_table;
		int m_bucketIndex;
		int m_entryIndex;
	};

private:
	Entry *FindEntry(const K *key) const
	{
		static const int kPrimes[25] = {
			13, 29, 53, 97, 193, 389, 769, 1543, 3079, 6151,
			12289, 24593, 49157, 98317, 196613, 393241, 786433,
			1572869, 3145739, 6291469, 12582917, 25165843,
			50331653, 100663319, 201326611
		};
		IbisScopedLock lock(m_mutex);
		unsigned int idx = key->GetHashCode() % (unsigned int)kPrimes[m_primeIndex];
		Bucket *bucket = m_buckets->GetAt((int)idx);
		if (!bucket)
			return NULL;
		for (int i = 0; i < bucket->GetCount(); ++i) {
			Entry *entry = bucket->GetAt(i);
			if (*entry->key == *key)
				return entry;
		}
		return NULL;
	}

	Bucket *FindOrUpdateBucket(K *key, V *value, BucketList *buckets)
	{
		static const int kPrimes[25] = {
			13, 29, 53, 97, 193, 389, 769, 1543, 3079, 6151,
			12289, 24593, 49157, 98317, 196613, 393241, 786433,
			1572869, 3145739, 6291469, 12582917, 25165843,
			50331653, 100663319, 201326611
		};
		unsigned int idx = key->GetHashCode() % (unsigned int)kPrimes[m_primeIndex];
		Bucket *bucket = buckets->GetAt((int)idx);
		if (!bucket) {
			bucket = new Bucket(false, false);
			buckets->SetAt((int)idx, bucket);
		}
		for (int i = 0; i < bucket->GetCount(); ++i) {
			Entry *entry = bucket->GetAt(i);
			if (*entry->key == *key) {
				K *oldKey = entry->key;
				V *oldVal = entry->value;
				entry->key = key;
				entry->value = value;
				if (oldKey)
					delete oldKey;
				if (oldVal)
					delete oldVal;
				return NULL;
			}
		}
		return bucket;
	}

	void InitTable()
	{
		static const int kPrimes[25] = {
			13, 29, 53, 97, 193, 389, 769, 1543, 3079, 6151,
			12289, 24593, 49157, 98317, 196613, 393241, 786433,
			1572869, 3145739, 6291469, 12582917, 25165843,
			50331653, 100663319, 201326611
		};
		m_primeIndex = 0;
		m_buckets = new BucketList(kPrimes[m_primeIndex] != 0, false);
		m_buckets->SetSize(kPrimes[m_primeIndex]);
		m_buckets->ClearNulls(kPrimes[m_primeIndex]);
		m_count = 0;
		m_mutex = new IbisMutex("SceEmailEngineHashtable");
	}

	int m_primeIndex;
	int m_count;
	BucketList *m_buckets;
	IbisMutex *m_mutex;
};

template <typename K, typename V>
IbisHashtable<K, V>::IbisHashtable()
{
	InitTable();
}

class IbisInteger;

template <>
inline __attribute__((always_inline)) IbisHashtable<IbisInteger, IbisInteger>::IbisHashtable()
{
	InitTable();
}
