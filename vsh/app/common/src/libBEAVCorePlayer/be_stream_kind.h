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
#include "be_hash_map.h"

#define BE_STREAM_KIND_TABLE_KIND	1000999

/* The categories the table files stream kinds under. */
#define BE_STREAM_KIND_CATEGORY_SOURCE		0
#define BE_STREAM_KIND_CATEGORY_DEMUX		10000

#define BE_STREAM_KIND_BUCKETS		16

/* A stream kind the table knows: the kind it stands for and its category. */
class BeStreamKindInfo : public BeNamedObject {
public:
	BeStreamKindInfo()
	{
		m_kind = 0;
		m_category = 0;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	int m_kind;
	int m_category;
};

class BeStreamKindTable : public BeNamedObject {
public:
	virtual ~BeStreamKindTable();
	BeStreamKindTable();

	static int GetVersion()
	{
		return 1;
	}

	static bool IsKindOf(int kind)
	{
		return kind == BE_STREAM_KIND_TABLE_KIND;
	}

	virtual bool GetInterface(BeInterface *iface)
	{
		if (this == 0 || iface == 0)
			return false;
		iface->object = this;
		iface->kind = BE_STREAM_KIND_TABLE_KIND;
		iface->getVersion = GetVersion;
		iface->isKindOf = IsKindOf;
		return true;
	}

	/* Files kind as standing for mappedKind under category, or refiles it when it is known. */
	bool Register(int kind, int mappedKind, int category);
	bool Unregister(int kind);
	/* Whether kind is known and filed under category. */
	bool IsKindOfCategory(int kind, int category);
	/* The kind a known kind stands for, otherwise 0. */
	int GetKind(int kind);

	static void DeleteInfo(BeStreamKindInfo *info)
	{
		delete info;
	}

	int m_interfaceKind;
	BeHashMap<int, BeStreamKindInfo *> m_kinds;
};

/* The shared table, 0 until the player creates it. */
extern BeStreamKindTable *g_beStreamKindTable;
/* Whether the table is the host's (the library then leaves it alone). */
extern SceUChar8 g_beStreamKindTableIsShared;

/* Takes the host's table from the object manager, otherwise makes the library's own. */
bool beStreamKindTableCreate(void);
bool beStreamKindTableDestroy(void);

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

/* Whether kind is a demultiplexer's stream kind: BECore's own or one the hook knows. */
static inline bool beStreamKindIsDemux(int kind)
{
	switch (kind) {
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
		return true;
	default:
		break;
	}
	return g_beIsDemuxStreamKind != 0 && g_beIsDemuxStreamKind(kind);
}

/* Whether kind is a source's stream kind: BECore's own or one the hook knows. */
static inline bool beStreamKindIsSource(int kind)
{
	switch (kind) {
	case 1:
	case 2:
	case 3:
	case 4:
		return true;
	default:
		break;
	}
	return g_beIsSourceStreamKind != 0 && g_beIsSourceStreamKind(kind);
}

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
