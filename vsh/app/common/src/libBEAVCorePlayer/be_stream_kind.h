/*
 * BECore's stream-kind table: the stream kinds the player's components know, each with the
 * category it belongs to. The table is one shared object the host's object manager keeps under
 * BE_STREAM_KIND_TABLE_KIND; the stream-kind hooks answer for it so components can check a kind
 * without holding the table.
 *
 * The class, member, function and constant names are ours: Sony's binary carries none.
 */
#ifndef BE_STREAM_KIND_H
#define BE_STREAM_KIND_H

#include <stdint.h>
#include <scetypes.h>
#include "be_property.h"

#define BE_STREAM_KIND_TABLE_KIND	1000999

/* The categories the table files stream kinds under. */
#define BE_STREAM_KIND_CATEGORY_SOURCE		0
#define BE_STREAM_KIND_CATEGORY_DEMUX		10000

/* One key and its value in a BeHashMap bucket. */
template <typename K, typename V>
class BeHashMapEntry : public BeNamedObject {
public:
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
	typedef void (*DeleteFunc)(Entry *entry);

	void Lock()
	{
		while (beOsAtomicCompareAndSwap32(&m_lock, 0, 1) == 1)
			beOsSleepUs(10);
	}

	void Unlock()
	{
		beOsAtomicCompareAndSwap32(&m_lock, 1, 0);
	}

	/* The value stored under key, or 0. */
	V Get(K key)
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

	HashFunc m_hash;
	DeleteFunc m_deleteFunc;
	uint32_t m_bucketCount;
	BeArray<Entry *> *m_buckets;
	volatile uint32_t m_lock;
};

/* A stream kind the table knows and its category. */
class BeStreamKindInfo : public BeNamedObject {
public:
	int m_kind;
	int m_category;
};

class BeStreamKindTable : public BeNamedObject {
public:
	virtual ~BeStreamKindTable();

	/* Whether kind is known and filed under category. */
	bool IsKindOfCategory(int kind, int category);
	/* kind when the table knows it, otherwise 0. */
	int GetKind(int kind);

	int m_interfaceKind;
	BeHashMap<int, BeStreamKindInfo *> m_kinds;
};

/* The shared table, 0 until the player creates it. */
extern BeStreamKindTable *g_beStreamKindTable;

/*
 * The stream-kind hooks: whether a kind is a source kind, a demultiplexer kind, or any known kind.
 * Callers go through the pointers and treat a null hook as "no".
 */
extern bool (*g_beIsSourceStreamKind)(int kind);
extern bool (*g_beIsDemuxStreamKind)(int kind);
extern bool (*g_beIsKnownStreamKind)(int kind);

bool beIsSourceStreamKind(int kind);
bool beIsDemuxStreamKind(int kind);
bool beIsKnownStreamKind(int kind);

/* Whether kind is one of BECore's own stream kinds or one the table knows. */
static inline bool beIsValidStreamKind(int kind)
{
	switch (kind) {
	case 1:
	case 2:
	case 3:
	case 4:
	case 10001:
	case 10002:
	case 10003:
	case 10004:
	case 10005:
	case 10006:
	case 10007:
	case 10008:
	case 10009:
	case 10010:
	case 10011:
	case 20000:
	case 20001:
	case 20002:
	case 30000:
	case 30001:
		return true;
	default:
		break;
	}
	if (g_beIsKnownStreamKind == 0 || !g_beIsKnownStreamKind(kind))
		return false;
	return true;
}

/* The table's hash: the kind's low four bits. */
uint32_t beStreamKindHash(const int &kind);

#endif
