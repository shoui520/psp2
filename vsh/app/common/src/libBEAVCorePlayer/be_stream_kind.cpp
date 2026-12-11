/*
 * BECore's stream-kind table and the stream-kind hooks.
 */
#include "be_object_manager.h"
#include "be_stream_kind.h"

bool (*g_beIsSourceStreamKind)(int kind) = beIsSourceStreamKind;
bool (*g_beIsDemuxStreamKind)(int kind) = beIsDemuxStreamKind;
bool (*g_beIsKnownStreamKind)(int kind) = beIsKnownStreamKind;
BeStreamKindTable *g_beStreamKindTable;
SceUChar8 g_beStreamKindTableIsShared;

BeStreamKindTable::~BeStreamKindTable()
{
	if (g_beObjectManager != 0)
		g_beObjectManager->Unregister(m_interfaceKind);
	m_kinds.Term(true);
}

BeStreamKindTable::BeStreamKindTable()
{
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
	m_kinds.Init(BE_STREAM_KIND_BUCKETS, beStreamKindHash, DeleteInfo);
	m_interfaceKind = BE_STREAM_KIND_TABLE_KIND;
	if (g_beObjectManager != 0)
		g_beObjectManager->Register(BE_STREAM_KIND_TABLE_KIND, this);
}

bool beStreamKindTableCreate(void)
{
	if (g_beObjectManager != 0) {
		g_beStreamKindTable = static_cast<BeStreamKindTable *>(
			g_beObjectManager->Find(BE_STREAM_KIND_TABLE_KIND));
		if (g_beStreamKindTable == 0)
			g_beStreamKindTable = new BeStreamKindTable;
		if (g_beStreamKindTable != 0)
			g_beStreamKindTableIsShared = g_beObjectManagerIsHost;
	} else if (g_beStreamKindTable == 0) {
		g_beStreamKindTable = new BeStreamKindTable;
		if (g_beStreamKindTable != 0)
			g_beStreamKindTableIsShared = 0;
	}
	return g_beStreamKindTable != 0;
}

bool beStreamKindTableDestroy(void)
{
	if (g_beObjectManager == 0 || !g_beObjectManagerIsHost) {
		if (g_beStreamKindTable != 0 && !g_beStreamKindTableIsShared) {
			delete g_beStreamKindTable;
			g_beStreamKindTable = 0;
		} else {
			g_beStreamKindTable = 0;
		}
	} else {
		g_beStreamKindTable = 0;
	}
	g_beStreamKindTableIsShared = 0;
	return true;
}

bool BeStreamKindTable::Register(int kind, int mappedKind, int category)
{
	bool result = false;
	BeStreamKindInfo *info = m_kinds.Get(kind);

	if (info != 0) {
		info->m_kind = mappedKind;
		info->m_category = category;
		return true;
	}
	info = new BeStreamKindInfo;
	if (info != 0) {
		info->m_kind = mappedKind;
		info->m_category = category;
		result = m_kinds.Put(kind, info);
		if (!result && info != 0)
			delete info;
	}
	return result;
}

bool BeStreamKindTable::Unregister(int kind)
{
	bool result = false;

	if (m_kinds.Get(kind) != 0)
		result = m_kinds.Remove(kind, true);
	return result;
}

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
