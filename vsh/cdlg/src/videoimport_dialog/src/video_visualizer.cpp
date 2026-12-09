/*
 * SceVideoImportDialogPlugin: video_visualizer.cpp
 * VideoItemVisualizer, VideoListVisualizer, factories, thumbnail jobs,
 * count query jobs, and search keyword highlighting helpers.
 */
#include "video_visualizer.h"
#include "video_cell_source.h"
#include "dbutil/collator.h"
#include <std/stdio.h>
#include <std/string.h>
#include <common/string_util.h>
#include <datetime/datetime.h>
#include <graphics/drawobj/text_obj.h>
#include <widget/w_busyindicator.h>
#include <widget/w_image_button.h>
#include <widget/w_plane.h>
#include <widget/w_text.h>

extern "C" SceInt32 vshRtcGetCurrentSecureTick(paf::rtc::Tick *tick);

namespace videoimport {

typedef SceInt32 (*CreateThumbHookFunc)(SceInt64 mrid,
					paf::graph::SurfacePool *surfacePool,
					paf::intrusive_ptr<paf::graph::Surface> *outSurf,
					paf::string *outPath,
					SceInt32 *outSize,
					SceInt32 flagA,
					SceInt32 flagB,
					SceInt32 flagC);
typedef void (*CreateThumbNotifyFunc)();
typedef void (*MgvThumbHookFunc)(paf::wstring *path,
				 paf::memory::HeapAllocator *decodeHeap,
				 paf::graph::SurfacePool *surfacePool,
				 paf::intrusive_ptr<paf::graph::Surface> *outSurf,
				 double *timeout,
				 SceInt32 *size);

/* Global configuration & optional videoplayer hooks (NULL in videoimport). */
CreateThumbHookFunc g_createThumbRunHook = NULL;
CreateThumbNotifyFunc g_createThumbCancelHook = NULL;
CreateThumbNotifyFunc g_createThumbFinishHook = NULL;
MgvThumbHookFunc g_mgvThumbHook = NULL;

SceInt32 g_collatorLang = -1;
SceInt32 g_parentalLevel = 11;
SceInt32 g_dateFormat = 0;
double g_thumbTimeout = 0.0;
paf::wstring g_searchKeyword(L"");

namespace {

static const char kVideoItemVisualizerTypeName[] = "video_item_visualizer";
static const char kVideoListVisualizerTypeName[] = "video_list_visualizer";

static const paf::math::v4 kVideoItemCellSize(90.0f, 90.0f, 90.0f, 90.0f);
static const paf::math::v4 kVideoListCellSize(80.0f, 80.0f, 80.0f, 80.0f);

static const SceInt32 kTitleSubstrLimit = 256;
static const SceUInt32 kMaxIconPathLen = 260;

static paf::string FormatInt32Str(SceInt32 value)
{
	char buf[64];
	sce_paf_snprintf(buf, sizeof(buf), "%i", value);
	return paf::string(buf);
}

static paf::string FormatInt64Str(SceInt64 value)
{
	char buf[64];
	sce_paf_snprintf(buf, sizeof(buf), "%lld", value);
	return paf::string(buf);
}

static inline paf::string GetPluginStringUtf8(paf::Plugin *plugin, const char *msgId)
{
	const wchar_t *wide = plugin->GetString(paf::IDParam(msgId));
	paf::wstring wideStr(wide != NULL ? wide : L"");
	paf::string utf8;
	paf::common::Utf16ToUtf8(wideStr, &utf8);
	return utf8;
}

static paf::graph::TextObj *GetTextObj(paf::ui::Widget *widget, SceInt32 index)
{
	paf::graph::DrawObj *obj = widget->GetDrawObj(index);
	if (obj != NULL && obj->IsInherit(paf::graph::TextObj::DrawObjType()))
		return static_cast<paf::graph::TextObj *>(obj);
	return NULL;
}

static paf::graph::PlaneObj *GetPlaneObj(paf::ui::Widget *widget, SceInt32 index)
{
	paf::graph::DrawObj *obj = widget->GetDrawObj(index);
	if (obj != NULL && obj->IsInherit(paf::graph::PlaneObj::DrawObjType()))
		return static_cast<paf::graph::PlaneObj *>(obj);
	return NULL;
}

static inline paf::ui::Text *FindChildText(paf::ui::Widget *parent, const char *childId)
{
	paf::ui::Widget *child = parent->FindChild(paf::IDParam(childId), 0);
	if (child != NULL && child->IsInherit(paf::ui::Text::TypeName()))
		return static_cast<paf::ui::Text *>(child);
	return NULL;
}

static inline paf::ui::ImageButton *FindChildImageButton(paf::ui::Widget *parent,
						  const char *childId,
						  SceUInt32 flags)
{
	paf::ui::Widget *child = parent->FindChild(paf::IDParam(childId), flags);
	if (child != NULL && child->IsInherit(paf::ui::ImageButton::TypeName()))
		return static_cast<paf::ui::ImageButton *>(child);
	return NULL;
}

static inline paf::ui::BusyIndicator *FindChildBusyIndicator(paf::ui::Widget *parent,
						      const char *childId)
{
	paf::ui::Widget *child = parent->FindChild(paf::IDParam(childId), 0);
	if (child != NULL && child->IsInherit(paf::ui::BusyIndicator::TypeName()))
		return static_cast<paf::ui::BusyIndicator *>(child);
	return NULL;
}

static SceInt32 GetSortKeySize(SceInt32 lang, const char *str, SceInt32 len)
{
	SceInt32 outSize = 0;
	Collator *collator = CreateCollator(lang);
	if (collator != NULL) {
		collator->SetAttribute(COLLATOR_ATTR_IGNORE_ARTICLES, false);
		collator->SetAttribute(COLLATOR_ATTR_NUMERIC, false);
		collator->GetSortKey(str, len, NULL, 0, &outSize);
		DestroyCollator(collator);
	}
	return outSize;
}

static void FillSortKey(SceInt32 lang, const char *str, SceInt32 len,
			SceUInt8 *dst, SceInt32 size)
{
	Collator *collator = CreateCollator(lang);
	if (collator == NULL)
		return;
	SceInt32 written = 0;
	collator->SetAttribute(COLLATOR_ATTR_IGNORE_ARTICLES, false);
	collator->SetAttribute(COLLATOR_ATTR_NUMERIC, false);
	SceUInt8 *tmp = static_cast<SceUInt8 *>(sce_paf_malloc(size));
	if (tmp != NULL) {
		if (collator->GetSortKey(str, len, tmp, size, &written) == 0)
			sce_paf_memcpy(dst, tmp, size);
		sce_paf_free(tmp);
	}
	DestroyCollator(collator);
}

static __attribute__((always_inline)) inline void HighlightSearchKeywords(paf::graph::TextObj *textObj,
				    const paf::string &titleUtf8,
				    const paf::vector<paf::wstring> &tokens)
{
	if (textObj == NULL)
		return;

	textObj->SetStyleAttribute(paf::graph::TextStyleAttribute_Point, 0, 0, 28.0f);

	paf::wstring titleWide;
	paf::common::Utf8ToUtf16(titleUtf8, &titleWide, 0);
	SceInt32 lang = g_collatorLang;

	if (tokens.empty()) {
		paf::math::v4 white(1.0f, 1.0f, 1.0f, 1.0f);
		textObj->SetStyleAttribute(paf::graph::TextStyleAttribute_Color,
					   0, (uint32_t)titleWide.size(), white);
		return;
	}

	paf::math::v4 dimmed(1.0f, 1.0f, 1.0f, 0.5f);
	textObj->SetStyleAttribute(paf::graph::TextStyleAttribute_Color,
				   0, (uint32_t)titleWide.size(), dimmed);
	textObj->SetStyleAttribute(paf::graph::TextStyleAttribute_Shadow,
				   0, (uint32_t)titleWide.size(), true);

	for (SceSize i = 0; i < tokens.size(); ++i) {
		if (tokens[i].empty())
			continue;

		paf::string titleNormUtf8;
		paf::common::Utf16ToUtf8(titleWide, &titleNormUtf8);
		SceInt32 titleKeySize = GetSortKeySize(lang, titleNormUtf8.c_str(),
						       (SceInt32)titleNormUtf8.size());
		SceUInt8 *titleKey = NULL;
		if (titleKeySize > 0) {
			titleKey = static_cast<SceUInt8 *>(sce_paf_malloc(titleKeySize));
			sce_paf_memset(titleKey, 0, titleKeySize);
			FillSortKey(lang, titleNormUtf8.c_str(), (SceInt32)titleNormUtf8.size(),
				    titleKey, titleKeySize);
		}

		paf::string tokenUtf8;
		paf::common::Utf16ToUtf8(tokens[i], &tokenUtf8);
		SceInt32 tokenKeySize = GetSortKeySize(lang, tokenUtf8.c_str(),
						       (SceInt32)tokenUtf8.size());
		SceUInt8 *tokenKey = NULL;
		if (tokenKeySize > 0) {
			tokenKey = static_cast<SceUInt8 *>(sce_paf_malloc(tokenKeySize));
			FillSortKey(lang, tokenUtf8.c_str(), (SceInt32)tokenUtf8.size(),
				    tokenKey, tokenKeySize);
		}

		SceInt32 remaining = titleKeySize;
		SceInt32 charCount = titleKeySize / 5;
		if (titleKey != NULL && tokenKey != NULL && charCount > 0) {
			for (SceInt32 ch = 0; ch < charCount && remaining >= tokenKeySize;
			     ++ch, remaining -= 5) {
				if (sce_paf_memcmp(titleKey + ch * 5, tokenKey, tokenKeySize) == 0) {
					paf::math::v4 bright(1.0f, 1.0f, 1.0f, 1.0f);
					textObj->SetStyleAttribute(
						paf::graph::TextStyleAttribute_Color,
						(uint32_t)ch, (uint32_t)tokens[i].size(), bright);
					break;
				}
			}
		}

		sce_paf_free(titleKey);
		sce_paf_free(tokenKey);
	}
}

/* Async job requesting thumbnail generation via optional videoplayer hooks (88 bytes). */
class CreateThumbnailJob : public paf::common::SlotJobItem {
public:
	typedef SceInt32 (*FinishCallback)(paf::intrusive_ptr<paf::graph::Surface> surf,
					   paf::string iconPath,
					   SceInt32 iconSize,
					   SceInt32 result,
					   void *userdata);

	__attribute__((noinline))
	CreateThumbnailJob(const CreateThumbnailParam &param,
			   void *userdata,
			   FinishCallback finishCb)
		: paf::common::SlotJobItem("CreateThumbnailJob", NULL),
		  m_param(param),
		  m_userdata(userdata),
		  m_finishCb(finishCb),
		  m_surface(),
		  m_iconPath(),
		  m_iconSize(0)
	{
	}

	virtual ~CreateThumbnailJob() {}

	virtual int Run()
	{
		if (IsCanceled()) {
			if (g_createThumbCancelHook != NULL)
				g_createThumbCancelHook();
			return 1;
		}
		if (g_createThumbRunHook != NULL &&
		    g_createThumbRunHook(m_param.mrid, m_param.surfacePool,
					 &m_surface, &m_iconPath, &m_iconSize,
					 0, 1, 1) == 0) {
			return 0;
		}
		return 1;
	}

	virtual void Finish(int result)
	{
		if (!IsCanceled() && m_finishCb != NULL)
			m_finishCb(m_surface, m_iconPath, m_iconSize, result, m_userdata);
		if (g_createThumbFinishHook != NULL)
			g_createThumbFinishHook();
	}

	CreateThumbnailParam m_param;
	void *m_userdata;
	FinishCallback m_finishCb;
	paf::intrusive_ptr<paf::graph::Surface> m_surface;
	paf::string m_iconPath;
	SceInt32 m_iconSize;
};

/* Async job decoding MGV protected thumbnails via optional videoplayer hook (88 bytes). */
class MgvThumbnailJob : public paf::common::SlotJobItem {
public:
	typedef SceInt32 (*FinishCallback)(paf::intrusive_ptr<paf::graph::Surface> surf,
					   void *userdata,
					   SceInt32 result);

	__attribute__((noinline))
	MgvThumbnailJob(const MgvThumbnailParam &param,
			void *userdata,
			FinishCallback finishCb)
		: paf::common::SlotJobItem("MgvThumbnailJob", NULL),
		  m_param(param),
		  m_userdata(userdata),
		  m_finishCb(finishCb),
		  m_surface()
	{
	}

	virtual ~MgvThumbnailJob() {}

	__attribute__((noinline))
	SceInt32 DecodeThumbnail()
	{
		if (g_mgvThumbHook == NULL)
			return 1;
		m_surface.clear();
		g_mgvThumbHook(&m_param.path, m_param.decodeHeap, m_param.surfacePool,
			       &m_surface, &m_param.timeout, &m_param.width);
		return (m_surface.get() == NULL) ? 1 : 0;
	}

	virtual int Run()
	{
		return DecodeThumbnail();
	}

	virtual void Finish(int result)
	{
		if (!IsCanceled() && m_finishCb != NULL)
			m_finishCb(m_surface, m_userdata, result);
	}

	MgvThumbnailParam m_param;
	void *m_userdata;
	FinishCallback m_finishCb;
	paf::intrusive_ptr<paf::graph::Surface> m_surface;
};

/* Sub-query provider for VIDEO_QUERY_LIST_ITEM_IDS rows (resolves item_id -> tbl_vpcontent). */
class VideoItemSubQueryProvider : public filelist::DBChainedSubQueryProvider {
public:
	explicit VideoItemSubQueryProvider(
		const paf::common::SharedPtr<filelist::DBSubQueryProvider> &next)
		: filelist::DBChainedSubQueryProvider(next),
		  m_stage(0)
	{
	}

	virtual ~VideoItemSubQueryProvider() {}

	virtual paf::string NextSql(const paf::intrusive_ptr<filelist::DBRecordAccessor> &accessor)
	{
		paf::string sql;
		if (m_stage == 0) {
			SceInt64 itemId = accessor->GetInt64("item_id", 0);
			sql = paf::string("SELECT substr(title, 1, ") +
			      FormatInt32Str(kTitleSubstrLimit) +
			      ") substring_title,released_date,last_updated_time,size,duration,"
			      "expire_time,parental_level,icon_offset,icon_size,icon_path,"
			      "icon_protect,status FROM tbl_vpcontent WHERE mrid=" +
			      FormatInt64Str(itemId);
		}
		++m_stage;
		if (!sql.empty())
			return sql;
		if (m_next.get() != NULL)
			return m_next->NextSql(accessor);
		return paf::string();
	}

	SceInt32 m_stage;
};

/* Sub-query provider for VIDEO_QUERY_FOLDERS_BY_TYPE rows (resolves cover thumbnail). */
class VideoListSubQueryProvider : public filelist::DBChainedSubQueryProvider {
public:
	__attribute__((noinline))
	explicit VideoListSubQueryProvider(
		const paf::common::SharedPtr<filelist::DBSubQueryProvider> &next)
		: filelist::DBChainedSubQueryProvider(
			  paf::common::SharedPtr<filelist::DBSubQueryProvider>(next)),
		  m_stage(0)
	{
	}

	virtual ~VideoListSubQueryProvider() {}

	virtual paf::string NextSql(const paf::intrusive_ptr<filelist::DBRecordAccessor> &accessor)
	{
		paf::string sql;
		if (m_stage == 0) {
			SceInt64 mrid = accessor->GetInt64("mrid", 0);
			sql = paf::string("SELECT item_id FROM tbl_avcontentitem INNER JOIN "
					  "tbl_vpcontent ON tbl_avcontentitem.item_id = "
					  "tbl_vpcontent.mrid WHERE tbl_avcontentitem.list_id=") +
			      FormatInt64Str(mrid) +
			      " ORDER BY tbl_vpcontent.title_for_sort ASC";
		} else if (m_stage == 1) {
			SceInt64 itemId = accessor->GetInt64("item_id", 0);
			sql = paf::string("SELECT icon_offset,icon_size,icon_path,icon_protect,"
					  "status,parental_level FROM tbl_vpcontent WHERE mrid=") +
			      FormatInt64Str(itemId);
		}
		++m_stage;
		if (!sql.empty())
			return sql;
		if (m_next.get() != NULL)
			return m_next->NextSql(accessor);
		return paf::string();
	}

	SceInt32 m_stage;
};

/* Background job querying video/album counts for VideoListVisualizer (64 bytes). */
class UpdateItemCountJob : public paf::common::SlotJobItem {
public:
	UpdateItemCountJob(paf::intrusive_ptr<filelist::DBRecordAccessor> accessor,
			   SceInt32 queryKind,
			   SceInt32 limit)
		: paf::common::SlotJobItem("UpdateItemCountJob", NULL),
		  m_accessor(accessor),
		  m_queryKind(queryKind),
		  m_itemCount(-1),
		  m_albumCount(-1),
		  m_limit(limit)
	{
	}

	virtual ~UpdateItemCountJob() {}

	virtual int Run()
	{
		paf::string itemSql;
		paf::string albumSql;

		switch (m_queryKind) {
		case 1:
			itemSql = paf::string("SELECT count(mrid) FROM tbl_vpcontent WHERE content_type='") +
				  FormatInt32Str(5) + "'" +
				  paf::string(" LIMIT ") + FormatInt32Str(m_limit);
			break;
		case 2:
			itemSql = paf::string("SELECT count(mrid) FROM tbl_vpcontent WHERE expire_time IS NOT NULL") +
				  paf::string(" LIMIT ") + FormatInt32Str(m_limit);
			break;
		case 3:
			albumSql = paf::string("SELECT count(mrid) FROM tbl_avcontentlist WHERE type='") +
				   FormatInt32Str(4) + "'" +
				   paf::string(" LIMIT ") + FormatInt32Str(m_limit);
			break;
		case 4:
			albumSql = paf::string("SELECT count(mrid) FROM tbl_avcontentlist WHERE type='") +
				   FormatInt32Str(4) + "'" +
				   paf::string(" LIMIT ") + FormatInt32Str(m_limit);
			break;
		case 5: {
			SceInt64 mrid = m_accessor->GetInt64("mrid", 0);
			itemSql = paf::string("SELECT count(id) FROM tbl_avcontentitem WHERE list_id=") +
				  FormatInt64Str(mrid) +
				  paf::string(" LIMIT ") + FormatInt32Str(m_limit);
			break;
		}
		case 6: {
			SceInt64 mrid = m_accessor->GetInt64("mrid", 0);
			itemSql = paf::string("SELECT count(id) FROM tbl_avcontentitem WHERE list_id=") +
				  FormatInt64Str(mrid) +
				  paf::string(" LIMIT ") + FormatInt32Str(m_limit);
			break;
		}
		default:
			break;
		}

		if (!itemSql.empty()) {
			paf::intrusive_ptr<filelist::DBResultIterator> iter = m_accessor->m_iterator;
			paf::intrusive_ptr<filelist::DBConnectionHolder> holder =
				iter->GetConnectionHolder();
			dbutil::Connection *conn = holder->m_connection;
			dbutil::RefPtr<dbutil::Statement> stmt;
			if (conn->Prepare(itemSql, &stmt) == 0 &&
			    stmt->Step(1) == 0) {
				dbutil::Value val;
				if (stmt->GetValue(0, &val) == 0 && val.type == SQLITE_INTEGER)
					m_itemCount = val.data.integer;
			}
		}

		if (!albumSql.empty()) {
			paf::intrusive_ptr<filelist::DBResultIterator> iter = m_accessor->m_iterator;
			paf::intrusive_ptr<filelist::DBConnectionHolder> holder =
				iter->GetConnectionHolder();
			dbutil::Connection *conn = holder->m_connection;
			dbutil::RefPtr<dbutil::Statement> stmt;
			if (conn->Prepare(albumSql, &stmt) == 0 &&
			    stmt->Step(1) == 0) {
				dbutil::Value val;
				if (stmt->GetValue(0, &val) == 0 && val.type == SQLITE_INTEGER)
					m_albumCount = val.data.integer;
			}
		}

		return 0;
	}

	paf::intrusive_ptr<filelist::DBRecordAccessor> m_accessor;
	SceInt32 m_queryKind;
	SceInt64 m_itemCount;
	SceInt64 m_albumCount;
	SceInt32 m_limit;
};

} /* anonymous namespace */

void ResolveVideoItemTextures(paf::Plugin *plugin,
			      const VideoItemStatusInfo &info,
			      paf::intrusive_ptr<paf::graph::Surface> &outThumbSurface,
			      bool &outAllowIconLoad,
			      paf::intrusive_ptr<paf::graph::Surface> &outExpireSurface,
			      bool useDefaultIcon)
{
	if (plugin == NULL)
		return;

	outAllowIconLoad = false;
	if (info.parentalLocked == 1) {
		const char *texId = useDefaultIcon ?
			"filelist_texture_video_item_default" :
			"videoplayer_texture_video_item_lock";
		outThumbSurface = plugin->GetTexture(paf::IDParam(texId));
	} else if (info.contentStatus == 2) {
		const char *texId = useDefaultIcon ?
			"filelist_texture_video_item_default" :
			"videoplayer_texture_video_item_broken";
		outThumbSurface = plugin->GetTexture(paf::IDParam(texId));
	} else if (info.contentStatus == 1) {
		const char *texId = useDefaultIcon ?
			"filelist_texture_video_item_default" :
			"videoplayer_texture_video_item_unknown";
		outThumbSurface = plugin->GetTexture(paf::IDParam(texId));
	} else {
		outAllowIconLoad = true;
		outThumbSurface = plugin->GetTexture(
			paf::IDParam("filelist_texture_video_item_default"));
	}

	if (info.expireState == 1 || info.expireState == 3) {
		outExpireSurface = plugin->GetTexture(
			paf::IDParam("videoplayer_texture_expire_valid"));
	} else if (info.expireState == 4) {
		outExpireSurface = plugin->GetTexture(
			paf::IDParam("videoplayer_texture_expired"));
	} else {
		outExpireSurface.clear();
	}
}

void SplitSearchKeywords(paf::vector<paf::wstring> &outTokens)
{
	paf::wstring keyword = g_searchKeyword;
	SceInt32 len = (SceInt32)keyword.size();
	if (len <= 0)
		return;

	SceInt32 start = 0;
	for (SceInt32 i = 0; i < len; ++i) {
		if (keyword[i] == L' ') {
			SceInt32 partLen = i - start;
			wchar_t *buf = new wchar_t[partLen + 1];
			sce_paf_memset(buf, 0, sizeof(wchar_t) * (partLen + 1));
			sce_paf_memcpy(buf, keyword.c_str() + start, sizeof(wchar_t) * partLen);
			paf::wstring token(buf);
			outTokens.push_back(token);
			delete[] buf;
			start = i + 1;
		}
		if (i == len - 1 && keyword[i] != L' ') {
			SceInt32 partLen = len - start;
			wchar_t *buf = new wchar_t[partLen + 1];
			sce_paf_memset(buf, 0, sizeof(wchar_t) * (partLen + 1));
			sce_paf_memcpy(buf, keyword.c_str() + start, sizeof(wchar_t) * partLen);
			paf::wstring token(buf);
			outTokens.push_back(token);
			delete[] buf;
		}
	}
}

void SetVideoListItemText(paf::Plugin *plugin,
			  paf::ui::Button *button,
			  const paf::string &titleUtf8,
			  const paf::string &countUtf8)
{
	if (button == NULL || plugin == NULL)
		return;

	paf::graph::TextObj *titleObj = NULL;
	if (!countUtf8.empty()) {
		paf::wstring emptyWide;
		paf::common::Utf8ToUtf16(paf::string(""), &emptyWide, 0);
		button->SetString(emptyWide);

		paf::ui::Text *titleLabel =
			FindChildText(button, "filelist_widget_video_item_title_label");
		if (titleLabel != NULL) {
			paf::wstring titleWide;
			paf::common::Utf8ToUtf16(titleUtf8, &titleWide, 0);
			titleLabel->SetString(titleWide);
			titleObj = GetTextObj(titleLabel, 0);
		}

		paf::ui::Text *numberLabel =
			FindChildText(button, "filelist_widget_video_list_number_label");
		if (numberLabel != NULL) {
			paf::wstring countWide;
			paf::common::Utf8ToUtf16(countUtf8, &countWide, 0);
			numberLabel->SetString(countWide);
		}
	} else {
		paf::wstring titleWide;
		paf::common::Utf8ToUtf16(titleUtf8, &titleWide, 0);
		button->SetString(titleWide);
		titleObj = GetTextObj(button, 1);

		paf::ui::Text *titleLabel =
			FindChildText(button, "filelist_widget_video_item_title_label");
		if (titleLabel != NULL) {
			paf::wstring emptyWide;
			paf::common::Utf8ToUtf16(paf::string(""), &emptyWide, 0);
			titleLabel->SetString(emptyWide);
		}

		paf::ui::Text *dateLabel =
			FindChildText(button, "filelist_widget_video_item_date_label");
		if (dateLabel != NULL) {
			paf::wstring emptyWide;
			paf::common::Utf8ToUtf16(paf::string(""), &emptyWide, 0);
			dateLabel->SetString(emptyWide);
		}
	}

	paf::vector<paf::wstring> tokens;
	SplitSearchKeywords(tokens);
	HighlightSearchKeywords(titleObj, titleUtf8, tokens);
}

paf::wstring FormatVideoDate(const paf::rtc::Tick &utcTick,
			     paf::rtc::SQLiteDateTimeFormatType fmt)
{
	paf::rtc::Tick localTick;
	if (paf::rtc::ConvertUtcToLocalTime(&utcTick, &localTick) != 0)
		localTick = utcTick;

	paf::datetime::DateTime dt =
		paf::datetime::DateTime::ConvertRtcTickToDateTime(&localTick);
	wchar_t buf[64];
	buf[0] = L'\0';

	switch (fmt) {
	case paf::rtc::YEAR_ONLY:
		dt.Format(buf, 64, L"%Y", false);
		break;
	case paf::rtc::YEAR_MONTH:
		if (g_dateFormat <= 0 || g_dateFormat > 2)
			dt.Format(buf, 64, L"%Y/%m", false);
		else
			dt.Format(buf, 64, L"%m/%Y", false);
		break;
	case paf::rtc::DATE:
		dt.Format(buf, 64, L"%x", false);
		break;
	case paf::rtc::DATE_HOUR:
	case paf::rtc::DATE_HOUR_MINUTE:
	case paf::rtc::DATE_HOUR_MINUTE_SECOND:
	case paf::rtc::DATE_HOUR_MINUTE_SECOND_MILLISECOND:
		dt.Format(buf, 64, L"%x %X  ", false);
		break;
	default:
		break;
	}

	return paf::wstring(buf);
}

void SetVideoItemText(paf::Plugin *plugin,
		      paf::ui::Button *button,
		      const VideoItemTextParam &param)
{
	if (button == NULL || plugin == NULL)
		return;

	paf::string titleUtf8 = param.title;
	paf::string subLineUtf8;

	if (param.hasStartTime || param.hasExpireTime) {
		paf::rtc::Tick startTick = param.hasStartTime ? param.startTick : 0;
		paf::rtc::Tick expireTick =
			param.hasExpireTime ? param.expireTick : (paf::rtc::Tick)-1;
		paf::rtc::Tick nowTick = param.currentSecureTick;

		bool isExpired = (startTick != 0 || expireTick != (paf::rtc::Tick)-1) &&
				 (nowTick != 0) && (expireTick < nowTick);
		if (isExpired) {
			subLineUtf8 = GetPluginStringUtf8(plugin, "msg_expired");
		} else if (param.hasExpireTime) {
			paf::wstring expireDateWide = FormatVideoDate(
				param.expireTick, paf::rtc::DATE_HOUR_MINUTE_SECOND);
			subLineUtf8 = GetPluginStringUtf8(plugin, "msg_expires");
			subLineUtf8.append(" ");
			paf::string expireDateUtf8;
			paf::common::Utf16ToUtf8(expireDateWide, &expireDateUtf8);
			subLineUtf8 = subLineUtf8 + expireDateUtf8;
		} else {
			subLineUtf8 = GetPluginStringUtf8(plugin, "msg_no_time_limit");
		}
	} else if (param.dateTick != 0 && param.durationMs != 0) {
		paf::wstring dateWide = FormatVideoDate(param.dateTick, param.dateFormat);
		paf::common::Utf16ToUtf8(dateWide, &subLineUtf8);
		subLineUtf8.append("  ");

		SceInt64 totalSec = param.durationMs / 1000;
		char durBuf[12];
		if (totalSec >= 3600) {
			SceInt64 totalMin = totalSec / 60;
			SceInt64 hours = totalMin / 60;
			SceInt64 mins = totalMin % 60;
			SceInt64 secs = totalSec % 60;
			sce_paf_snprintf(durBuf, 10, "%lld:%02lld'%02lld\"", hours, mins, secs);
		} else {
			SceInt64 mins = totalSec / 60;
			SceInt64 secs = totalSec % 60;
			sce_paf_snprintf(durBuf, 10, "%0lld'%02lld\"", mins, secs);
		}
		subLineUtf8.append(durBuf);
	} else {
		subLineUtf8 = " ";
	}

	if (param.sizeBytes != 0) {
		paf::wstring sizeWide;
		FormatFileSize(sizeWide, param.sizeBytes);
		subLineUtf8.append("  ");
		paf::string sizeUtf8;
		paf::common::Utf16ToUtf8(sizeWide, &sizeUtf8);
		subLineUtf8 = subLineUtf8 + sizeUtf8;
	}

	paf::graph::TextObj *titleObj = NULL;
	if (!subLineUtf8.empty()) {
		paf::wstring emptyWide;
		paf::common::Utf8ToUtf16(paf::string(""), &emptyWide, 0);
		button->SetString(emptyWide);

		paf::ui::Text *titleLabel =
			FindChildText(button, "filelist_widget_video_item_title_label");
		if (titleLabel != NULL) {
			paf::wstring titleWide;
			paf::common::Utf8ToUtf16(titleUtf8, &titleWide, 0);
			titleLabel->SetString(titleWide);
			titleObj = GetTextObj(titleLabel, 0);
		}

		paf::ui::Text *dateLabel =
			FindChildText(button, "filelist_widget_video_item_date_label");
		if (dateLabel != NULL) {
			paf::wstring subWide;
			paf::common::Utf8ToUtf16(subLineUtf8, &subWide, 0);
			dateLabel->SetString(subWide);
		}
	} else {
		paf::wstring titleWide;
		paf::common::Utf8ToUtf16(titleUtf8, &titleWide, 0);
		button->SetString(titleWide);
		titleObj = GetTextObj(button, 1);

		paf::ui::Text *titleLabel =
			FindChildText(button, "filelist_widget_video_item_title_label");
		if (titleLabel != NULL) {
			paf::wstring emptyWide;
			paf::common::Utf8ToUtf16(paf::string(""), &emptyWide, 0);
			titleLabel->SetString(emptyWide);
		}

		paf::ui::Text *dateLabel =
			FindChildText(button, "filelist_widget_video_item_date_label");
		if (dateLabel != NULL) {
			paf::wstring emptyWide;
			paf::common::Utf8ToUtf16(paf::string(""), &emptyWide, 0);
			dateLabel->SetString(emptyWide);
		}
	}

	paf::vector<paf::wstring> tokens;
	SplitSearchKeywords(tokens);
	HighlightSearchKeywords(titleObj, titleUtf8, tokens);
}

float CalcExpireIconOffsetX(paf::graph::PlaneObj *plane, float defaultOffset)
{
	float offset = defaultOffset;
	if (plane == NULL)
		return offset;

	paf::intrusive_ptr<paf::graph::Surface> surf;
	plane->GetTexture(surf, 0);
	if (surf.get() == NULL)
		return offset;

	float surfW = (float)surf->GetWidth();
	float surfH = (float)surf->GetHeight();
	float planeW = plane->m_size.extract_x();
	float planeH = plane->m_size.extract_y();

	offset = 0.0f;
	if ((surfW / surfH) < (planeW / planeH))
		offset = (planeW * 0.5f) - (((surfW * planeH) / surfH) * 0.5f);

	return offset;
}

paf::rtc::Tick ParseSqlDateTime(const char *str,
				paf::rtc::SQLiteDateTimeFormatType *outFmt,
				paf::rtc::Tick defaultTick)
{
	paf::rtc::Tick tick = 0;
	if (paf::rtc::ParseSQLiteDateTime(&tick, outFmt, str) != 0)
		return defaultTick;
	return tick;
}

/* ==================== VideoItemVisualizer ==================== */

bool VideoItemVisualizer::IsInherit(const char *type) const
{
	if (type == kVideoItemVisualizerTypeName)
		return true;
	return DBVisualizer::IsInherit(type);
}

const char *VideoItemVisualizer::GetTypeName() const
{
	return kVideoItemVisualizerTypeName;
}

const char *VideoItemVisualizer::TypeName()
{
	return kVideoItemVisualizerTypeName;
}

VideoItemVisualizer::VideoItemVisualizer(paf::ui::Widget *parent,
					 paf::Plugin *plugin,
					 const paf::IDParam &templateId,
					 const paf::IDParam &itemId,
					 paf::intrusive_ptr<filelist::DBRecordAccessor> accessor,
					 SceInt32 queryType)
	: filelist::DBVisualizer(parent, plugin, templateId, itemId, accessor),
	  m_queryType(queryType),
	  m_thumbSize(0.0f, 0.0f),
	  m_hasExpireIcon(false),
	  m_useVideo0Mount(false)
{
	paf::ui::ListItem *item = BasicVisualizer::GetListItem();
	if (item == NULL)
		return;

	paf::ui::ImageButton *button =
		FindChildImageButton(item, "filelist_widget_video_item_button", 0);
	if (button == NULL)
		return;

	paf::intrusive_ptr<paf::graph::Surface> defaultTex =
		plugin->GetTexture(paf::IDParam("filelist_texture_video_item_default"));
	button->SetTexture(defaultTex, 3, 0);
	button->SetTextureCrossFadeAnim(400.0f, 0);

	paf::graph::DrawObj *iconObj = button->GetDrawObj(3);
	if (iconObj != NULL) {
		m_thumbSize = paf::math::v2(iconObj->m_size.extract_x(),
					    iconObj->m_size.extract_y());
	}

	paf::graph::DrawObj *bgObj = button->GetDrawObj(2);
	if (bgObj != NULL)
		bgObj->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 0.0f));

	button->SetHitBox(1, paf::math::v4(280.0f, 0.0f, 0.0f, 0.0f),
			  paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	button->EnableLongPressTextAutoScroll(500);
}

void VideoItemVisualizer::ShowContentInfoButton()
{
	paf::ui::ListItem *item = GetListItem();
	if (item == NULL)
		return;

	paf::ui::Widget *btn =
		item->FindChild(paf::IDParam("filelist_show_content_information"), 0);
	if (btn != NULL && btn->IsInherit(paf::ui::Button::TypeName()))
		btn->Show(0xFF, NULL, NULL, 0.0f);
}

void VideoItemVisualizer::HideContentInfoButton()
{
	paf::ui::ListItem *item = GetListItem();
	if (item == NULL)
		return;

	paf::ui::Widget *btn =
		item->FindChild(paf::IDParam("filelist_show_content_information"), 0);
	if (btn != NULL && btn->IsInherit(paf::ui::Button::TypeName()))
		btn->Hide(0xFF, NULL, NULL, 0.0f);
}

void VideoItemVisualizer::ShowExpireIcon(float offsetX)
{
	paf::ui::ListItem *item = GetListItem();
	if (item == NULL)
		return;

	paf::ui::Widget *icon = item->FindChild(paf::IDParam("filelist_expire_time"), 0);
	if (icon == NULL || !icon->IsInherit(paf::ui::Plane::TypeName()))
		return;

	icon->Show(0xFF, NULL, NULL, 0.0f);
	if (offsetX != 0.0f) {
		paf::math::v4 pos = icon->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		pos = paf::math::v4(pos.extract_x() + offsetX,
				    pos.extract_y(),
				    pos.extract_z(),
				    pos.extract_w());
		icon->SetPos(pos, NULL, paf::ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	}
}

void VideoItemVisualizer::HideExpireIcon()
{
	paf::ui::ListItem *item = GetListItem();
	if (item == NULL)
		return;

	paf::ui::Widget *icon = item->FindChild(paf::IDParam("filelist_expire_time"), 0);
	if (icon != NULL && icon->IsInherit(paf::ui::Plane::TypeName()))
		icon->Hide(0xFF, NULL, NULL, 0.0f);
}

bool VideoItemVisualizer::NeedsThumbnailGeneration()
{
	SceInt64 status = m_recordAccessor->GetInt64("status", 0);
	SceInt64 parentalLevel = m_recordAccessor->GetInt64("parental_level", 0);
	paf::string drmStr(m_recordAccessor->GetString("drm_string", ""));
	paf::string iconPath(m_recordAccessor->GetString("icon_path", ""));
	paf::string iconProtect(m_recordAccessor->GetString("icon_protect", ""));
	SceInt64 iconOffset = m_recordAccessor->GetInt64("icon_offset", 0);
	SceInt64 iconSize = m_recordAccessor->GetInt64("icon_size", 0);

	if (iconPath.size() > kMaxIconPathLen)
		iconPath.clear();

	return (status == 2 && parentalLevel == 0 && drmStr.empty() &&
		iconPath.empty() && iconProtect.empty() &&
		iconOffset == 0 && iconSize == 0);
}

SceInt32 VideoItemVisualizer::OnCreateThumbnailFinished(
	paf::intrusive_ptr<paf::graph::Surface> surf,
	paf::string iconPath,
	SceInt32 iconSize,
	SceInt32 result,
	void *userdata)
{
	VideoItemVisualizer *self = static_cast<VideoItemVisualizer *>(userdata);
	if (self == NULL)
		return 0;

	if (result != 0) {
		paf::intrusive_ptr<paf::graph::Surface> defaultTex =
			self->m_plugin->GetTexture(
				paf::IDParam("filelist_texture_video_item_default"));
		self->SetImageSurface(paf::IDParam("filelist_widget_video_item_button"),
				      defaultTex, 3);
	} else if (surf.get() != NULL) {
		self->SetImageSurface(paf::IDParam("filelist_widget_video_item_button"),
				      surf, 3);
	} else {
		paf::graph::Surface::LoadOption opt;
		opt.decode_heap = static_cast<paf::memory::HeapAllocator *>(self->m_heap);
		opt.data_load_heap = static_cast<paf::memory::HeapAllocator *>(self->m_heap);
		opt.scale.w = (int32_t)self->m_thumbSize.extract_x();
		opt.scale.h = (int32_t)self->m_thumbSize.extract_y();
		opt.keep_aspect = true;
		opt.resize_type = paf::image::ImageResizeType_NearestNeighbor;
		opt.read_size = (size_t)iconSize;
		opt.direct_load = true;

		paf::intrusive_ptr<paf::graph::Surface> defaultTex =
			self->m_plugin->GetTexture(
				paf::IDParam("filelist_texture_video_item_default"));
		self->SetImageFromPath(paf::IDParam("filelist_widget_video_item_button"),
				       iconPath, NULL, &opt, 3, defaultTex, NULL, 0);
	}

	paf::ui::ListItem *item = self->GetListItem();
	if (item != NULL) {
		paf::ui::BusyIndicator *busy =
			FindChildBusyIndicator(item, "filelist_thumbnail_busy_indicator");
		if (busy != NULL)
			busy->Stop();
	}

	return 0;
}

SceInt32 VideoItemVisualizer::OnMgvThumbnailFinished(
	paf::intrusive_ptr<paf::graph::Surface> surf,
	void *userdata,
	SceInt32 result)
{
	VideoItemVisualizer *self = static_cast<VideoItemVisualizer *>(userdata);
	if (self == NULL)
		return 0;

	if (result != 0) {
		if (self->m_hasExpireIcon)
			self->ShowExpireIcon(0.0f);
		return 0;
	}

	self->SetImageSurface(paf::IDParam("filelist_widget_video_item_button"), surf, 3);
	if (self->m_hasExpireIcon && self->m_listItem != NULL) {
		paf::ui::ImageButton *button =
			FindChildImageButton(self->m_listItem,
					     "filelist_widget_video_item_button", 0);
		if (button != NULL) {
			paf::graph::PlaneObj *plane = GetPlaneObj(button, 3);
			if (plane != NULL) {
				float offsetX = CalcExpireIconOffsetX(plane, 0.0f);
				self->ShowExpireIcon(offsetX);
			}
		}
	}

	return 0;
}

void VideoItemVisualizer::LayoutCheckBox(paf::ui::Widget *checkBox)
{
	BasicVisualizer::LayoutCheckBox(checkBox);
	checkBox->SetHitBox(1, paf::math::v4(120.0f, 0.0f, 0.0f, 0.0f),
			    paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));

	paf::ui::FocusShape shape;
	shape.m_shape = 3;
	shape.m_offset = paf::math::v3(0.0f, 15.0f, 0.0f);
	shape.m_size = paf::math::v2(960.0f, checkBox->GetSize(0)->extract_y());
	ScePafWidget_13B246E0(checkBox, &shape);
}

void VideoItemVisualizer::SetIconTexture(paf::ui::Widget *widget,
					 const paf::intrusive_ptr<paf::graph::Surface> &surf,
					 int texIndex)
{
	paf::intrusive_ptr<paf::graph::Surface> defaultTex =
		m_plugin->GetTexture(paf::IDParam("filelist_texture_video_item_default"));
	if (surf.get() != defaultTex.get())
		BasicVisualizer::SetIconTexture(widget, surf, texIndex);

	paf::ui::ImageButton *button = NULL;
	if (widget != NULL && widget->IsInherit(paf::ui::ImageButton::TypeName()))
		button = static_cast<paf::ui::ImageButton *>(widget);

	if (m_hasExpireIcon && button != NULL && texIndex == 3) {
		paf::graph::PlaneObj *plane = GetPlaneObj(button, 3);
		if (plane != NULL) {
			float offsetX = CalcExpireIconOffsetX(plane, 0.0f);
			ShowExpireIcon(offsetX);
		}
	}
}

void VideoItemVisualizer::RequestUpdateEx(
	const paf::string &columns,
	const paf::common::SharedPtr<filelist::DBSubQueryProvider> &subQuery)
{
	paf::string reqCols;
	if (m_queryType == VIDEO_QUERY_LIST_ITEM_IDS) {
		reqCols = "item_id";
	} else {
		reqCols = paf::string("mrid,drm_string,substr(title, 1, ") +
			  FormatInt32Str(kTitleSubstrLimit) +
			  ") substring_title,released_date,last_updated_time,size,duration,"
			  "start_time,expire_time,icon_offset,icon_path,icon_protect,"
			  "icon_size,parental_level,status";
	}

	if (!columns.empty()) {
		if (!reqCols.empty())
			reqCols.append(",");
		reqCols = reqCols + columns;
	}

	paf::common::SharedPtr<filelist::DBSubQueryProvider> provider;
	if (m_queryType == VIDEO_QUERY_LIST_ITEM_IDS)
		provider.reset(new VideoItemSubQueryProvider(subQuery));
	else
		provider = subQuery;

	DBVisualizer::RequestUpdateEx(reqCols, provider);
}

void VideoItemVisualizer::OnAccessorUpdated()
{
	UpdateText();
	UpdateThumbnail();
	DBVisualizer::OnAccessorUpdated();
}

void VideoItemVisualizer::UpdateText()
{
	paf::ui::ListItem *item = GetListItem();
	paf::ui::Widget *btnWidget =
		item->FindChild(paf::IDParam("filelist_widget_video_item_button"), 0);
	paf::ui::Button *button = NULL;
	if (btnWidget != NULL && btnWidget->IsInherit(paf::ui::Button::TypeName()))
		button = static_cast<paf::ui::Button *>(btnWidget);

	VideoItemTextParam param;
	param.title = m_recordAccessor->GetString("substring_title", "-");
	param.sizeBytes = (SceUInt64)m_recordAccessor->GetInt64("size", 0);

	paf::string startStr(m_recordAccessor->GetString("start_time", ""));
	paf::string expireStr(m_recordAccessor->GetString("expire_time", ""));
	if (!startStr.empty()) {
		param.startTick = ParseSqlDateTime(startStr.c_str(), NULL, 0);
		param.hasStartTime = true;
	}
	if (!expireStr.empty()) {
		param.expireTick = ParseSqlDateTime(expireStr.c_str(), NULL, 0);
		param.hasExpireTime = true;
	}

	param.durationMs = m_recordAccessor->GetInt64("duration", 0);

	paf::rtc::Tick nowTick = 0;
	if (vshRtcGetCurrentSecureTick(&nowTick) == 0)
		param.currentSecureTick = nowTick;
	else
		param.currentSecureTick = 0;

	paf::string dateStr(m_recordAccessor->GetString("released_date", ""));
	param.dateTick = ParseSqlDateTime(dateStr.c_str(), &param.dateFormat, 0);
	if (dateStr.empty() || param.dateTick == 0) {
		dateStr = m_recordAccessor->GetString("last_updated_time", "");
		param.dateFormat = paf::rtc::DATE_HOUR_MINUTE_SECOND;
		param.dateTick = ParseSqlDateTime(dateStr.c_str(), NULL, 0);
	}

	SetVideoItemText(m_plugin, button, param);
}

void VideoItemVisualizer::UpdateThumbnail()
{
	VideoItemStatusInfo info;
	info.contentStatus = 0;
	info.parentalLocked = 0;
	info.expireState = 0;

	SceInt64 status = m_recordAccessor->GetInt64("status", 0);
	if (status == 1)
		info.contentStatus = 2;
	else if (status == 7)
		info.contentStatus = 1;
	else
		info.contentStatus = 0;

	SceInt64 parentalLevel = m_recordAccessor->GetInt64("parental_level", 0);
	info.parentalLocked = (g_parentalLevel > 0 && g_parentalLevel < parentalLevel) ? 1 : 0;

	paf::rtc::Tick nowTick = 0;
	if (vshRtcGetCurrentSecureTick(&nowTick) != 0)
		nowTick = 0;

	paf::rtc::Tick startTick = 0;
	paf::rtc::Tick expireTick = (paf::rtc::Tick)-1;

	paf::string startStr(m_recordAccessor->GetString("start_time", ""));
	if (!startStr.empty())
		startTick = ParseSqlDateTime(startStr.c_str(), NULL, 0);

	paf::string expireStr(m_recordAccessor->GetString("expire_time", ""));
	if (!expireStr.empty())
		expireTick = ParseSqlDateTime(expireStr.c_str(), NULL, 0);

	if (startTick != 0 || expireTick != (paf::rtc::Tick)-1) {
		if (nowTick != 0) {
			if (expireTick < nowTick)
				info.expireState = 4;
			else if (nowTick < startTick)
				info.expireState = 2;
			else
				info.expireState = 3;
		} else {
			info.expireState = 1;
		}
	} else {
		info.expireState = 0;
	}

	paf::intrusive_ptr<paf::graph::Surface> fallbackThumb;
	paf::intrusive_ptr<paf::graph::Surface> expireTex;
	bool allowIconLoad = false;
	ResolveVideoItemTextures(m_plugin, info, fallbackThumb, allowIconLoad, expireTex, false);

	paf::string iconPath(m_recordAccessor->GetString("icon_path", ""));
	paf::string iconProtect(m_recordAccessor->GetString("icon_protect", ""));
	if (iconPath.size() > kMaxIconPathLen)
		iconPath.clear();

	bool isAsyncLoad = false;
	if (allowIconLoad && !iconPath.empty()) {
		if (iconProtect == "MGV") {
			MgvThumbnailParam param;
			paf::common::Utf8ToUtf16(iconPath, &param.path, 0);
			param.decodeHeap = m_plugin->m_decode_heap;
			param.surfacePool = m_plugin->m_surface_pool;
			param.timeout = g_thumbTimeout;
			param.width = (SceInt32)m_thumbSize.extract_x();
			param.height = (SceInt32)m_thumbSize.extract_y();

			paf::common::SharedPtr<paf::job::JobItem> job(
				new MgvThumbnailJob(param, this, OnMgvThumbnailFinished));
			m_accessorJobSlots.Enqueue(
				2, paf::ui::filelist::Manager::GetJobQueue(paf::ui::filelist::Manager::QUEUE_TYPE_FAST), job);
			isAsyncLoad = true;
		} else {
			paf::graph::Surface::LoadOption opt;
			opt.decode_heap = static_cast<paf::memory::HeapAllocator *>(m_heap);
			opt.data_load_heap = static_cast<paf::memory::HeapAllocator *>(m_heap);
			opt.scale.w = (int32_t)m_thumbSize.extract_x();
			opt.scale.h = (int32_t)m_thumbSize.extract_y();
			opt.keep_aspect = true;
			opt.resize_type = paf::image::ImageResizeType_NearestNeighbor;
			opt.read_offset = (size_t)m_recordAccessor->GetInt64("icon_offset", 0);
			opt.read_size = (size_t)m_recordAccessor->GetInt64("icon_size", 0);
			opt.direct_load = true;

			if (m_useVideo0Mount) {
				size_t pos = iconPath.find("ux0:/video");
				if (pos != paf::string::npos)
					iconPath.replace(pos, sce_paf_strlen("ux0:/video"), "video0:");
			}

			paf::intrusive_ptr<paf::graph::Surface> defaultTex =
				m_plugin->GetTexture(
					paf::IDParam("filelist_texture_video_item_default"));
			SetImageFromPath(paf::IDParam("filelist_widget_video_item_button"),
					 iconPath, NULL, &opt, 3, defaultTex, NULL, 0);
			isAsyncLoad = true;
		}
	} else if (NeedsThumbnailGeneration()) {
		CreateThumbnailParam param;
		param.mrid = m_recordAccessor->GetInt64("mrid", 0);
		param.decodeHeap = m_plugin->m_decode_heap;
		param.surfacePool = m_plugin->m_surface_pool;
		param.timeout = g_thumbTimeout;

		paf::common::SharedPtr<paf::job::JobItem> job(
			new CreateThumbnailJob(param, this, OnCreateThumbnailFinished));
		m_accessorJobSlots.Enqueue(
			3, paf::ui::filelist::Manager::GetJobQueue(paf::ui::filelist::Manager::QUEUE_TYPE_FAST), job);
		isAsyncLoad = true;

		paf::ui::ListItem *item = GetListItem();
		if (item != NULL) {
			paf::ui::BusyIndicator *busy =
				FindChildBusyIndicator(item, "filelist_thumbnail_busy_indicator");
			if (busy != NULL) {
				busy->Start();
				paf::intrusive_ptr<paf::graph::Surface> nullSurf;
				SetImageSurface(
					paf::IDParam("filelist_widget_video_item_button"),
					nullSurf, 3);
			}
		}
	} else {
		SetImageSurface(paf::IDParam("filelist_widget_video_item_button"),
				fallbackThumb, 3);
		isAsyncLoad = false;
	}

	if (expireTex.get() != NULL) {
		SetImageSurface(paf::IDParam("filelist_expire_time"), expireTex, 0);
		m_hasExpireIcon = true;
		ShowExpireIcon(0.0f);
	} else {
		m_hasExpireIcon = false;
	}

	if (isAsyncLoad)
		HideExpireIcon();
}

/* ==================== VideoItemVisualizerFactory ==================== */

VideoItemVisualizerFactoryParam::VideoItemVisualizerFactoryParam(
	paf::Plugin *pluginArg,
	SceInt32 queryTypeArg,
	const paf::string &extraColumnsArg,
	filelist::DBVisualizer::UpdatedCallback updatedCbArg,
	void *updatedCbDataArg,
	bool showContentInfoArg,
	bool useVideo0MountArg)
	: plugin(pluginArg),
	  templateId("filelist_template_video_item"),
	  itemId("filelist_widget_video_item"),
	  cellSize(kVideoItemCellSize),
	  selectMode(0),
	  queryType(queryTypeArg),
	  extraColumns(extraColumnsArg),
	  updatedCb(updatedCbArg),
	  updatedCbArg(updatedCbDataArg),
	  showContentInfo(showContentInfoArg),
	  useVideo0Mount(useVideo0MountArg)
{
}

VideoItemVisualizerFactory::VideoItemVisualizerFactory(
	const VideoItemVisualizerFactoryParam &param)
	: m_param(param)
{
}

paf::intrusive_ptr<paf::ui::filelist::Visualizer>
VideoItemVisualizerFactory::CreateVisualizer(
	paf::ui::Widget *parent,
	paf::intrusive_ptr<filelist::DBRecordAccessor> accessor)
{
	paf::intrusive_ptr<VideoItemVisualizer> vis(
		new VideoItemVisualizer(parent, m_param.plugin, m_param.templateId,
					m_param.itemId, accessor, m_param.queryType));
	if (vis.get() == NULL)
		return paf::intrusive_ptr<paf::ui::filelist::Visualizer>();

	paf::ui::ListItem *item = vis->GetListItem();
	if (item != NULL) {
		paf::ui::ImageButton *button =
			FindChildImageButton(item, "filelist_widget_video_item_button", 0);
		if (button != NULL) {
			if (m_param.showContentInfo)
				vis->ShowContentInfoButton();
			else
				vis->HideContentInfoButton();

			if (m_param.selectMode == 1) {
				filelist::CheckBoxStateParam cbParam(button);
				vis->SetCheckBoxState(0, cbParam);
				button->EnableFocusEvent(false);
			} else {
				filelist::CheckBoxStateParam cbParam;
				vis->SetCheckBoxState(-1, cbParam);
				button->EnableFocusEvent(true);
			}

			vis->HideExpireIcon();
			vis->SetUpdatedCallback(m_param.updatedCb, m_param.updatedCbArg);
			vis->RequestUpdate(m_param.extraColumns);
			vis->m_useVideo0Mount = m_param.useVideo0Mount;
		}
	}

	return paf::intrusive_ptr<paf::ui::filelist::Visualizer>(vis.get());
}

paf::math::v4 VideoItemVisualizerFactory::GetVisualSize()
{
	return m_param.cellSize;
}

/* ==================== VideoListVisualizer ==================== */

bool VideoListVisualizer::IsInherit(const char *type) const
{
	if (type == kVideoListVisualizerTypeName)
		return true;
	return DBVisualizer::IsInherit(type);
}

const char *VideoListVisualizer::GetTypeName() const
{
	return kVideoListVisualizerTypeName;
}

const char *VideoListVisualizer::TypeName()
{
	return kVideoListVisualizerTypeName;
}

VideoListVisualizer::VideoListVisualizer(paf::ui::Widget *parent,
					 paf::Plugin *plugin,
					 const paf::IDParam &templateId,
					 const paf::IDParam &itemId,
					 paf::intrusive_ptr<filelist::DBRecordAccessor> accessor,
					 SceInt32 queryType,
					 SceInt32 limit)
	: filelist::DBVisualizer(parent, plugin, templateId, itemId, accessor),
	  m_queryType(queryType),
	  m_thumbSize(0.0f, 0.0f),
	  m_countUpdatedCb(NULL),
	  m_countUpdatedArg(NULL),
	  m_itemCount(-1),
	  m_albumCount(-1),
	  m_limit(limit)
{
	paf::ui::ListItem *item = BasicVisualizer::GetListItem();
	if (item == NULL)
		return;

	paf::ui::ImageButton *button =
		FindChildImageButton(item, "filelist_widget_video_list_button", 0);
	if (button == NULL)
		return;

	paf::intrusive_ptr<paf::graph::Surface> defaultTex =
		plugin->GetTexture(paf::IDParam("filelist_texture_video_list_default"));
	button->SetTexture(defaultTex, 3, 0);
	button->SetTextureCrossFadeAnim(400.0f, 0);

	paf::graph::DrawObj *iconObj = button->GetDrawObj(3);
	if (iconObj != NULL) {
		m_thumbSize = paf::math::v2(iconObj->m_size.extract_x(),
					    iconObj->m_size.extract_y());
	}

	paf::graph::DrawObj *bgObj = button->GetDrawObj(2);
	if (bgObj != NULL)
		bgObj->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 0.0f));

	button->SetHitBox(1, paf::math::v4(280.0f, 0.0f, 0.0f, 0.0f),
			  paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	button->EnableLongPressTextAutoScroll(500);
}

void VideoListVisualizer::SetCountUpdatedCallback(CountUpdatedCallback cb, void *userdata)
{
	m_countUpdatedCb = cb;
	m_countUpdatedArg = userdata;
}

SceInt32 VideoListVisualizer::GetCountQueryKind()
{
	switch (m_queryType) {
	case 1:
		if (m_recordAccessor.get() != NULL) {
			const char *title = m_recordAccessor->GetString("substring_title", "-");
			if (title != NULL) {
				if (sce_paf_strcmp(title, "ALL") == 0)
					return 1;
				if (sce_paf_strcmp(title, "RENTAL") == 0)
					return 2;
				if (sce_paf_strcmp(title, "PLAYLIST") == 0)
					return 3;
				if (sce_paf_strcmp(title, "ALBUM") == 0)
					return 4;
			}
		}
		break;
	case VIDEO_QUERY_FOLDERS_BY_TYPE:
		return 5;
	case VIDEO_QUERY_FOLDERS:
	case VIDEO_QUERY_NON_DRM_FOLDERS:
		return 6;
	default:
		break;
	}
	return 0;
}

void VideoListVisualizer::RequestItemCount()
{
	paf::common::SharedPtr<paf::job::JobItem> job(
		new UpdateItemCountJob(m_recordAccessor, GetCountQueryKind(), m_limit));
	m_accessorJobSlots.Enqueue(1, paf::ui::filelist::Manager::GetJobQueue(paf::ui::filelist::Manager::QUEUE_TYPE_FAST), job);
}

void VideoListVisualizer::OnItemCountUpdated()
{
	UpdateText();
	if (m_countUpdatedCb != NULL)
		m_countUpdatedCb(this, m_countUpdatedArg);
}

void VideoListVisualizer::LayoutCheckBox(paf::ui::Widget *checkBox)
{
	BasicVisualizer::LayoutCheckBox(checkBox);
	checkBox->SetHitBox(1, paf::math::v4(120.0f, 0.0f, 0.0f, 0.0f),
			    paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));

	paf::ui::FocusShape shape;
	shape.m_shape = 3;
	shape.m_size = paf::math::v2(960.0f, checkBox->GetSize(0)->extract_y());
	ScePafWidget_13B246E0(checkBox, &shape);
}

void VideoListVisualizer::RequestUpdateEx(
	const paf::string &columns,
	const paf::common::SharedPtr<filelist::DBSubQueryProvider> &subQuery)
{
	paf::string reqCols = paf::string("substr(title, 1, ") +
			      FormatInt32Str(kTitleSubstrLimit) +
			      ") substring_title, mrid";

	if (!columns.empty()) {
		if (!reqCols.empty())
			reqCols.append(",");
		reqCols = reqCols + columns;
	}

	paf::common::SharedPtr<filelist::DBSubQueryProvider> provider;
	if (m_queryType == VIDEO_QUERY_FOLDERS_BY_TYPE)
		provider.reset(new VideoListSubQueryProvider(subQuery));
	else
		provider = subQuery;

	DBVisualizer::RequestUpdateEx(reqCols, provider);
}

void VideoListVisualizer::OnAccessorUpdated()
{
	UpdateText();
	UpdateThumbnail();
	RequestItemCount();
	DBVisualizer::OnAccessorUpdated();
}

void VideoListVisualizer::OnAccessorJobRemoved(
	uint32_t slotIndex,
	paf::common::SharedPtr<paf::job::JobItem> job)
{
	DBVisualizer::OnAccessorJobRemoved(slotIndex, job);
	if (slotIndex == 1) {
		UpdateItemCountJob *countJob = static_cast<UpdateItemCountJob *>(job.get());
		m_itemCount = countJob->m_itemCount;
		m_albumCount = countJob->m_albumCount;
		OnItemCountUpdated();
	}
}

void VideoListVisualizer::UpdateText()
{
	paf::ui::ListItem *item = GetListItem();
	paf::ui::Widget *btnWidget =
		item->FindChild(paf::IDParam("filelist_widget_video_list_button"), 0);
	if (btnWidget == NULL)
		return;

	paf::string titleUtf8(m_recordAccessor->GetString("substring_title", "-"));
	paf::string countUtf8;

	switch (GetCountQueryKind()) {
	case 1:
	case 2:
	case 5:
		if (m_itemCount >= 2)
			countUtf8 = FormatInt64Str(m_itemCount) + " titles";
		else if (m_itemCount == 1)
			countUtf8 = FormatInt64Str(m_itemCount) + " title";
		break;
	case 3:
	case 4:
		if (m_albumCount >= 2)
			countUtf8 = FormatInt64Str(m_albumCount) + " albums";
		else if (m_albumCount == 1)
			countUtf8 = FormatInt64Str(m_albumCount) + " album";
		break;
	default:
		break;
	}

	paf::ui::Button *button = NULL;
	if (btnWidget->IsInherit(paf::ui::Button::TypeName()))
		button = static_cast<paf::ui::Button *>(btnWidget);
	SetVideoListItemText(m_plugin, button, titleUtf8, countUtf8);
}

void VideoListVisualizer::UpdateThumbnail()
{
	paf::string iconPath(m_recordAccessor->GetString("icon_path", ""));
	if (iconPath.size() > kMaxIconPathLen)
		iconPath.clear();

	if (!iconPath.empty()) {
		VideoItemStatusInfo info;
		info.contentStatus = 0;
		info.parentalLocked = 0;
		info.expireState = 0;

		SceInt64 status = m_recordAccessor->GetInt64("status", 0);
		if (status == 1)
			info.contentStatus = 2;
		else if (status == 7)
			info.contentStatus = 1;

		SceInt64 parentalLevel = m_recordAccessor->GetInt64("parental_level", 0);
		info.parentalLocked = (g_parentalLevel > 0 && g_parentalLevel < parentalLevel) ? 1 : 0;

		paf::intrusive_ptr<paf::graph::Surface> fallbackThumb;
		paf::intrusive_ptr<paf::graph::Surface> expireTex;
		bool allowIconLoad = false;
		ResolveVideoItemTextures(m_plugin, info, fallbackThumb, allowIconLoad,
					 expireTex, false);

		if (allowIconLoad) {
			paf::graph::Surface::LoadOption opt;
			opt.decode_heap = static_cast<paf::memory::HeapAllocator *>(m_heap);
			opt.data_load_heap = static_cast<paf::memory::HeapAllocator *>(m_heap);
			opt.scale.w = (int32_t)m_thumbSize.extract_x();
			opt.scale.h = (int32_t)m_thumbSize.extract_y();
			opt.keep_aspect = true;
			opt.resize_type = paf::image::ImageResizeType_NearestNeighbor;
			opt.read_offset = (size_t)m_recordAccessor->GetInt64("icon_offset", 0);
			opt.read_size = (size_t)m_recordAccessor->GetInt64("icon_size", 0);
			opt.direct_load = true;

			paf::intrusive_ptr<paf::graph::Surface> nullFallback;
			SetImageFromPath(paf::IDParam("filelist_widget_video_list_button"),
					 iconPath, NULL, &opt, 3, nullFallback, NULL, 0);
		} else {
			SetImageSurface(paf::IDParam("filelist_widget_video_list_button"),
					fallbackThumb, 3);
		}
		return;
	}

	paf::intrusive_ptr<paf::graph::Surface> tex;
	if (GetCountQueryKind() == 6) {
		tex = m_plugin->GetTexture(paf::IDParam("videoplayer_texture_folders_albums"));
		SetImageSurface(paf::IDParam("filelist_widget_video_list_button"), tex, 3);

		paf::ui::ImageButton *button =
			FindChildImageButton(m_listItem, "filelist_widget_video_list_button", 2);
		if (button != NULL) {
			paf::graph::DrawObj *iconObj = button->GetDrawObj(3);
			if (iconObj != NULL)
				iconObj->SetSize(paf::math::v3(80.0f, 80.0f, 0.0f));
		}
	} else {
		tex = m_plugin->GetTexture(paf::IDParam("filelist_texture_video_item_default"));
		SetImageSurface(paf::IDParam("filelist_widget_video_list_button"), tex, 3);
	}
}

/* ==================== VideoListVisualizerFactory ==================== */

VideoListVisualizerFactoryParam::VideoListVisualizerFactoryParam(
	paf::Plugin *pluginArg,
	SceInt32 queryTypeArg,
	SceInt32 limitArg,
	const paf::string &extraColumnsArg,
	filelist::DBVisualizer::UpdatedCallback updatedCbArg,
	void *updatedCbDataArg,
	VideoListVisualizer::CountUpdatedCallback countCbArg,
	void *countCbDataArg)
	: plugin(pluginArg),
	  templateId("filelist_template_video_list"),
	  itemId("filelist_widget_video_list"),
	  cellSize(kVideoListCellSize),
	  queryType(queryTypeArg),
	  selectMode(0),
	  extraColumns(extraColumnsArg),
	  updatedCb(updatedCbArg),
	  updatedCbArg(updatedCbDataArg),
	  countCb(countCbArg),
	  countCbArg(countCbDataArg),
	  limit(limitArg)
{
}

VideoListVisualizerFactory::VideoListVisualizerFactory(
	const VideoListVisualizerFactoryParam &param)
	: m_param(param)
{
}

paf::intrusive_ptr<paf::ui::filelist::Visualizer>
VideoListVisualizerFactory::CreateVisualizer(
	paf::ui::Widget *parent,
	paf::intrusive_ptr<filelist::DBRecordAccessor> accessor)
{
	paf::intrusive_ptr<VideoListVisualizer> vis(
		new VideoListVisualizer(parent, m_param.plugin, m_param.templateId,
					m_param.itemId, accessor,
					m_param.queryType, m_param.limit));
	if (vis.get() == NULL)
		return paf::intrusive_ptr<paf::ui::filelist::Visualizer>();

	paf::ui::ListItem *item = vis->GetListItem();
	if (item != NULL) {
		paf::ui::ImageButton *button =
			FindChildImageButton(item, "filelist_widget_video_list_button", 0);
		if (button != NULL) {
			if (m_param.selectMode == 1) {
				filelist::CheckBoxStateParam cbParam(button);
				vis->SetCheckBoxState(0, cbParam);
				button->EnableFocusEvent(false);
			} else {
				filelist::CheckBoxStateParam cbParam;
				vis->SetCheckBoxState(-1, cbParam);
				button->EnableFocusEvent(true);
			}

			vis->SetUpdatedCallback(m_param.updatedCb, m_param.updatedCbArg);
			vis->SetCountUpdatedCallback(m_param.countCb, m_param.countCbArg);
			vis->RequestUpdate(m_param.extraColumns);
		}
	}

	return paf::intrusive_ptr<paf::ui::filelist::Visualizer>(vis.get());
}

paf::math::v4 VideoListVisualizerFactory::GetVisualSize()
{
	return m_param.cellSize;
}

} /* namespace videoimport */
