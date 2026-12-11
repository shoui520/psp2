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
