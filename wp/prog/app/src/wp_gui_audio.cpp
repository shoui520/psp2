#include "wp_gui_audio.h"

WpGuiSoundFileLoaderBase::~WpGuiSoundFileLoaderBase() {}
#include "wp_bpm_loader.h"

#include <ctype.h>
#include <math.h>
#include <rtc.h>
#include <stdlib.h>
#include <string.h>

extern "C" short _FDtest(float *px);
extern "C" int sceSndxSetRandomSeed(unsigned int seed);
extern "C" int sceSndxResourceUnregister(int handle, void **outData, int flags);
extern "C" int wpSndxRegisterResource(void *data, const void *param, int flags, int a, int b, int c);
extern "C" int sndxResourceGetInfo(int handle, void *outInfo);
extern "C" int sndxResourceGetToneInfo(int handle, int index, void *outTone);
extern "C" int sndxResourceFindToneByName(int handle, const char *name, int flags);
extern "C" int sceSndxInstancePlay(int handle, int toneIndex, int mode);
extern "C" int sceSndxInstancePlayByName(int handle, const char *name, int mode);
extern "C" int sceSndxInstanceSetVolume(int instanceHandle, float volume);
extern "C" int sceSndxInstanceSetPan(int instanceHandle, float pan, float maxPan, float scale);
extern "C" int sceSndxInstanceDoFade(int instanceHandle, float targetVol, float duration);
extern "C" int sceSndxInstanceSetMasterVolume(float volume);
extern "C" int wpSndxStopSound(int instanceHandle, float fadeSec);
extern "C" int wpSndxGetStatus(int instanceHandle);
extern "C" int sceSndxInstanceDoFade2(int instanceHandle, float startVol, float targetVol, float duration);
extern "C" int sceSndxInstanceSetPitch(int instanceHandle, float pitch);
extern "C" int sceSndxInstanceSetSpeed(int instanceHandle, float speed);
extern "C" int sceSndxInstanceStart(int instanceHandle);
extern "C" int sceSndxInstanceStopCond(const void *cond, float fadeSec);
extern "C" int sceSndxInstanceDoFadeCond(const void *cond, float targetVol, float duration);
extern "C" int sceSndxInstanceSetCallbackHandler(int instanceHandle, int first, int second);
extern "C" int sceSndxInstanceSetMidiCmCallbackRange(int instanceHandle, int first, int second);
extern "C" int sceSndxInstanceSetMidiCcCallbackRange(int instanceHandle, int first, int second);

WpGuiSoundFileLoaderBase *g_guiSoundFileLoader;
WpGuiSoundEngine *g_guiAudioEngine;
int g_guiBgmHandle;
uint8_t g_sndBgmInGame2[0x1C0];
uint8_t g_sndTapIcon[0x40];
uint8_t g_sndTickle[0x10];

WpGuiAudioAllocFn g_guiAudioAllocFn;
WpGuiAudioFreeFn g_guiAudioFreeFn;
WpGuiSoundEngine *g_guiAudioEngineSingleton;
static int g_guiSoundNextBankId;
static int g_guiSoundNextVoiceId;
static int g_guiSoundNextStreamId;
static float g_guiSoundListenerDefault[4];
static float g_guiSoundStreamDefaultPos[4];
static const uint32_t g_guiSoundRegTag = 0;

struct WpGuiSoundSxdInfo {
	uint32_t m_raw[4];
	const char *m_name;
	uint32_t m_flags;
	uint32_t m_toneCount;
	uint32_t m_dataSize;
	uint32_t m_extra[3];
};

struct WpGuiSoundSxdToneInfo {
	uint32_t m_header;
	const char *m_name;
	uint32_t m_index;
	uint8_t m_isLoop;
	uint8_t m_isStream;
	uint16_t m_flags;
	uint32_t m_attrA;
	uint32_t m_attrB;
};

struct WpGuiSoundBankEntry;

struct WpGuiSoundHashNode {
	uint64_t m_key;
	void *m_value;
	uint32_t m_hashTag;
	WpGuiSoundHashNode *m_next;
};

struct WpGuiSoundHashMap {
	void *m_owner;
	void *m_listHead;
	float m_loadFactor;
	uint32_t m_maxLoad;
	uint32_t m_bucketReserved;
	WpGuiSoundHashNode **m_buckets;
	uint32_t m_bucketCount;
	WpGuiSoundHashNode **m_firstBucket;
	uint32_t m_size;
};

struct WpGuiSoundBankEntry {
	WpGuiSoundEngine *m_engine;
	char m_path[256];
	uint32_t m_padPath;
	int m_resourceHandle;
	int m_bankId;
	int m_refCount;
	int m_toneCount;
	uint32_t m_hashLow;
	uint32_t m_hashHigh;
	uint8_t m_ownsMemory;
	uint8_t m_tailAlign[3];
};

struct WpGuiSoundSlot {
	WpGuiSoundEngine *m_engine;
	int m_instanceHandle;
	int m_voiceId;
	int m_kind;
	uint32_t m_bankHashLow;
	uint32_t m_bankHashHigh;
	uint64_t m_nameKey;
	uint32_t m_state;
	uint8_t m_active;
	uint8_t m_stateAlign[3];
	float m_volume;
	uint32_t m_posAlign;
	float m_pos[4];
	int m_streamArg;
	int m_extraA;
	int m_extraB;
	int m_extraC;
	WpGuiSoundSlot *m_prev;
	WpGuiSoundSlot *m_next;
};

struct WpGuiSoundSlotList {
	WpGuiSoundSlot *m_head;
	WpGuiSoundSlot *m_tail;
	int m_count;
};

static inline void *wpGuiSoundAllocMem(size_t size)
{
	if (g_guiAudioAllocFn != NULL)
		return g_guiAudioAllocFn(size);
	return malloc(size);
}

static inline void wpGuiSoundFreeMem(void *ptr)
{
	if (g_guiAudioFreeFn != NULL)
		g_guiAudioFreeFn(ptr);
	else
		free(ptr);
}

/* 0x8113c680 */
uint32_t wpGuiSoundAdler32(uint32_t adler, const unsigned char *buf, int len)
{
	uint32_t sumA = adler & 0xFFFFu;
	uint32_t sumB = (adler >> 16) & 0xFFFFu;
	if (buf == NULL)
		return 1;
	while (len > 0) {
		int chunk = len < 5552 ? len : 5552;
		len -= chunk;
		while (chunk >= 16) {
			for (int i = 0; i < 16; ++i) {
				sumA += buf[i];
				sumB += sumA;
			}
			buf += 16;
			chunk -= 16;
		}
		while (chunk != 0) {
			sumA += *buf++;
			sumB += sumA;
			--chunk;
		}
		sumA %= 0xFFF1u;
		sumB %= 0xFFF1u;
	}
	return sumA | (sumB << 16);
}

static uint64_t wpGuiSoundHashKey(const char *str)
{
	unsigned char upper[256];
	int len = static_cast<int>(strlen(str));
	for (int i = 0; i < len; ++i)
		upper[i] = static_cast<unsigned char>(toupper(static_cast<signed char>(str[i])));
	upper[len] = 0;
	uint32_t high = 0;
	if (len >= 6) {
		high = wpGuiSoundAdler32(0, upper, 6);
	} else {
		for (int i = 0; i < len && i < 4; ++i) {
			high |= upper[i];
			if (i < 3)
				high <<= 8;
		}
	}
	uint32_t low = wpGuiSoundAdler32(0, upper, len);
	return (static_cast<uint64_t>(high) << 32) | low;
}

static uint32_t wpGuiSoundHashBucket(const WpGuiSoundHashMap *map, uint64_t key)
{
	uint32_t hi = static_cast<uint32_t>(key >> 32);
	uint32_t mix = (static_cast<uint32_t>(key) + (hi << 6) + (hi >> 2)) ^ hi;
	return mix % map->m_bucketCount;
}

static const unsigned int g_guiSoundPrimeTable[28] = {
	5, 11, 23, 53, 97, 193, 389, 769, 1543, 3079, 6151, 12289, 24593, 49157,
	98317, 196613, 393241, 786433, 1572869, 3145739, 6291469, 12582917,
	25165843, 50331653, 100663319, 201326611, 402653189, 805306457
};

static __attribute__((always_inline)) void wpGuiSoundMapInit(WpGuiSoundHashMap *map, uint32_t minBuckets)
{
	map->m_owner = NULL;
	map->m_loadFactor = 1.0f;
	uint32_t buckets = g_guiSoundPrimeTable[27];
	for (int i = 0; i < 28; ++i) {
		if (g_guiSoundPrimeTable[i] >= minBuckets) {
			buckets = g_guiSoundPrimeTable[i];
			break;
		}
	}
	map->m_bucketCount = buckets;
	map->m_bucketReserved = 0;
	map->m_size = 0;
	size_t bytes = (buckets + 1) * sizeof(WpGuiSoundHashNode *);
	WpGuiSoundHashNode **arr = static_cast<WpGuiSoundHashNode **>(wpGuiSoundAllocMem(bytes));
	for (uint32_t i = 0; i <= buckets; ++i)
		arr[i] = NULL;
	arr[buckets] = reinterpret_cast<WpGuiSoundHashNode *>(&arr[buckets]);
	map->m_buckets = arr;
	map->m_firstBucket = &arr[buckets];
	double limit = static_cast<double>(map->m_loadFactor) * static_cast<double>(buckets);
	double ceilLimit = ceil(limit);
	map->m_maxLoad = ceilLimit < 4294967295.0 ? static_cast<uint32_t>(ceilLimit) : 0xFFFFFFFFu;
}

static void *wpGuiSoundMapFind(const WpGuiSoundHashMap *map, uint64_t key)
{
	uint32_t idx = wpGuiSoundHashBucket(map, key);
	for (WpGuiSoundHashNode *n = map->m_buckets[idx]; n != NULL; n = n->m_next) {
		if (n->m_key == key)
			return n->m_value;
	}
	return NULL;
}

__attribute__((noinline))
void *&wpGuiSoundMapInsertSlot(WpGuiSoundHashMap *map, const uint64_t &keyRef)
{
	uint64_t key = keyRef;
	uint32_t hi = static_cast<uint32_t>(key >> 32);
	uint32_t mix = (static_cast<uint32_t>(key) + (hi << 6) + (hi >> 2)) ^ hi;
	uint32_t idx = mix % map->m_bucketCount;
	for (WpGuiSoundHashNode *n = map->m_buckets[idx]; n != NULL; n = n->m_next) {
		if (n->m_key == key)
			return n->m_value;
	}
	WpGuiSoundHashNode *node = static_cast<WpGuiSoundHashNode *>(wpGuiSoundAllocMem(sizeof(WpGuiSoundHashNode)));
	if (node != NULL) {
		node->m_key = key;
		node->m_value = NULL;
		node->m_hashTag = 0;
		node->m_next = NULL;
	}
	uint32_t newSize = map->m_size + 1u;
	if (newSize >= map->m_maxLoad) {
		uint32_t grown = map->m_size + (map->m_size >> 1);
		if (newSize < grown)
			newSize = grown;
		double minBucketsD = floor(static_cast<double>(newSize) / static_cast<double>(map->m_loadFactor));
		uint32_t minBuckets = (minBucketsD < 4294967295.0) ? static_cast<uint32_t>(minBucketsD) : 0xFFFFFFFFu;
		uint32_t targetBuckets = g_guiSoundPrimeTable[27];
		for (int i = 0; i < 28; ++i) {
			if (g_guiSoundPrimeTable[i] >= minBuckets + 1u) {
				targetBuckets = g_guiSoundPrimeTable[i];
				break;
			}
		}
		if (targetBuckets != map->m_bucketCount) {
			size_t bytes = (targetBuckets + 1u) * sizeof(WpGuiSoundHashNode *);
			WpGuiSoundHashNode **newArr = static_cast<WpGuiSoundHashNode **>(wpGuiSoundAllocMem(bytes));
			for (uint32_t i = 0; i <= targetBuckets; ++i)
				newArr[i] = NULL;
			WpGuiSoundHashNode **newFirst = &newArr[targetBuckets];
			newArr[targetBuckets] = reinterpret_cast<WpGuiSoundHashNode *>(newFirst);
			WpGuiSoundHashNode **oldEnd = &map->m_buckets[map->m_bucketCount];
			uint32_t moved = 0;
			for (WpGuiSoundHashNode **b = map->m_firstBucket; b != oldEnd; ++b) {
				while (*b != NULL) {
					WpGuiSoundHashNode *cur = *b;
					*b = cur->m_next;
					--map->m_size;
					++moved;
					uint32_t cHi = static_cast<uint32_t>(cur->m_key >> 32);
					uint32_t cMix = (static_cast<uint32_t>(cur->m_key) + (cHi << 6) + (cHi >> 2)) ^ cHi;
					uint32_t cIdx = cMix % targetBuckets;
					cur->m_next = newArr[cIdx];
					newArr[cIdx] = cur;
					if (&newArr[cIdx] < newFirst)
						newFirst = &newArr[cIdx];
				}
			}
			WpGuiSoundHashNode **oldBuckets = map->m_buckets;
			map->m_buckets = newArr;
			map->m_bucketCount = targetBuckets;
			map->m_firstBucket = newFirst;
			map->m_size = moved;
			double limit = ceil(static_cast<double>(map->m_loadFactor) * static_cast<double>(targetBuckets));
			map->m_maxLoad = (limit < 4294967295.0) ? static_cast<uint32_t>(limit) : 0xFFFFFFFFu;
			if (oldBuckets != NULL)
				wpGuiSoundFreeMem(oldBuckets);
		}
		idx = mix % map->m_bucketCount;
	}
	node->m_next = map->m_buckets[idx];
	map->m_buckets[idx] = node;
	++map->m_size;
	if (&map->m_buckets[idx] < map->m_firstBucket)
		map->m_firstBucket = &map->m_buckets[idx];
	return node->m_value;
}

static __attribute__((always_inline)) void wpGuiSoundMapInsert(WpGuiSoundHashMap *map, uint64_t key, void *value)
{
	wpGuiSoundMapInsertSlot(map, key) = value;
}

static void wpGuiSoundMapErase(WpGuiSoundHashMap *map, uint64_t key)
{
	uint32_t idx = wpGuiSoundHashBucket(map, key);
	WpGuiSoundHashNode **cur = &map->m_buckets[idx];
	while (*cur != NULL) {
		if ((*cur)->m_key == key) {
			WpGuiSoundHashNode *dead = *cur;
			*cur = dead->m_next;
			wpGuiSoundFreeMem(dead);
			--map->m_size;
			return;
		}
		cur = &(*cur)->m_next;
	}
}

static void wpGuiSoundMapClearNodes(WpGuiSoundHashMap *map)
{
	WpGuiSoundHashNode **end = &map->m_buckets[map->m_bucketCount];
	for (WpGuiSoundHashNode **b = map->m_firstBucket; b != end; ++b) {
		WpGuiSoundHashNode *n = *b;
		*b = NULL;
		while (n != NULL) {
			WpGuiSoundHashNode *next = n->m_next;
			wpGuiSoundFreeMem(n);
			n = next;
		}
	}
	map->m_firstBucket = end;
	map->m_size = 0;
}

static void wpGuiSoundMapDestroy(WpGuiSoundHashMap *map)
{
	wpGuiSoundMapClearNodes(map);
	wpGuiSoundFreeMem(map->m_buckets);
	map->m_buckets = NULL;
}

/* 0x8113c480 */
void wpGuiSoundBankInit(WpGuiSoundBankEntry *entry, const char *path, int resHandle,
                        int unusedA, uint32_t hashLow, uint32_t hashHigh, int toneCount, uint8_t ownsMem)
{
	(void)unusedA;
	strcpy(entry->m_path, path);
	entry->m_resourceHandle = resHandle;
	entry->m_hashLow = hashLow;
	entry->m_hashHigh = hashHigh;
	entry->m_toneCount = toneCount;
	entry->m_ownsMemory = ownsMem;
	g_guiSoundNextBankId = static_cast<uint16_t>(g_guiSoundNextBankId + 1);
	entry->m_bankId = g_guiSoundNextBankId;
	entry->m_refCount = 1;
}

/* 0x8113c4d6 */
void wpGuiSoundBankRelease(WpGuiSoundBankEntry *entry)
{
	void *data = NULL;
	sceSndxResourceUnregister(entry->m_resourceHandle, &data, 0);
	if (data != NULL) {
		if (entry->m_ownsMemory != 0) {
			wpGuiSoundFreeMem(data);
		} else {
			WpGuiSoundFileLoaderBase *loader = *reinterpret_cast<WpGuiSoundFileLoaderBase **>(
				reinterpret_cast<uintptr_t>(entry->m_engine) + 8);
			loader->releaseFile(data);
		}
	}
}

/* 0x8113c528 */
int wpGuiSoundSlotInitVoice(WpGuiSoundSlot *slot, int instanceHandle,
                            uint64_t hashPair, uint64_t nameKey, const float *pos, float volume)
{
	slot->m_volume = volume;
	slot->m_state = 0;
	slot->m_instanceHandle = instanceHandle;
	slot->m_pos[0] = pos[0];
	slot->m_pos[1] = pos[1];
	slot->m_pos[2] = pos[2];
	slot->m_pos[3] = pos[3];
	slot->m_bankHashLow = static_cast<uint32_t>(hashPair);
	slot->m_bankHashHigh = static_cast<uint32_t>(hashPair >> 32);
	slot->m_nameKey = nameKey;
	slot->m_kind = 0;
	g_guiSoundNextVoiceId = static_cast<uint16_t>(g_guiSoundNextVoiceId + 1);
	slot->m_voiceId = g_guiSoundNextVoiceId;
	slot->m_active = 1;
	return g_guiSoundNextVoiceId;
}

/* 0x8113c580 */
int wpGuiSoundSlotInitStream(WpGuiSoundSlot *slot, int instanceHandle, uint64_t hashPair,
                             int streamArg, int extraA, int extraB, int extraC)
{
	slot->m_state = 0;
	slot->m_volume = 1.0f;
	slot->m_instanceHandle = instanceHandle;
	slot->m_bankHashLow = static_cast<uint32_t>(hashPair);
	slot->m_bankHashHigh = static_cast<uint32_t>(hashPair >> 32);
	slot->m_pos[0] = g_guiSoundStreamDefaultPos[0];
	slot->m_pos[1] = g_guiSoundStreamDefaultPos[1];
	slot->m_pos[2] = g_guiSoundStreamDefaultPos[2];
	slot->m_pos[3] = g_guiSoundStreamDefaultPos[3];
	slot->m_nameKey = 0;
	slot->m_streamArg = streamArg;
	slot->m_extraA = extraA;
	slot->m_extraB = extraB;
	slot->m_extraC = extraC;
	g_guiSoundNextStreamId = static_cast<uint16_t>(g_guiSoundNextStreamId + 1);
	slot->m_voiceId = g_guiSoundNextStreamId;
	slot->m_active = 1;
	slot->m_kind = 1;
	return g_guiSoundNextStreamId;
}

/* 0x8113c5fc */
void wpGuiSoundListPushBack(WpGuiSoundSlotList *list, WpGuiSoundSlot *slot)
{
	slot->m_next = NULL;
	slot->m_prev = list->m_tail;
	if (list->m_tail != NULL)
		list->m_tail->m_next = slot;
	if (list->m_head == NULL)
		list->m_head = slot;
	list->m_tail = slot;
	++list->m_count;
}

/* 0x8113c624 */
void wpGuiSoundListRemove(WpGuiSoundSlotList *list, WpGuiSoundSlot *slot)
{
	if (slot->m_prev != NULL)
		slot->m_prev->m_next = slot->m_next;
	if (slot->m_next != NULL)
		slot->m_next->m_prev = slot->m_prev;
	if (slot == list->m_head)
		list->m_head = slot->m_next;
	if (slot == list->m_tail)
		list->m_tail = slot->m_prev;
	slot->m_prev = NULL;
	slot->m_next = NULL;
	--list->m_count;
}

struct WpGuiSoundEngineImpl : public WpGuiSoundEngine {
	uint8_t m_initialized;
	uint8_t m_initAlign[3];
	WpGuiSoundFileLoaderBase *m_loader;
	uint32_t m_ownerTag;
	float m_listenerPos[4];
	float m_listenerDir[4];
	int m_spatialMode;
	float m_attenuationScale;
	WpGuiSoundHashMap m_toneMap;
	WpGuiSoundHashMap m_bankMap;
	WpGuiSoundSlot m_slots[128];
	WpGuiSoundSlotList m_activeList;
	WpGuiSoundSlotList m_freeList;

	WpGuiSoundEngineImpl()
	{
		m_initialized = 0;
		m_loader = NULL;
		m_ownerTag = 0;
		m_spatialMode = 0;
		m_attenuationScale = 0.0f;
		wpGuiSoundMapInit(&m_toneMap, 50);
		wpGuiSoundMapInit(&m_bankMap, 50);
		for (int i = 0; i < 128; ++i) {
			m_slots[i].m_engine = NULL;
			m_slots[i].m_voiceId = -1;
			m_slots[i].m_kind = 0;
			m_slots[i].m_prev = NULL;
			m_slots[i].m_next = NULL;
		}
		m_activeList.m_head = NULL;
		m_activeList.m_tail = NULL;
		m_activeList.m_count = 0;
		m_freeList.m_head = NULL;
		m_freeList.m_tail = NULL;
		m_freeList.m_count = 0;
	}

	virtual ~WpGuiSoundEngineImpl()
	{
		terminate();
		wpGuiSoundMapDestroy(&m_bankMap);
		wpGuiSoundMapDestroy(&m_toneMap);
	}

	__attribute__((noinline))
	void registerBankTones(WpGuiSoundBankEntry *bank)
	{
		for (int i = 0; i < bank->m_toneCount; ++i) {
			WpGuiSoundSxdToneInfo info;
			sndxResourceGetToneInfo(bank->m_resourceHandle, i, &info);
			uint64_t key = wpGuiSoundHashKey(info.m_name);
			if (wpGuiSoundMapFind(&m_toneMap, key) == NULL)
				wpGuiSoundMapInsert(&m_toneMap, key, bank);
		}
	}

	__attribute__((noinline))
	WpGuiSoundBankEntry *findBankByName(const char *path)
	{
		return static_cast<WpGuiSoundBankEntry *>(wpGuiSoundMapFind(&m_bankMap, wpGuiSoundHashKey(path)));
	}

	__attribute__((noinline))
	WpGuiSoundBankEntry *findBankByTone(const char *name)
	{
		return static_cast<WpGuiSoundBankEntry *>(wpGuiSoundMapFind(&m_toneMap, wpGuiSoundHashKey(name)));
	}

	__attribute__((noinline))
	WpGuiSoundBankEntry *findBankById(int bankId)
	{
		WpGuiSoundHashNode **end = &m_bankMap.m_buckets[m_bankMap.m_bucketCount];
		for (WpGuiSoundHashNode **b = m_bankMap.m_firstBucket; b != end; ++b) {
			for (WpGuiSoundHashNode *n = *b; n != NULL; n = n->m_next) {
				WpGuiSoundBankEntry *entry = static_cast<WpGuiSoundBankEntry *>(n->m_value);
				if (entry != NULL && entry->m_bankId == bankId)
					return entry;
			}
		}
		return NULL;
	}

	__attribute__((noinline))
	WpGuiSoundSlot *findSlotByName(const char *name)
	{
		uint64_t key = wpGuiSoundHashKey(name);
		for (WpGuiSoundSlot *s = m_activeList.m_head; s != NULL; s = s->m_next) {
			if (s->m_nameKey == key)
				return s;
		}
		return NULL;
	}

	WpGuiSoundSlot *findSlotById(int id)
	{
		for (WpGuiSoundSlot *s = m_activeList.m_head; s != NULL; s = s->m_next) {
			if (s->m_voiceId == id)
				return s;
		}
		return NULL;
	}

	__attribute__((noinline))
	void applySpatial(int instanceHandle, const float *pos, float volume)
	{
		if (pos != NULL && _FDtest(const_cast<float *>(&pos[0])) != 2 &&
		    _FDtest(const_cast<float *>(&pos[1])) != 2 &&
		    _FDtest(const_cast<float *>(&pos[2])) != 2 &&
		    _FDtest(&m_listenerPos[0]) != 2 &&
		    _FDtest(&m_listenerPos[1]) != 2 &&
		    _FDtest(&m_listenerPos[2]) != 2) {
			float dx = pos[0] - m_listenerPos[0];
			float dz = pos[2] - m_listenerPos[2];
			if ((m_spatialMode & 1) != 0) {
				float angleA = atan2f(dx, dz);
				float angleB = atan2f(m_listenerDir[0], m_listenerDir[2]);
				sceSndxInstanceSetPan(instanceHandle, angleA - angleB, 1.0f, 0.1591549f);
			}
		}
		sceSndxInstanceSetVolume(instanceHandle, volume);
	}

	__attribute__((noinline))
	void unregisterBankTones(WpGuiSoundBankEntry *bank)
	{
		for (int i = 0; i < bank->m_toneCount; ++i) {
			WpGuiSoundSxdToneInfo info;
			sndxResourceGetToneInfo(bank->m_resourceHandle, i, &info);
			wpGuiSoundMapErase(&m_toneMap, wpGuiSoundHashKey(info.m_name));
		}
	}

	__attribute__((noinline))
	void releaseBank(WpGuiSoundBankEntry *bank)
	{
		if (--bank->m_refCount > 0)
			return;
		stopBankById(bank->m_bankId);
		uint64_t key = static_cast<uint64_t>(bank->m_hashLow) |
		               (static_cast<uint64_t>(bank->m_hashHigh) << 32);
		wpGuiSoundMapErase(&m_bankMap, key);
		unregisterBankTones(bank);
		wpGuiSoundBankRelease(bank);
		wpGuiSoundFreeMem(bank);
	}

	__attribute__((noinline))
	int playInternal(WpGuiSoundBankEntry *bank, const char *toneName, int toneIndex,
	                 void *posPtr, float volume, float pitch, float speed, float range)
	{
		char nameBuf[128];
		nameBuf[0] = 0;
		int inst = -1;
		if (toneName != NULL) {
			if (sndxResourceFindToneByName(bank->m_resourceHandle, toneName, 0) < 0)
				return -1;
			inst = sceSndxInstancePlayByName(bank->m_resourceHandle, toneName, 3);
			strcpy(nameBuf, toneName);
		} else {
			inst = sceSndxInstancePlay(bank->m_resourceHandle, toneIndex, 3);
			WpGuiSoundSxdToneInfo info;
			if (sndxResourceGetToneInfo(bank->m_resourceHandle, toneIndex, &info) >= 0)
				strcpy(nameBuf, info.m_name);
		}
		if (inst < 0)
			return -1;
		const float *pos = static_cast<const float *>(posPtr);
		if (m_spatialMode != 0)
			applySpatial(inst, pos, volume);
		else if (range > 0.0f)
			sceSndxInstanceDoFade2(inst, 0.0f, volume, range);
		else
			sceSndxInstanceSetVolume(inst, volume);
		if (pitch != 1.0f)
			sceSndxInstanceSetPitch(inst, pitch);
		if (speed != 1.0f)
			sceSndxInstanceSetSpeed(inst, speed);
		sceSndxInstanceStart(inst);
		WpGuiSoundSlot *slot = m_freeList.m_head;
		if (slot == NULL)
			return -1;
		wpGuiSoundListRemove(&m_freeList, slot);
		wpGuiSoundListPushBack(&m_activeList, slot);
		uint64_t key = wpGuiSoundHashKey(nameBuf);
		uint64_t hashPair = static_cast<uint64_t>(bank->m_hashLow) |
		                    (static_cast<uint64_t>(bank->m_hashHigh) << 32);
		return wpGuiSoundSlotInitVoice(slot, inst, hashPair, key,
		                               pos != NULL ? pos : g_guiSoundListenerDefault, volume);
	}

	int playStreamInternal(WpGuiSoundBankEntry *bank, const char *toneName, int toneIndex,
	                       int streamArg, void *extra)
	{
		(void)extra;
		int inst = toneName != NULL
			? sceSndxInstancePlayByName(bank->m_resourceHandle, toneName, 3)
			: sceSndxInstancePlay(bank->m_resourceHandle, toneIndex, 3);
		if (inst < 0)
			return -1;
		sceSndxInstanceStart(inst);
		WpGuiSoundSlot *slot = m_freeList.m_head;
		if (slot == NULL)
			return -1;
		wpGuiSoundListRemove(&m_freeList, slot);
		wpGuiSoundListPushBack(&m_activeList, slot);
		uint64_t hashPair = static_cast<uint64_t>(bank->m_hashLow) |
		                    (static_cast<uint64_t>(bank->m_hashHigh) << 32);
		return wpGuiSoundSlotInitStream(slot, inst, hashPair, streamArg, 0, 0, 0);
	}

	virtual int init(WpGuiSoundFileLoaderBase *loader)
	{
		if (m_initialized != 0)
			return 1;
		m_loader = loader;
		for (int i = 0; i < 128; ++i) {
			m_slots[i].m_engine = this;
			wpGuiSoundListPushBack(&m_freeList, &m_slots[i]);
		}
		m_spatialMode = 3;
		memcpy(m_listenerPos, g_guiSoundListenerDefault, sizeof(m_listenerPos));
		setAttenuationScale(300.0f);
		m_initialized = 1;
		return 1;
	}

	virtual int terminate()
	{
		unloadAllBanks();
		return 1;
	}

	virtual int update()
	{
		WpGuiSoundSlot *cur = m_activeList.m_head;
		while (cur != NULL) {
			WpGuiSoundSlot *slot = cur;
			cur = cur->m_next;
			int status = wpSndxGetStatus(slot->m_instanceHandle);
			if (status == 0) {
				wpGuiSoundListRemove(&m_activeList, slot);
				wpGuiSoundListPushBack(&m_freeList, slot);
			} else if ((status & 0x100) != 0 || (status & 1) == 0 || (status & 0x200) != 0) {
				wpSndxStopSound(slot->m_instanceHandle, 0.0f);
				wpGuiSoundListRemove(&m_activeList, slot);
				wpGuiSoundListPushBack(&m_freeList, slot);
			} else {
				if (slot->m_active != 0 && (status & 0x10) != 0)
					slot->m_active = 0;
				if ((m_spatialMode & 3) != 0)
					applySpatial(slot->m_instanceHandle, slot->m_pos, slot->m_volume);
			}
		}
		return 1;
	}

	virtual int loadBank(const char *path)
	{
		WpGuiSoundBankEntry *existing = findBankByName(path);
		if (existing != NULL) {
			++existing->m_refCount;
			return existing->m_bankId;
		}
		int fileSize = 0;
		void *data = m_loader->loadFile(path, &fileSize);
		if (data == NULL)
			return -1;
		int res = wpSndxRegisterResource(data, &g_guiSoundRegTag, 0, 0, 0, 0);
		if (res < 0) {
			m_loader->releaseFile(data);
			return -1;
		}
		WpGuiSoundSxdInfo info;
		if (sndxResourceGetInfo(res, &info) < 0) {
			sceSndxResourceUnregister(res, NULL, 0);
			m_loader->releaseFile(data);
			return -1;
		}
		uint64_t key = wpGuiSoundHashKey(path);
		WpGuiSoundBankEntry *bank = static_cast<WpGuiSoundBankEntry *>(wpGuiSoundAllocMem(sizeof(WpGuiSoundBankEntry)));
		if (bank == NULL) {
			sceSndxResourceUnregister(res, NULL, 0);
			m_loader->releaseFile(data);
			return -1;
		}
		bank->m_engine = this;
		wpGuiSoundBankInit(bank, path, res, 0, static_cast<uint32_t>(key),
		                   static_cast<uint32_t>(key >> 32), static_cast<int>(info.m_toneCount), 0);
		wpGuiSoundMapInsert(&m_bankMap, key, bank);
		registerBankTones(bank);
		return bank->m_bankId;
	}

	virtual int unloadBankByName(const char *path)
	{
		WpGuiSoundBankEntry *bank = findBankByName(path);
		if (bank == NULL)
			return 0;
		releaseBank(bank);
		return 1;
	}

	virtual int unloadBankById(int id)
	{
		WpGuiSoundBankEntry *bank = findBankById(id);
		if (bank == NULL)
			return 0;
		releaseBank(bank);
		return 1;
	}

	virtual int unloadAllBanks()
	{
		WpGuiSoundHashNode **end = &m_bankMap.m_buckets[m_bankMap.m_bucketCount];
		for (WpGuiSoundHashNode **b = m_bankMap.m_firstBucket; b != end; ++b) {
			for (WpGuiSoundHashNode *n = *b; n != NULL; n = n->m_next) {
				WpGuiSoundBankEntry *bank = static_cast<WpGuiSoundBankEntry *>(n->m_value);
				if (bank != NULL) {
					wpGuiSoundBankRelease(bank);
					wpGuiSoundFreeMem(bank);
				}
			}
		}
		wpGuiSoundMapClearNodes(&m_bankMap);
		wpGuiSoundMapClearNodes(&m_toneMap);
		return 1;
	}

	virtual int loadBankFromStream(const char *name, void *stream)
	{
		WpGuiSoundBankEntry *existing = findBankByName(name);
		if (existing != NULL) {
			++existing->m_refCount;
			return existing->m_bankId;
		}
		int res = wpSndxRegisterResource(stream, &g_guiSoundRegTag, 0, 0, 0, 0);
		if (res < 0)
			return -1;
		WpGuiSoundSxdInfo info;
		if (sndxResourceGetInfo(res, &info) < 0) {
			sceSndxResourceUnregister(res, NULL, 0);
			return -1;
		}
		uint64_t key = wpGuiSoundHashKey(name);
		WpGuiSoundBankEntry *bank = static_cast<WpGuiSoundBankEntry *>(wpGuiSoundAllocMem(sizeof(WpGuiSoundBankEntry)));
		if (bank == NULL) {
			sceSndxResourceUnregister(res, NULL, 0);
			return -1;
		}
		bank->m_engine = this;
		wpGuiSoundBankInit(bank, name, res, 0, static_cast<uint32_t>(key),
		                   static_cast<uint32_t>(key >> 32), static_cast<int>(info.m_toneCount), 1);
		wpGuiSoundMapInsert(&m_bankMap, key, bank);
		registerBankTones(bank);
		return bank->m_bankId;
	}

	virtual int setMasterVolume(float volume)
	{
		return sceSndxInstanceSetMasterVolume(volume);
	}

	virtual int play(const char *name, void *handle, float volume)
	{
		WpGuiSoundBankEntry *bank = findBankByTone(name);
		return bank != NULL ? playInternal(bank, name, 0, handle, volume, 1.0f, 1.0f, 0.0f) : -1;
	}

	virtual int playInBank(const char *bankName, const char *toneName, void *pos, float volume)
	{
		WpGuiSoundBankEntry *bank = findBankByName(bankName);
		return bank != NULL ? playInternal(bank, toneName, 0, pos, volume, 1.0f, 1.0f, 0.0f) : -1;
	}

	virtual int playInBankByIndex(const char *bankName, int toneIndex, void *pos, float volume)
	{
		WpGuiSoundBankEntry *bank = findBankByName(bankName);
		return bank != NULL ? playInternal(bank, NULL, toneIndex, pos, volume, 1.0f, 1.0f, 0.0f) : -1;
	}

	virtual int playByBankId(int bankId, int toneIndex, void *pos, float volume)
	{
		WpGuiSoundBankEntry *bank = findBankById(bankId);
		return bank != NULL ? playInternal(bank, NULL, toneIndex, pos, volume, 1.0f, 1.0f, 0.0f) : -1;
	}

	virtual int playWithPan(const char *name, void *pos, float pan, float volume)
	{
		WpGuiSoundBankEntry *bank = findBankByTone(name);
		return bank != NULL ? playInternal(bank, name, 0, pos, volume, 1.0f, 1.0f, pan) : -1;
	}

	virtual int playEx(const char *name, void *pos, float volume, float pan, float pitch, float speed)
	{
		WpGuiSoundBankEntry *bank = findBankByTone(name);
		return bank != NULL ? playInternal(bank, name, 0, pos, volume, pitch, speed, pan) : -1;
	}

	virtual int playInBankEx(const char *bankName, const char *toneName, void *pos, float volume, float pan, float pitch, float speed)
	{
		WpGuiSoundBankEntry *bank = findBankByName(bankName);
		return bank != NULL ? playInternal(bank, toneName, 0, pos, volume, pitch, speed, pan) : -1;
	}

	virtual int playInBankByIndexEx(const char *bankName, int toneIndex, void *pos, float volume, float pan, float pitch, float speed)
	{
		WpGuiSoundBankEntry *bank = findBankByName(bankName);
		return bank != NULL ? playInternal(bank, NULL, toneIndex, pos, volume, pitch, speed, pan) : -1;
	}

	virtual int playByBankIdEx(int bankId, int toneIndex, void *pos, float volume, float pan, float pitch, float speed)
	{
		WpGuiSoundBankEntry *bank = findBankById(bankId);
		return bank != NULL ? playInternal(bank, NULL, toneIndex, pos, volume, pitch, speed, pan) : -1;
	}

	virtual int playStreamByName(const char *bankName, const char *toneName, int streamArg, void *extra)
	{
		WpGuiSoundBankEntry *bank = findBankByName(bankName);
		return bank != NULL ? playStreamInternal(bank, toneName, 0, streamArg, extra) : -1;
	}

	virtual int playStreamById(int bankId, int toneIndex, int streamArg, void *extra)
	{
		WpGuiSoundBankEntry *bank = findBankById(bankId);
		return bank != NULL ? playStreamInternal(bank, NULL, toneIndex, streamArg, extra) : -1;
	}

	virtual int stopByName(const char *name)
	{
		WpGuiSoundSlot *s = findSlotByName(name);
		return s != NULL ? (static_cast<unsigned int>(wpSndxStopSound(s->m_instanceHandle, 0.0f)) >> 31) : 0;
	}

	virtual int stopById(int id)
	{
		WpGuiSoundSlot *s = findSlotById(id);
		return s != NULL ? (static_cast<unsigned int>(wpSndxStopSound(s->m_instanceHandle, 0.0f)) >> 31) : 0;
	}

	virtual int stopBankByName(const char *bankName)
	{
		WpGuiSoundBankEntry *bank = findBankByName(bankName);
		if (bank == NULL)
			return 0;
		uint32_t cond[5] = { 1, static_cast<uint32_t>(bank->m_resourceHandle), 0, 0, 0 };
		return static_cast<unsigned int>(sceSndxInstanceStopCond(cond, 0.0f)) >> 31;
	}

	virtual int stopBankById(int bankId)
	{
		WpGuiSoundBankEntry *bank = findBankById(bankId);
		if (bank == NULL)
			return 0;
		uint32_t cond[5] = { 1, static_cast<uint32_t>(bank->m_resourceHandle), 0, 0, 0 };
		return static_cast<unsigned int>(sceSndxInstanceStopCond(cond, 0.0f)) >> 31;
	}

	virtual int stopAll()
	{
		uint32_t cond[5] = { 1, 0, 0, 0, 0 };
		return static_cast<unsigned int>(sceSndxInstanceStopCond(cond, 0.0f)) >> 31;
	}

	virtual void setAttenuationScale(float scale)
	{
		m_attenuationScale = scale * scale;
	}

	virtual void setSpatialMode(int mode)
	{
		m_spatialMode = mode;
	}

	virtual void setListener(const float *pos, const float *dir)
	{
		if (pos != NULL) {
			memcpy(m_listenerPos, pos, sizeof(m_listenerPos));
			memcpy(m_listenerDir, dir, sizeof(m_listenerDir));
		} else {
			memcpy(m_listenerPos, g_guiSoundListenerDefault, sizeof(m_listenerPos));
		}
	}

	virtual int setSoundPosition(const char *name, const float *pos)
	{
		WpGuiSoundSlot *s = findSlotByName(name);
		if (s == NULL)
			return 0;
		memcpy(s->m_pos, pos, sizeof(s->m_pos));
		applySpatial(s->m_instanceHandle, pos, s->m_volume);
		return 1;
	}

	virtual int fadeOutByName(const char *name, float duration)
	{
		WpGuiSoundSlot *s = findSlotByName(name);
		return s != NULL ? (static_cast<unsigned int>(sceSndxInstanceDoFade(s->m_instanceHandle, 0.0f, duration)) >> 31) : 0;
	}

	virtual int fadeOutById(int id, float duration)
	{
		WpGuiSoundSlot *s = findSlotById(id);
		return s != NULL ? (static_cast<unsigned int>(sceSndxInstanceDoFade(s->m_instanceHandle, 0.0f, duration)) >> 31) : 0;
	}

	virtual int fadeOutAll(float duration)
	{
		uint32_t cond[5] = { 1, 0, 0, 0, 0 };
		return static_cast<unsigned int>(sceSndxInstanceDoFadeCond(cond, 0.0f, duration)) >> 31;
	}

	virtual int isPausedByName(const char *name)
	{
		WpGuiSoundSlot *s = findSlotByName(name);
		return s != NULL && (wpSndxGetStatus(s->m_instanceHandle) & 0x40) != 0;
	}

	virtual int isPausedById(int id)
	{
		WpGuiSoundSlot *s = findSlotById(id);
		return s != NULL && (wpSndxGetStatus(s->m_instanceHandle) & 0x40) != 0;
	}

	virtual int isPlayingByName(const char *name)
	{
		WpGuiSoundSlot *s = findSlotByName(name);
		if (s == NULL)
			return 0;
		int st = wpSndxGetStatus(s->m_instanceHandle);
		return (st & 1) != 0 && (st & (0x20 | 0x80 | 0x100 | 0x200)) == 0;
	}

	virtual int isPlayingById(int id)
	{
		WpGuiSoundSlot *s = findSlotById(id);
		if (s == NULL)
			return 0;
		int st = wpSndxGetStatus(s->m_instanceHandle);
		return (st & 1) != 0 && (st & (0x20 | 0x80 | 0x100 | 0x200)) == 0;
	}

	virtual int setVolumeByName(const char *name, float volume)
	{
		WpGuiSoundSlot *s = findSlotByName(name);
		return s != NULL ? (static_cast<unsigned int>(sceSndxInstanceSetVolume(s->m_instanceHandle, volume)) >> 31) : 0;
	}

	virtual int setVolumeById(int id, float volume)
	{
		WpGuiSoundSlot *s = findSlotById(id);
		return s != NULL ? (static_cast<unsigned int>(sceSndxInstanceSetVolume(s->m_instanceHandle, volume)) >> 31) : 0;
	}

	virtual int setPitchByName(const char *name, float pitch)
	{
		WpGuiSoundSlot *s = findSlotByName(name);
		return s != NULL ? (static_cast<unsigned int>(sceSndxInstanceSetPitch(s->m_instanceHandle, pitch)) >> 31) : 0;
	}

	virtual int setPitchById(int id, float pitch)
	{
		WpGuiSoundSlot *s = findSlotById(id);
		return s != NULL ? (static_cast<unsigned int>(sceSndxInstanceSetPitch(s->m_instanceHandle, pitch)) >> 31) : 0;
	}

	virtual int setSpeedByName(const char *name, float speed)
	{
		WpGuiSoundSlot *s = findSlotByName(name);
		return s != NULL ? (static_cast<unsigned int>(sceSndxInstanceSetSpeed(s->m_instanceHandle, speed)) >> 31) : 0;
	}

	virtual int setSpeedById(int id, float speed)
	{
		WpGuiSoundSlot *s = findSlotById(id);
		return s != NULL ? (static_cast<unsigned int>(sceSndxInstanceSetSpeed(s->m_instanceHandle, speed)) >> 31) : 0;
	}

	virtual int setParamA(int id, int a, int b)
	{
		WpGuiSoundSlot *s = findSlotById(id);
		return s != NULL ? (static_cast<unsigned int>(sceSndxInstanceSetCallbackHandler(s->m_instanceHandle, a, b)) >> 31) : 0;
	}

	virtual int setParamB(int id, int a, int b)
	{
		WpGuiSoundSlot *s = findSlotById(id);
		return s != NULL ? (static_cast<unsigned int>(sceSndxInstanceSetMidiCmCallbackRange(s->m_instanceHandle, a, b)) >> 31) : 0;
	}

	virtual int setParamC(int id, int a, int b)
	{
		WpGuiSoundSlot *s = findSlotById(id);
		return s != NULL ? (static_cast<unsigned int>(sceSndxInstanceSetMidiCcCallbackRange(s->m_instanceHandle, a, b)) >> 31) : 0;
	}

	virtual int getBankInfo(int bankId, WpGuiSoundBankInfo *out)
	{
		WpGuiSoundBankEntry *bank = findBankById(bankId);
		if (bank == NULL)
			return 0;
		WpGuiSoundSxdInfo info;
		if (sndxResourceGetInfo(bank->m_resourceHandle, &info) < 0)
			return 0;
		strcpy(out->m_name, info.m_name);
		out->m_flags = info.m_flags;
		out->m_dataSize = info.m_dataSize;
		out->m_resourceHandle = bank->m_resourceHandle;
		return 1;
	}

	virtual int getToneInfos(int bankId, WpGuiSoundToneInfo *out, int maxCount)
	{
		WpGuiSoundBankEntry *bank = findBankById(bankId);
		if (bank == NULL)
			return 0;
		for (int i = 0; i < maxCount; ++i) {
			WpGuiSoundSxdToneInfo info;
			if (sndxResourceGetToneInfo(bank->m_resourceHandle, i, &info) < 0)
				return i;
			strcpy(out[i].m_name, info.m_name);
			out[i].m_isLoop = info.m_isLoop != 0 ? 1 : 0;
			out[i].m_isStream = info.m_isStream != 0 ? 1 : 0;
			out[i].m_attrA = info.m_attrA;
			out[i].m_attrB = info.m_attrB;
		}
		return 1;
	}
};

/* 0x8113c1ba */
WpGuiSoundEngine *wpGuiAudioCreateEngine(WpGuiSoundFileLoaderBase *loader)
{
	typedef char wp_gui_sound_engine_size_check[(sizeof(WpGuiSoundEngineImpl) == 0x2C98) ? 1 : -1];
	(void)sizeof(wp_gui_sound_engine_size_check);
	void *mem = wpGuiSoundAllocMem(sizeof(WpGuiSoundEngineImpl));
	WpGuiSoundEngineImpl *engine = NULL;
	if (mem != NULL)
		engine = new (mem) WpGuiSoundEngineImpl();
	g_guiAudioEngineSingleton = engine;
	engine->init(loader);
	return engine;
}

WpGuiSoundFileLoader::~WpGuiSoundFileLoader()
{
}

void *WpGuiSoundFileLoader::loadFile(const char *path, int *outSize)
{
	return wpBpmFindResource(path, outSize);
}

void WpGuiSoundFileLoader::releaseFile(void *ptr)
{
	wpBpmReleaseResource(ptr);
}

void *wpGuiAudioAlloc(size_t size)
{
	return g_guiAllocator->allocate(size);
}

void wpGuiAudioFree(void *ptr)
{
	g_guiAllocator->deallocate(ptr);
}

__attribute__((noinline)) void wpGuiAudioSetAllocators(WpGuiAudioAllocFn allocFn, WpGuiAudioFreeFn freeFn)
{
	g_guiAudioAllocFn = allocFn;
	g_guiAudioFreeFn = freeFn;
}

__attribute__((noinline)) WpGuiSoundEngine *wpGuiAudioGetEngine()
{
	return g_guiAudioEngineSingleton;
}

int wpGuiAudioInit()
{
	wpGuiAudioSetAllocators(wpGuiAudioAlloc, wpGuiAudioFree);

	void *mem = wpGuiAlloc(sizeof(WpGuiSoundFileLoader), g_guiAllocator);
	WpGuiSoundFileLoader *loader = NULL;
	if (mem != NULL)
		loader = new (mem) WpGuiSoundFileLoader();
	g_guiSoundFileLoader = loader;

	wpGuiAudioCreateEngine(loader);
	g_guiAudioEngine = wpGuiAudioGetEngine();

	g_guiAudioEngine->loadBank("Sound/HalloFace_VoiceData.sxd");
	g_guiAudioEngine->loadBank("Sound/WP_HELLOFACE_SE.sxd");
	g_guiAudioEngine->loadBank("Sound/BGM_InGame2.sxd");

	SceRtcTick tick;
	sceRtcGetCurrentTick(&tick);
	sceSndxSetRandomSeed(static_cast<unsigned int>(tick.tick));

	g_guiBgmHandle = g_guiAudioEngine->play("BGM_InGame2", g_sndBgmInGame2, 1.0f);
	return g_guiBgmHandle;
}

/* 0x8113c424 */
int wpGuiAudioDestroyEngine(int unused)
{
	(void)unused;
	if (g_guiAudioEngineSingleton != NULL) {
		g_guiAudioEngineSingleton->terminate();
		delete g_guiAudioEngineSingleton;
		g_guiAudioEngineSingleton = NULL;
	}
	return 1;
}
