/*
 * BECore's hash map: keys to values in spin-locked arrays of entries. The player's registries
 * (the object manager, the component creators, the stream kinds) keep their objects in one.
 *
 * The class, member and function names are ours: Sony's binary carries none.
 */
#ifndef BE_HASH_MAP_H
#define BE_HASH_MAP_H

#include <stdint.h>
#include <scetypes.h>
#include "be_property.h"

/* One key and its value in a BeHashMap bucket. */
template <typename K, typename V>
class BeHashMapEntry : public BeNamedObject {
public:
	BeHashMapEntry()
	{
		m_key = 0;
		m_value = 0;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	K m_key;
	V m_value;
};

/*
 * A hash map of keys to values: the hash function picks one of m_bucketCount spin-locked arrays
 * of entries, and the map takes its own spin lock around each access. A template in Sony's
 * binary like BeArray.
 */
template <typename K, typename V>
class BeHashMap : public BeNamedObject {
public:
	typedef BeHashMapEntry<K, V> Entry;
	typedef uint32_t (*HashFunc)(const K &key);
	typedef void (*DeleteFunc)(V value);

	BeHashMap()
	{
		m_hash = 0;
		m_deleteFunc = 0;
		m_buckets = 0;
		m_bucketCount = 0;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
		beOsAtomicExchange32(&m_lock, 0);
	}

	virtual ~BeHashMap()
	{
		Term(m_deleteFunc != 0);
	}

	/* The buckets' delete function: entries belong to their bucket. */
	static void DeleteEntry(Entry *entry)
	{
		delete entry;
	}

	void Lock()
	{
		while (beOsAtomicCompareAndSwap32(&m_lock, 0, 1) == 1)
			beOsSleepUs(10);
	}

	void Unlock()
	{
		beOsAtomicCompareAndSwap32(&m_lock, 1, 0);
	}

	/* Sets up bucketCount buckets; deleteFunc frees the values Term drops. */
	bool Init(uint32_t bucketCount, HashFunc hash, DeleteFunc deleteFunc)
	{
		uint32_t bucket;

		if (hash == 0 || m_buckets != 0)
			return false;
		m_buckets = new BeArray<Entry *>[bucketCount];
		if (m_buckets == 0)
			return false;
		Lock();
		for (bucket = 0; bucket < bucketCount; bucket++) {
			if (!m_buckets[bucket].Init(BE_ARRAY_DEFAULT_GROWTH, DeleteEntry)) {
				if (m_buckets != 0) {
					delete[] m_buckets;
					m_buckets = 0;
				}
				Unlock();
				return false;
			}
		}
		m_deleteFunc = deleteFunc;
		m_bucketCount = bucketCount;
		m_hash = hash;
		Unlock();
		return true;
	}

	/* Drops every entry, passing the values to the delete function when deleteValues is set. */
	void Term(bool deleteValues)
	{
		uint32_t bucket;

		if (m_buckets == 0)
			return;
		Lock();
		for (bucket = 0; bucket < m_bucketCount; bucket++) {
			if (!deleteValues || m_deleteFunc == 0) {
				m_buckets[bucket].Empty();
			} else {
				while (m_buckets[bucket].Count() > 0) {
					Entry *entry = m_buckets[bucket].RemoveLast();

					if (entry != 0) {
						m_deleteFunc(entry->m_value);
						delete entry;
					}
				}
			}
		}
		Unlock();
		Lock();
		if (m_buckets != 0) {
			delete[] m_buckets;
			m_buckets = 0;
		}
		m_deleteFunc = 0;
		m_bucketCount = 0;
		m_hash = 0;
		Unlock();
	}

	/* Drops every entry but keeps the buckets, as Term does before it frees them. */
	void RemoveAll(bool deleteValues)
	{
		uint32_t bucket;

		if (m_buckets == 0)
			return;
		Lock();
		for (bucket = 0; bucket < m_bucketCount; bucket++) {
			if (!deleteValues || m_deleteFunc == 0) {
				m_buckets[bucket].Empty();
			} else {
				while (m_buckets[bucket].Count() > 0) {
					Entry *entry = m_buckets[bucket].RemoveLast();

					if (entry != 0) {
						m_deleteFunc(entry->m_value);
						delete entry;
					}
				}
			}
		}
		Unlock();
	}

	/* Stores value under key; false when key is taken or the entry cannot be added. */
	bool Put(K key, V value)
	{
		bool result = false;
		uint32_t bucket;
		int count;
		int index;
		Entry *entry;

		if (m_buckets == 0 || m_hash == 0)
			return result;
		Lock();
		bucket = m_hash(key);
		if (bucket >= m_bucketCount) {
			Unlock();
			return result;
		}
		count = m_buckets[bucket].Count();
		for (index = 0; index < count; index++) {
			entry = m_buckets[bucket].Get(index);
			if (entry != 0 && entry->m_key == key) {
				Unlock();
				return result;
			}
		}
		entry = new Entry;
		if (entry != 0) {
			entry->m_key = key;
			entry->m_value = value;
			result = m_buckets[bucket].Add(entry);
		}
		Unlock();
		return result;
	}

	/* Drops the entry for key, passing its value to the delete function when deleteValue is set. */
	bool Remove(K key, bool deleteValue)
	{
		bool removed = false;
		uint32_t bucket;
		int count;
		int index;

		if (m_buckets == 0 || m_hash == 0)
			return removed;
		Lock();
		bucket = m_hash(key);
		if (bucket >= m_bucketCount) {
			Unlock();
			return removed;
		}
		count = m_buckets[bucket].Count();
		for (index = 0; index < count; index++) {
			Entry *entry = m_buckets[bucket].Get(index);

			if (entry != 0 && entry->m_key == key) {
				V value = entry->m_value;

				m_buckets[bucket].Remove(entry, true);
				if (deleteValue && m_deleteFunc != 0)
					m_deleteFunc(value);
				removed = true;
				break;
			}
		}
		Unlock();
		return removed;
	}

	/* The value stored under key, or 0. */
	V Get(const K &key)
	{
		V value = 0;
		uint32_t bucket;
		int count;
		int index;

		if (m_buckets == 0 || m_hash == 0)
			return value;
		Lock();
		bucket = m_hash(key);
		if (bucket >= m_bucketCount) {
			Unlock();
			return value;
		}
		count = m_buckets[bucket].Count();
		for (index = 0; index < count; index++) {
			Entry *entry = m_buckets[bucket].Get(index);

			if (entry != 0 && entry->m_key == key) {
				value = entry->m_value;
				break;
			}
		}
		Unlock();
		return value;
	}

	/* Whether no bucket holds an entry. */
	bool IsEmpty()
	{
		bool empty = true;
		uint32_t bucket;

		if (m_buckets == 0)
			return empty;
		Lock();
		for (bucket = 0; bucket < m_bucketCount; bucket++) {
			if (m_buckets[bucket].Count() > 0) {
				empty = false;
				break;
			}
		}
		Unlock();
		return empty;
	}

	HashFunc m_hash;
	DeleteFunc m_deleteFunc;
	uint32_t m_bucketCount;
	BeArray<Entry *> *m_buckets;
	volatile uint32_t m_lock;
};

#endif
