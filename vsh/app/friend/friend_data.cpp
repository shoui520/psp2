/*
 * SceFriend (vs0:app/NPXS10006/eboot.bin): list/profile/request/search/block
 * data singletons, OnlineIdInputField, and search result/profile LRU caches.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <np/np_common.h>
#include <std/new>
#include <std/list>
#include <std/vector>
#include <std/string>
#include <std/string.h>
#include <thread/thread.h>
#include <common/char_encoding.h>
#include "friend_internal.h"
#include "npp2_common.h"

using namespace paf;

char g_pendingOnlineId[17];

FriendTextInputField::FriendTextInputField(int32_t maxLen, int32_t flag)
	: m_maxLen(maxLen),
	  m_len(0),
	  m_flag(flag)
{
	SceSize bytes = static_cast<SceSize>(2 * (maxLen + 1));
	m_buf = new wchar_t[maxLen + 1];
	sce_paf_memset(m_buf, 0, bytes);
}

FriendTextInputField::~FriendTextInputField()
{
	if (m_buf != NULL)
		delete[] m_buf;
}

void FriendTextInputField::SetWide(const wchar_t *text)
{
	sce_paf_memset(m_buf, 0, static_cast<SceSize>(2 * (m_maxLen + 1)));
	if (text != NULL) {
		sce_paf_wcsncpy(m_buf, text, static_cast<SceSize>(m_maxLen));
		m_len = static_cast<int32_t>(sce_paf_wcslen(m_buf));
	} else {
		m_len = 0;
	}
}

void FriendTextInputField::GetUtf8(string &out) const
{
	common::Utf16ToUtf8(m_buf, &out);
}

void FriendTextInputField::SetUtf8(const char *text)
{
	wstring wide;
	common::Utf8ToUtf16(text, &wide);
	SetWide(wide.c_str());
}

bool FriendTextInputField::EqualsWide(const wstring &other) const
{
	return sce_paf_wcsncmp(m_buf, other.c_str(), static_cast<SceSize>(m_len)) == 0;
}

bool OnlineIdInputField::Validate() const
{
	if (m_len == 0 || m_len < 3)
		return false;
	wchar_t first = m_buf[0];
	if ((first < 'a' || first > 'z') && (first < 'A' || first > 'Z'))
		return false;
	for (int32_t i = 0; i < m_len; ++i) {
		wchar_t ch = m_buf[i];
		if ((ch < '0' || ch > '9') &&
		    ch != '-' && ch != '_' &&
		    (ch < 'a' || ch > 'z') &&
		    (ch < 'A' || ch > 'Z')) {
			return false;
		}
	}
	return true;
}

extern "C" {
SceInt32 SceNpCommonPs4_EB1B7375(void *parserCtx, const void *schema,
				 void *callback, void *userData);
}

static FriendSearchResultEntry s_emptySearchEntry;

namespace {

struct SearchJsonSchemaEntry {
	int32_t nodeType;
	const char *keyName;
	int32_t hasChildren;
};

struct SearchJsonSchemaRoot {
	const SearchJsonSchemaEntry *const *levels;
	uint32_t levelCount;
};

static const SearchJsonSchemaEntry s_searchResultLevel0[] = {
	{ 1, NULL, 0 },
	{ 0, NULL, 0 }
};

static const SearchJsonSchemaEntry s_searchResultLevel1[] = {
	{ 1, "searchResults", 1 },
	{ 1, "start", 0 },
	{ 1, "totalResults", 0 },
	{ 0, NULL, 0 }
};

static const SearchJsonSchemaEntry s_searchResultLevel2[] = {
	{ 2, NULL, 0 },
	{ 0, NULL, 0 }
};

static const SearchJsonSchemaEntry s_searchResultLevel3[] = {
	{ 1, "onlineId", 0 },
	{ 1, "onlineIdMatch", 1 },
	{ 0, NULL, 0 }
};

static const SearchJsonSchemaEntry s_searchResultLevel4[] = {
	{ 1, "fromIndex", 0 },
	{ 1, "toIndex", 0 },
	{ 0, NULL, 0 }
};

static const SearchJsonSchemaEntry *const s_searchResultLevels[5] = {
	s_searchResultLevel0,
	s_searchResultLevel1,
	s_searchResultLevel2,
	s_searchResultLevel3,
	s_searchResultLevel4
};

static const SearchJsonSchemaRoot s_searchResultSchema = { s_searchResultLevels, 5U };

static const SearchJsonSchemaEntry s_searchProfileLevel0[] = {
	{ 1, NULL, 0 },
	{ 0, NULL, 0 }
};

static const SearchJsonSchemaEntry s_searchProfileLevel1[] = {
	{ 1, "profiles", 1 },
	{ 0, NULL, 0 }
};

static const SearchJsonSchemaEntry s_searchProfileLevel2[] = {
	{ 2, NULL, 0 },
	{ 0, NULL, 0 }
};

static const SearchJsonSchemaEntry s_searchProfileLevel3[] = {
	{ 1, "npId", 0 },
	{ 1, "avatarUrl", 0 },
	{ 1, "panelBgc", 0 },
	{ 1, "panelUrl", 0 },
	{ 1, "plus", 0 },
	{ 1, "trophySummary", 1 },
	{ 1, "relation", 0 },
	{ 0, NULL, 0 }
};

static const SearchJsonSchemaEntry s_searchProfileLevel4[] = {
	{ 1, "level", 0 },
	{ 0, NULL, 0 }
};

static const SearchJsonSchemaEntry *const s_searchProfileLevels[5] = {
	s_searchProfileLevel0,
	s_searchProfileLevel1,
	s_searchProfileLevel2,
	s_searchProfileLevel3,
	s_searchProfileLevel4
};

static const SearchJsonSchemaRoot s_searchProfileSchema = { s_searchProfileLevels, 5U };

static int SearchResultJsonCallbackThunk(int eventType, int tokenKind, int depth,
					 uint32_t keyIndex, int arrayIndex,
					 void *val, int reserved, void *userData)
{
	(void)reserved;
	return static_cast<FriendSearchResultPage *>(userData)->HandleJsonEvent(
		eventType, tokenKind, depth, keyIndex, arrayIndex,
		static_cast<const JsonTokenValue *>(val));
}

static int SearchProfileJsonCallbackThunk(int eventType, int tokenKind, int depth,
					  uint32_t keyIndex, int arrayIndex,
					  void *val, int reserved, void *userData)
{
	(void)reserved;
	return static_cast<FriendSearchProfilePage *>(userData)->HandleJsonEvent(
		eventType, tokenKind, depth, keyIndex, arrayIndex,
		static_cast<const JsonTokenValue *>(val));
}

} // namespace

int32_t FriendSearchResultPage::HandleJsonEvent(int eventType, int tokenKind, int depth,
						uint32_t keyIndex, int arrayIndex,
						const JsonTokenValue *val)
{
	(void)eventType;
	if (tokenKind == 1) {
		if (depth == 2) {
			FriendSearchResultEntry entry;
			m_items.push_back(entry);
		}
	} else if (tokenKind == 6 && val != NULL) {
		if (arrayIndex >= 0)
			--depth;
		switch (depth) {
		case 1:
			if (keyIndex == 1u)
				ParseJsonInt(val, &m_start);
			else if (keyIndex == 2u)
				ParseJsonInt(val, &m_total);
			break;
		case 3:
			if (keyIndex == 0u) {
				string idStr;
				ParseJsonString(val, &idStr);
				sce_paf_strncpy(
					m_items[m_items.size() - 1].m_npId.handle.data,
					idStr.c_str(), 16u);
			}
			break;
		case 4:
			if (keyIndex == 0u)
				ParseJsonInt(val, &m_items[m_items.size() - 1].m_matchFromIndex);
			else if (keyIndex == 1u)
				ParseJsonInt(val, &m_items[m_items.size() - 1].m_matchToIndex);
			break;
		default:
			break;
		}
	}
	return 0;
}

void FriendSearchResultPage::Clear()
{
	m_items.clear();
	m_start = -1;
	m_total = -1;
	if (m_fetchCallback != NULL) {
		delete m_fetchCallback;
		m_fetchCallback = NULL;
	}
}

int32_t FriendSearchResultPage::InitJsonParser(void *parserCtx, uint32_t reserveCount)
{
	int32_t ret = SceNpCommonPs4_EB1B7375(
		parserCtx, &s_searchResultSchema, SearchResultJsonCallbackThunk, this);
	if (ret >= 0) {
		Clear();
		if (m_items.capacity() < reserveCount)
			m_items.reserve(reserveCount);
	}
	return ret;
}

void FriendSearchResultPage::AddExactResult(const FriendUserProfile *profile)
{
	Clear();
	if (profile == NULL) {
		m_start = 0;
		m_total = 0;
		return;
	}
	FriendSearchResultEntry entry;
	m_items.push_back(entry);
	FriendSearchResultEntry &dst = m_items[m_items.size() - 1];
	string idStr(profile->m_npId.handle.data);
	sce_paf_strncpy(dst.m_npId.handle.data, idStr.c_str(), 16u);
	dst.m_matchFromIndex = 0;
	dst.m_matchToIndex = static_cast<int32_t>(sce_paf_strlen(profile->m_npId.handle.data));
	m_start = 0;
	m_total = 1;
}

void FriendSearchResultPage::PadResults(int32_t limit)
{
	int32_t remain = m_total - m_start;
	if (limit < remain)
		remain = limit;
	for (int32_t i = static_cast<int32_t>(m_items.size()); i < remain; ++i) {
		FriendSearchResultEntry entry;
		m_items.push_back(entry);
		string blank(" ");
		sce_paf_strncpy(m_items[m_items.size() - 1].m_npId.handle.data,
				blank.c_str(), 16u);
	}
}

FriendSearchResultList::FriendSearchResultList()
	: m_mutex("SceFriendSearchResultList", 0),
	  m_pages(),
	  m_activePage(NULL),
	  m_total(-1),
	  m_firstTotal(-1)
{
	for (int i = 0; i < 3; ++i)
		m_pages.push_back(new FriendSearchResultPage());
}

FriendSearchResultList::~FriendSearchResultList()
{
	for (list<FriendSearchResultPage *>::iterator it = m_pages.begin();
	     it != m_pages.end(); ++it) {
		delete *it;
	}
	if (m_activePage != NULL)
		delete m_activePage;
}

void FriendSearchResultList::Clear()
{
	m_mutex.Lock();
	for (list<FriendSearchResultPage *>::iterator it = m_pages.begin();
	     it != m_pages.end(); ++it) {
		(*it)->Clear();
	}
	m_total = -1;
	m_firstTotal = -1;
	m_mutex.Unlock();
}

int32_t FriendSearchResultList::BeginFetch()
{
	m_mutex.Lock();
	if (m_activePage != NULL) {
		m_mutex.Unlock();
		return kFriendErrNotFound;
	}
	m_activePage = m_pages.back();
	m_pages.pop_back();
	m_mutex.Unlock();
	return 0;
}

void FriendSearchResultList::FinishFetch(int32_t result)
{
	m_mutex.Lock();
	if (m_activePage != NULL) {
		if (result < 0) {
			m_activePage->Clear();
			m_pages.push_back(m_activePage);
		} else {
			m_total = m_activePage->m_total;
			if (m_firstTotal < 0)
				m_firstTotal = m_total;
			if (m_activePage->m_items.size() == 0) {
				m_activePage->Clear();
				m_pages.push_back(m_activePage);
			} else {
				m_pages.push_front(m_activePage);
			}
		}
		m_activePage = NULL;
	}
	m_mutex.Unlock();
}

const FriendSearchResultEntry &FriendSearchResultList::GetAt(int32_t index)
{
	m_mutex.Lock();
	if (m_total >= 0) {
		for (list<FriendSearchResultPage *>::iterator it = m_pages.begin();
		     it != m_pages.end(); ++it) {
			FriendSearchResultPage *page = *it;
			if (page->m_start >= 0 &&
			    index >= page->m_start &&
			    index < page->m_start + static_cast<int32_t>(page->m_items.size())) {
				const FriendSearchResultEntry &entry =
					page->m_items[index - page->m_start];
				m_pages.erase(it);
				m_pages.push_front(page);
				m_mutex.Unlock();
				return entry;
			}
		}
	}
	m_mutex.Unlock();
	return s_emptySearchEntry;
}

FriendSearchProfileList::FriendSearchProfileList()
	: m_mutex("SceFriendSearchProfileList", 0),
	  m_pages(),
	  m_activePage(NULL)
{
	for (int i = 0; i < 3; ++i)
		m_pages.push_back(new FriendSearchProfilePage());
}

FriendSearchProfileList::~FriendSearchProfileList()
{
	for (list<FriendSearchProfilePage *>::iterator it = m_pages.begin();
	     it != m_pages.end(); ++it) {
		delete *it;
	}
	if (m_activePage != NULL)
		delete m_activePage;
}

static FriendSearchUserProfile s_emptySearchProfile;

void FriendSearchProfilePage::Clear()
{
	m_items.clear();
	m_start = -1;
	if (m_scratchProfile != NULL) {
		delete m_scratchProfile;
		m_scratchProfile = NULL;
	}
}

int32_t FriendSearchProfilePage::HandleJsonEvent(int eventType, int tokenKind, int depth,
						 uint32_t keyIndex, int arrayIndex,
						 const JsonTokenValue *val)
{
	(void)eventType;
	if (tokenKind == 1) {
		if (depth == 0)
			m_scratchProfile = new FriendSearchUserProfile();
	} else if (tokenKind == 2) {
		if (depth == 0) {
			if (m_scratchProfile != NULL) {
				delete m_scratchProfile;
				m_scratchProfile = NULL;
			}
		} else if (depth == 2) {
			for (int32_t i = 0; i < static_cast<int32_t>(m_items.size()); ++i) {
				if (sce_paf_strcmp(m_items[i].m_npId.handle.data,
						   m_scratchProfile->m_npId.handle.data) == 0) {
					FriendUserProfile &dst = m_items[i];
					dst.m_relation = m_scratchProfile->m_relation;
					sce_paf_memcpy(&dst.m_npId, &m_scratchProfile->m_npId, sizeof(SceNpId));
					dst.m_avatarUrl.assign(m_scratchProfile->m_avatarUrl);
					dst.m_panelBgColor = m_scratchProfile->m_panelBgColor;
					dst.m_panelUrl.assign(m_scratchProfile->m_panelUrl);
					dst.m_trophyLevel = m_scratchProfile->m_trophyLevel;
					dst.m_isPlus = m_scratchProfile->m_isPlus;
				}
			}
			m_scratchProfile->Reset();
		}
	} else if (tokenKind == 6 && val != NULL) {
		if (arrayIndex >= 0)
			--depth;
		if (depth == 3) {
			switch (keyIndex) {
			case 0u:
				ParseJsonNpId(val, &m_scratchProfile->m_npId);
				break;
			case 1u:
				ParseJsonString(val, &m_scratchProfile->m_avatarUrl);
				break;
			case 2u:
				ParseJsonHexColor(val, &m_scratchProfile->m_panelBgColor);
				break;
			case 3u:
				ParseJsonString(val, &m_scratchProfile->m_panelUrl);
				break;
			case 4u: {
				int32_t plusVal = 0;
				ParseJsonInt(val, &plusVal);
				m_scratchProfile->m_isPlus = (plusVal == 1);
				break;
			}
			case 6u: {
				string relStr;
				ParseJsonString(val, &relStr);
				m_scratchProfile->SetRelationFromString(relStr);
				break;
			}
			default:
				break;
			}
		} else if (depth == 4 && keyIndex == 0u) {
			int32_t levelVal = 0;
			ParseJsonInt(val, &levelVal);
			m_scratchProfile->SetTrophyLevel(levelVal);
		}
	}
	return 0;
}

int32_t FriendSearchProfilePage::InitJsonParser(void *parserCtx)
{
	return SceNpCommonPs4_EB1B7375(
		parserCtx, &s_searchProfileSchema, SearchProfileJsonCallbackThunk, this);
}

void FriendSearchProfilePage::Init(FriendSearchResultList *results, int32_t start, int32_t count)
{
	Clear();
	m_start = start;
	m_items.resize(static_cast<size_t>(count));
	for (int32_t i = 0; i < count; ++i)
		sce_paf_memcpy(&m_items[i].m_npId, &results->GetAt(start + i).m_npId, sizeof(SceNpId));
}

FriendUserProfile *FriendSearchProfilePage::GetAt(int32_t index)
{
	if (m_start >= 0 && index >= m_start &&
	    index < m_start + static_cast<int32_t>(m_items.size())) {
		return &m_items[index - m_start];
	}
	return NULL;
}

void FriendSearchProfileList::Clear()
{
	m_mutex.Lock();
	for (list<FriendSearchProfilePage *>::iterator it = m_pages.begin();
	     it != m_pages.end(); ++it) {
		(*it)->Clear();
	}
	m_mutex.Unlock();
}

int32_t FriendSearchProfileList::BeginFetch()
{
	m_mutex.Lock();
	if (m_activePage != NULL) {
		m_mutex.Unlock();
		return kFriendErrNotFound;
	}
	m_activePage = m_pages.back();
	m_pages.pop_back();
	m_mutex.Unlock();
	return 0;
}

void FriendSearchProfileList::EndFetch(int32_t result)
{
	m_mutex.Lock();
	if (m_activePage != NULL) {
		if (result < 0) {
			m_activePage->Clear();
			m_pages.push_back(m_activePage);
		} else {
			m_pages.push_front(m_activePage);
		}
		m_activePage = NULL;
	}
	m_mutex.Unlock();
}

void FriendSearchProfileList::InvalidateAt(int32_t index)
{
	m_mutex.Lock();
	for (list<FriendSearchProfilePage *>::iterator it = m_pages.begin();
	     it != m_pages.end();) {
		FriendSearchProfilePage *page = *it;
		if (page->GetAt(index) != NULL) {
			it = m_pages.erase(it);
			page->Clear();
			m_pages.push_back(page);
		} else {
			++it;
		}
	}
	m_mutex.Unlock();
}

FriendUserProfile &FriendSearchProfileList::GetAt(int32_t index)
{
	m_mutex.Lock();
	for (list<FriendSearchProfilePage *>::iterator it = m_pages.begin();
	     it != m_pages.end(); ++it) {
		FriendSearchProfilePage *page = *it;
		FriendUserProfile *prof = page->GetAt(index);
		if (prof != NULL) {
			m_pages.erase(it);
			m_pages.push_front(page);
			m_mutex.Unlock();
			return *prof;
		}
	}
	m_mutex.Unlock();
	return s_emptySearchProfile;
}

int32_t FriendBlockListData::SelectIndex(int32_t index)
{
	if (m_cache.GetProfileAt(index).m_relation == FRIEND_RELATION_NONE)
		return kFriendErrNotReady;
	m_selectedIndex = index;
	return 0;
}

const FriendUserProfile &FriendBlockListData::GetSelected()
{
	return m_cache.GetProfileAt(m_selectedIndex);
}

int32_t FriendListData::SelectIndex(int32_t index)
{
	const FriendUserProfile &prof = (index >= 0) ? m_cache.GetProfileAt(index) : m_self;
	if (prof.m_relation == FRIEND_RELATION_NONE)
		return kFriendErrNotReady;
	m_selectedIndex = index;
	return 0;
}

const FriendUserProfile &FriendListData::GetSelected()
{
	if (m_selectedIndex >= 0)
		return m_cache.GetProfileAt(m_selectedIndex);
	return m_self;
}

void FriendProfileTargetData::SetNpId(const SceNpId *npId)
{
	sce_paf_memcpy(&m_npId, npId, sizeof(m_npId));
}

int32_t FriendReqListData::SelectIndex(int32_t tab, int32_t index)
{
	if (m_caches[tab].GetProfileAt(index).m_relation == FRIEND_RELATION_NONE)
		return kFriendErrNotReady;
	m_tab = tab;
	m_selectedIndex = index;
	return 0;
}

void FriendReqListData::Clear()
{
	m_selectedIndex = -1;
	m_caches[0].ClearAll();
	m_caches[1].ClearAll();
}

const FriendUserProfile &FriendReqListData::GetSelected()
{
	return m_caches[m_tab].GetProfileAt(m_selectedIndex);
}

void FriendSearchListData::Clear()
{
	m_results.Clear();
	m_profiles.Clear();
}

void FriendSearchListData::Reset()
{
	m_selectedIndex = -1;
	Clear();
}

int32_t FriendSearchListData::SelectIndex(int32_t index)
{
	const FriendSearchResultEntry &entry = m_results.GetAt(index);
	if (entry.m_npId.handle.data[0] == '\0' || entry.m_npId.handle.data[0] == ' ')
		return kFriendErrNotReady;
	m_selectedIndex = index;
	return 0;
}

const SceNpId *FriendSearchListData::GetSelectedNpId()
{
	const FriendSearchResultEntry &entry = m_results.GetAt(m_selectedIndex);
	if (entry.m_npId.handle.data[0] != '\0')
		return &entry.m_npId;
	return NULL;
}

FriendBlockListData *g_blockData = NULL;
FriendListData *g_listData = NULL;
FriendProfileTargetData *g_targetData = NULL;
FriendReqListData *g_reqData = NULL;
FriendSearchListData *g_searchData = NULL;

void FriendBlockListDataCreate(void)
{
	if (g_blockData == NULL)
		g_blockData = new FriendBlockListData();
}

void FriendBlockListDataDestroy(void)
{
	if (g_blockData != NULL) {
		delete g_blockData;
		g_blockData = NULL;
	}
}

void FriendListDataEnvInit(void)
{
}

void FriendListDataCreate(void)
{
	if (g_listData == NULL)
		g_listData = new FriendListData();
}

void FriendListDataDestroy(void)
{
	if (g_listData != NULL) {
		delete g_listData;
		g_listData = NULL;
	}
}

void FriendProfileTargetCreate(void)
{
	if (g_targetData == NULL)
		g_targetData = new FriendProfileTargetData();
}

void FriendProfileTargetDestroy(void)
{
	if (g_targetData != NULL) {
		delete g_targetData;
		g_targetData = NULL;
	}
}

void FriendReqListDataCreate(void)
{
	if (g_reqData == NULL)
		g_reqData = new FriendReqListData();
}

void FriendReqListDataDestroy(void)
{
	if (g_reqData != NULL) {
		delete g_reqData;
		g_reqData = NULL;
	}
}

void FriendSearchListDataCreate(void)
{
	if (g_searchData == NULL)
		g_searchData = new FriendSearchListData();
}

void FriendSearchListDataDestroy(void)
{
	if (g_searchData != NULL) {
		delete g_searchData;
		g_searchData = NULL;
	}
}

void FriendDataDestroyAll(void)
{
	FriendProfileTargetDestroy();
	FriendListDataDestroy();
	FriendSearchListDataDestroy();
	FriendBlockListDataDestroy();
	FriendReqListDataDestroy();
}
