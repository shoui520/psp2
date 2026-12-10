/*
 * BECore's stream-kind table and the stream-kind hooks.
 */
#include "be_stream_kind.h"

bool (*g_beIsSourceStreamKind)(int kind) = beIsSourceStreamKind;
bool (*g_beIsDemuxStreamKind)(int kind) = beIsDemuxStreamKind;
bool (*g_beIsKnownStreamKind)(int kind) = beIsKnownStreamKind;
BeStreamKindTable *g_beStreamKindTable;

bool BeStreamKindTable::IsKindOfCategory(int kind, int category)
{
	bool result = false;
	BeStreamKindInfo *info = m_kinds.Get(kind);

	if (info != 0 && info->m_category == category)
		result = true;
	return result;
}

int BeStreamKindTable::GetKind(int kind)
{
	int result = 0;
	BeStreamKindInfo *info = m_kinds.Get(kind);

	if (info != 0)
		result = info->m_kind;
	return result;
}

bool beIsSourceStreamKind(int kind)
{
	if (g_beStreamKindTable == 0)
		return false;
	return g_beStreamKindTable->IsKindOfCategory(kind, BE_STREAM_KIND_CATEGORY_SOURCE);
}

bool beIsDemuxStreamKind(int kind)
{
	if (g_beStreamKindTable == 0)
		return false;
	return g_beStreamKindTable->IsKindOfCategory(kind, BE_STREAM_KIND_CATEGORY_DEMUX);
}

bool beIsKnownStreamKind(int kind)
{
	bool result = false;

	if (g_beStreamKindTable != 0 && g_beStreamKindTable->GetKind(kind) != 0)
		result = true;
	return result;
}

uint32_t beStreamKindHash(const int &kind)
{
	return kind & 0xF;
}
