/*
 * ScePocsDialogPlugin: ListView item factories for all 5 PocketStation item
 * templates (list_item_01_template, list_item_03_template, list_item_03i_template,
 * list_item_04_template, list_item_label_template), multi-line text updater,
 * screenshot/disconnect busy dialog decorators, and MargeFontAndBgJob compositor.
 */
#include <string.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <std/stdio.h>
#include <std/string.h>
#include <std/string>
#include <std/vector>
#include <common/char_encoding.h>
#include <framework.h>
#include <plugin.h>
#include <timer/timer.h>
#include <versatileparam/idparam.h>
#include <graphics/gutil.h>
#include <graphics/surface/surface.h>
#include <image/image.h>
#include <widget/core/event.h>
#include <widget/core/widget.h>
#include <widget/w_box.h>
#include <widget/w_button.h>
#include <widget/w_button_base.h>
#include <widget/w_busyindicator.h>
#include <widget/w_list_item.h>
#include <widget/w_list_view.h>
#include <widget/w_plane.h>
#include <widget/w_text.h>
#include <common_gui_dialog/common_gui_dialog.h>
#include "pocketstation_menu.h"

using namespace paf;

static const float kBusyBoxWidth = 214.0f;
static const float kBusyBoxHeight = 120.0f;
static const float kBusyIndicatorOffset = 36.0f;
static const SceInt32 kBgThumbWidth = 240;
static const SceInt32 kBgThumbHeight = 136;
static const SceInt32 kFontStripeWidth = 960;
static const SceInt32 kFontStripeHeight = 32;

static ui::Text *FindTextWidget(ui::Widget *root, const char *childName)
{
	if (root == NULL || childName == NULL)
		return NULL;
	ui::Widget *child = root->FindChild(IDParam(childName), 0);
	if (child == NULL)
		return NULL;
	if (!child->IsInherit(ui::Text::TypeName()))
		return NULL;
	return (ui::Text *)child;
}

static ui::Button *FindButtonWidget(ui::Widget *root, const char *childName)
{
	if (root == NULL || childName == NULL)
		return NULL;
	ui::Widget *child = root->FindChild(IDParam(childName), 0);
	if (child == NULL)
		return NULL;
	if (!child->IsInherit(ui::Button::TypeName()))
		return NULL;
	return (ui::Button *)child;
}

static ui::Plane *FindPlaneWidget(ui::Widget *root, const char *childName)
{
	if (root == NULL || childName == NULL)
		return NULL;
	ui::Widget *child = root->FindChild(IDParam(childName), 0);
	if (child == NULL)
		return NULL;
	if (!child->IsInherit(ui::Plane::TypeName()))
		return NULL;
	return (ui::Plane *)child;
}

wstring PocketStationFormatParenthesized(const wstring &primary, const wstring &secondary)
{
	wstring combined = primary;

	if (secondary.size() == 0)
		return combined;
	wstring openParen;
	wstring closeParen;
	common::Utf8ToUtf16(string(" ("), &openParen, 8);
	common::Utf8ToUtf16(string(")"), &closeParen, 8);
	combined.append(openParen);
	combined.append(secondary);
	combined.append(closeParen);
	return combined;
}

/* Multi-line text updater for list_item_2nd_text / 3rd_text / 4th_text (0x810084C4) */
void PocketStationUpdateMultiLineText(ui::Widget *itemWidget,
	const PocketStationMenuItemSpec &spec)
{
	if (itemWidget == NULL)
		return;

	ui::Text *firstText = FindTextWidget(itemWidget, "list_item_1st_text");
	if (firstText != NULL) {
		if (spec.titleText.size() != 0)
			firstText->SetString(spec.titleText);
		else if (g_pocketStationPlugin != NULL && spec.titleResHash != 0) {
			const wchar_t *res = g_pocketStationPlugin->GetString(
				IDParam(spec.titleResHash));
			if (res != NULL)
				firstText->SetString(wstring(res));
		}
	}

	ui::Text *secondText = FindTextWidget(itemWidget, "list_item_2nd_text");
	if (secondText != NULL) {
		if (spec.subText.size() != 0) {
			secondText->SetString(spec.subText);
			secondText->SetMetaAlpha(1.0f);
		} else if (g_pocketStationPlugin != NULL && spec.subResHash != 0) {
			const wchar_t *res = g_pocketStationPlugin->GetString(
				IDParam(spec.subResHash));
			if (res != NULL) {
				secondText->SetString(wstring(res));
				secondText->SetMetaAlpha(1.0f);
			}
		} else {
			secondText->SetString(wstring());
			secondText->SetMetaAlpha(0.0f);
		}
	}

	ui::Text *thirdText = FindTextWidget(itemWidget, "list_item_3rd_text");
	if (thirdText != NULL) {
		if (spec.detailText.size() != 0) {
			thirdText->SetString(spec.detailText);
			thirdText->SetMetaAlpha(1.0f);
		} else {
			thirdText->SetString(wstring());
			thirdText->SetMetaAlpha(0.0f);
		}
	}

	ui::Text *fourthText = FindTextWidget(itemWidget, "list_item_4th_text");
	if (fourthText != NULL) {
		if (spec.extraText.size() != 0) {
			wstring label = PocketStationFormatParenthesized(
				spec.detailText, spec.extraText);
			fourthText->SetString(label);
			fourthText->SetMetaAlpha(1.0f);
		} else {
			fourthText->SetString(wstring());
			fourthText->SetMetaAlpha(0.0f);
		}
	}
}

/* Visual enabled/dimmed updater for list_item_button & list_item_1st_text (0x81015C9C) */
void PocketStationUpdateListItemVisuals(ui::Widget *itemWidget,
	const PocketStationMenuItemSpec &spec, bool enabled)
{
	if (itemWidget == NULL)
		return;

	float targetAlpha = enabled ? 1.0f : 0.35f;
	ui::Button *btn = FindButtonWidget(itemWidget, "list_item_button");
	if (btn != NULL) {
		btn->SetMetaAlpha(targetAlpha);
		btn->SetGestureMask(enabled ? 0xFFFFFFFFu : 0u, true);
	}
	ui::Text *firstText = FindTextWidget(itemWidget, "list_item_1st_text");
	if (firstText != NULL)
		firstText->SetMetaAlpha(targetAlpha);

	ui::Plane *indicator = FindPlaneWidget(itemWidget, "list_indicator_on");
	if (indicator != NULL)
		indicator->SetMetaAlpha(spec.indicatorOn ? 1.0f : 0.0f);

	ui::Plane *labelPlane = FindPlaneWidget(itemWidget, "list_item_label_plane");
	if (labelPlane != NULL)
		labelPlane->SetMetaAlpha(enabled ? 1.0f : 0.5f);
}

/* MargeFontAndBgJob: composites offscreen font surface onto background theme surface (0x81019B8C) */
MargeFontAndBgJob::MargeFontAndBgJob(ui::Widget *targetWidget,
	const intrusive_ptr<graph::Surface> &bgSurface,
	const intrusive_ptr<graph::Surface> &fontSurface)
	: job::JobItem("MargeFontAndBgJob", NULL)
	, m_targetWidget(targetWidget)
	, m_bgSurface(bgSurface)
	, m_fontSurface(fontSurface)
	, m_mergedSurface()
{
}

MargeFontAndBgJob::~MargeFontAndBgJob()
{
}

SceInt32 MargeFontAndBgJob::Run(void)
{
	if (m_canceled || m_bgSurface.get() == NULL)
		return -1;

	SceInt32 bgWidth = m_bgSurface->GetWidth();
	SceInt32 bgHeight = m_bgSurface->GetHeight();
	if (bgWidth <= 0 || bgHeight <= 0)
		return -1;

	graph::SurfacePool *pool = gutil::GetDefaultSurfacePool();
	if (pool == NULL && g_pocketStationPlugin != NULL)
		pool = g_pocketStationPlugin->m_surface_pool;
	if (pool == NULL) {
		m_mergedSurface = m_bgSurface;
		return SCE_OK;
	}

	size_t thumbBytes = (size_t)(kBgThumbWidth * kBgThumbHeight * 4);
	SceUInt8 *thumbBuf = (SceUInt8 *)::operator new(thumbBytes);
	if (thumbBuf == NULL) {
		m_mergedSurface = m_bgSurface;
		return SCE_OK;
	}
	sce_paf_memset(thumbBuf, 0, thumbBytes);

	const void *bgSrc = m_bgSurface->GetMemory();
	if (bgSrc != NULL) {
		SceInt32 bgStride = m_bgSurface->PixelsToBytes(m_bgSurface->GetStride());
		SceInt32 copyW = (bgWidth < kBgThumbWidth) ? bgWidth : kBgThumbWidth;
		SceInt32 copyH = (bgHeight < kBgThumbHeight) ? bgHeight : kBgThumbHeight;
		for (SceInt32 row = 0; row < copyH; ++row) {
			if (m_canceled) {
				::operator delete(thumbBuf);
				return -1;
			}
			sce_paf_memcpy(thumbBuf + (row * kBgThumbWidth * 4),
				(const SceUInt8 *)bgSrc + (row * bgStride),
				(size_t)(copyW * 4));
		}
	}

	image::ImageExtent thumbExtent(kBgThumbWidth, kBgThumbHeight);
	common::SharedPtr<image::Image> bgImage = image::Image::CreateFromBuffer(
		thumbBuf, thumbBytes, NULL, 0, (uint32_t)(kBgThumbWidth * 4),
		thumbExtent, ImageMode_RGBA8888, NULL);

	if (bgImage.get() != NULL) {
		uint32_t pitchAlign = bgImage->GetPitchAlign();
		(void)pitchAlign;

		if (m_fontSurface.get() != NULL && m_fontSurface->GetMemory() != NULL) {
			size_t stripeBytes = (size_t)(kFontStripeWidth * kFontStripeHeight * 4);
			SceUInt8 *stripeBuf = (SceUInt8 *)::operator new(stripeBytes);
			if (stripeBuf != NULL) {
				const SceUInt8 *fontMem =
					(const SceUInt8 *)m_fontSurface->GetMemory();
				SceInt32 fontStride = m_fontSurface->PixelsToBytes(
					m_fontSurface->GetStride());
				SceInt32 fontH = m_fontSurface->GetHeight();
				SceInt32 copyH = (fontH < kFontStripeHeight)
					? fontH : kFontStripeHeight;
				sce_paf_memset(stripeBuf, 0, stripeBytes);
				for (SceInt32 row = 0; row < copyH; ++row) {
					SceInt32 copyBytes = kFontStripeWidth * 4;
					if (fontStride < copyBytes)
						copyBytes = fontStride;
					sce_paf_memcpy(
						stripeBuf + (row * kFontStripeWidth * 4),
						fontMem + (row * fontStride),
						(size_t)copyBytes);
				}

				image::ImageExtent stripeExtent(
					kFontStripeWidth, kFontStripeHeight);
				common::SharedPtr<image::Image> stripeImage =
					image::Image::CreateFromBuffer(
						stripeBuf, stripeBytes, NULL, 0,
						(uint32_t)(kFontStripeWidth * 4),
						stripeExtent, ImageMode_RGBA8888, NULL);
				if (stripeImage.get() != NULL) {
					image::ImageExtent scaledExtent(kBgThumbWidth, 24);
					common::SharedPtr<image::Image> scaledStripe =
						stripeImage->Resize(scaledExtent,
							image::ImageResizeType_Linear);
					if (scaledStripe.get() != NULL) {
						image::ImageBuffer fontOut =
							scaledStripe->ToBuffer(false);
						const SceUInt8 *srcPx =
							(const SceUInt8 *)fontOut.buff;
						if (srcPx != NULL) {
							SceInt32 dstStartY = kBgThumbHeight - 28;
							for (SceInt32 row = 0; row < 24; ++row) {
								if (m_canceled)
									break;
								SceUInt8 *dstRow = thumbBuf +
									((dstStartY + row) * kBgThumbWidth * 4);
								const SceUInt8 *srcRow = srcPx +
									(row * kBgThumbWidth * 4);
								for (SceInt32 col = 0; col < kBgThumbWidth; ++col) {
									SceUInt32 alpha = srcRow[col * 4 + 3];
									if (alpha == 0)
										continue;
									SceUInt32 invAlpha = 255u - alpha;
									for (SceInt32 ch = 0; ch < 3; ++ch) {
										dstRow[col * 4 + ch] = (SceUInt8)(
											(srcRow[col * 4 + ch] * alpha +
											 dstRow[col * 4 + ch] * invAlpha) / 255u);
									}
									SceUInt32 outAlpha = alpha +
										((dstRow[col * 4 + 3] * invAlpha) / 255u);
									dstRow[col * 4 + 3] =
										(outAlpha > 255u) ? 255u : (SceUInt8)outAlpha;
								}
							}
						}
						scaledStripe->UnLoad();
					}
					stripeImage->UnLoad();
				}
				::operator delete(stripeBuf);
			}
		}

		ImageMode mode = bgImage->GetMode();
		ImageOrder order = bgImage->GetOrder();
		graph::Surface *dstSurf = new graph::Surface(pool, kBgThumbWidth, kBgThumbHeight,
			mode, order, false, 1, 0);
		if (dstSurf != NULL) {
			intrusive_ptr<graph::Surface> dstPtr(dstSurf);
			dstPtr->Copy(0, thumbBuf, ImageOrder_Linear,
				dstPtr->PixelsToBytes(kBgThumbWidth), -1);
			m_mergedSurface = dstPtr;
		}
		bgImage->UnLoad();
	}

	::operator delete(thumbBuf);
	if (m_mergedSurface.get() == NULL)
		m_mergedSurface = m_bgSurface;
	return SCE_OK;
}

void MargeFontAndBgJob::Finish(SceInt32 result)
{
	if (m_canceled || result != SCE_OK || m_targetWidget == NULL)
		return;
	if (m_mergedSurface.get() != NULL)
		m_targetWidget->SetTexture(m_mergedSurface);
	else if (m_bgSurface.get() != NULL)
		m_targetWidget->SetTexture(m_bgSurface);
}

/*
 * Top Menu ListView ItemFactory supporting all 5 RCO templates:
 * list_item_01_template, list_item_03_template, list_item_03i_template,
 * list_item_04_template, list_item_label_template.
 */
struct TopMenuItemClickCtx {
	PocketStationMenu *menu;
	PocketStationTopMenuAction action;
	ui::Widget *anchor;
};

class PocketStationTopMenuItemFactory : public ui::listview::ItemFactory {
public:
	PocketStationTopMenuItemFactory(Plugin *plugin, PocketStationMenu *menu)
		: m_plugin(plugin)
		, m_menu(menu)
	{
	}

	virtual ~PocketStationTopMenuItemFactory()
	{
	}

	static void OnItemButtonDecide(SceInt32 eventId, ui::Handler *handler,
		ui::Event *ev, void *userData)
	{
		(void)eventId;
		(void)ev;
		TopMenuItemClickCtx *ctx = (TopMenuItemClickCtx *)userData;
		if (ctx != NULL && ctx->menu != NULL) {
			ui::Widget *anchor = (ctx->anchor != NULL)
				? ctx->anchor : (ui::Widget *)handler;
			ctx->menu->HandleTopMenuAction(ctx->action, anchor);
		}
	}

	static const char *GetTemplateIdForStyle(PocketStationCellStyle style)
	{
		switch (style) {
		case POCS_CELL_STYLE_SINGLE:
			return "list_item_01_template";
		case POCS_CELL_STYLE_TWO_LINE:
			return "list_item_03_template";
		case POCS_CELL_STYLE_INDICATOR:
			return "list_item_03i_template";
		case POCS_CELL_STYLE_FOUR_LINE:
			return "list_item_04_template";
		case POCS_CELL_STYLE_HEADER_LABEL:
			return "list_item_label_template";
		default:
			return "list_item_01_template";
		}
	}

	static const char *GetRootNameForStyle(PocketStationCellStyle style)
	{
		switch (style) {
		case POCS_CELL_STYLE_SINGLE:
			return "list_item01";
		case POCS_CELL_STYLE_TWO_LINE:
			return "list_item03";
		case POCS_CELL_STYLE_INDICATOR:
			return "list_item03";
		case POCS_CELL_STYLE_FOUR_LINE:
			return "list_item04";
		case POCS_CELL_STYLE_HEADER_LABEL:
			return "list_item_label";
		default:
			return "list_item01";
		}
	}

	virtual ui::ListItem *Create(CreateParam &param)
	{
		if (m_plugin == NULL || m_menu == NULL || param.m_parent == NULL)
			return NULL;
		const vector<PocketStationMenuItemSpec> &items = m_menu->GetTopMenuItems();
		if (param.m_cell < 0 || (size_t)param.m_cell >= items.size())
			return NULL;

		const PocketStationMenuItemSpec &spec = items[param.m_cell];
		switch (spec.style) {
		case POCS_CELL_STYLE_SINGLE:
			return PocketStationBuildSingleLineItem(m_plugin, param.m_parent,
				param.m_list_view, param.m_segment, param.m_cell, spec, m_menu);
		case POCS_CELL_STYLE_TWO_LINE:
			return PocketStationBuildTwoLineItem(m_plugin, param.m_parent,
				param.m_list_view, param.m_segment, param.m_cell, spec, m_menu);
		case POCS_CELL_STYLE_INDICATOR:
			return PocketStationBuildIndicatorItem(m_plugin, param.m_parent,
				param.m_list_view, param.m_segment, param.m_cell, spec, m_menu);
		case POCS_CELL_STYLE_FOUR_LINE:
			return PocketStationBuildFourLineItem(m_plugin, param.m_parent,
				param.m_list_view, param.m_segment, param.m_cell, spec, m_menu);
		case POCS_CELL_STYLE_HEADER_LABEL:
			return PocketStationBuildHeaderLabelItem(m_plugin, param.m_parent,
				param.m_list_view, param.m_segment, param.m_cell, spec);
		default:
			return PocketStationBuildSingleLineItem(m_plugin, param.m_parent,
				param.m_list_view, param.m_segment, param.m_cell, spec, m_menu);
		}
	}

	virtual void Start(StartParam &param)
	{
		if (param.m_item == NULL || m_menu == NULL)
			return;
		const vector<PocketStationMenuItemSpec> &items = m_menu->GetTopMenuItems();
		if (param.m_cell < 0 || (size_t)param.m_cell >= items.size())
			return;
		const PocketStationMenuItemSpec &spec = items[param.m_cell];
		PocketStationUpdateMultiLineText(param.m_item, spec);
		PocketStationUpdateListItemVisuals(param.m_item, spec, spec.enabled);
	}

private:
	Plugin *m_plugin;
	PocketStationMenu *m_menu;
};

/*
 * Correspondent Peer ListView ItemFactory using list_item_03i_template (0x8101801C)
 */
struct PeerItemClickCtx {
	PocketStationMenu *menu;
	SceUInt32 index;
};

class PocketStationCorrespondentItemFactory : public ui::listview::ItemFactory {
public:
	PocketStationCorrespondentItemFactory(Plugin *plugin, PocketStationMenu *menu)
		: m_plugin(plugin)
		, m_menu(menu)
	{
	}

	virtual ~PocketStationCorrespondentItemFactory()
	{
	}

	static void OnPeerButtonDecide(SceInt32 eventId, ui::Handler *handler,
		ui::Event *ev, void *userData)
	{
		(void)eventId;
		(void)handler;
		(void)ev;
		PeerItemClickCtx *ctx = (PeerItemClickCtx *)userData;
		if (ctx != NULL && ctx->menu != NULL)
			ctx->menu->HandleCorrespondentSelected(ctx->index);
	}

	virtual ui::ListItem *Create(CreateParam &param)
	{
		if (m_plugin == NULL || m_menu == NULL || param.m_parent == NULL)
			return NULL;
		const vector<PocketStationCorrespondentEntry> &peers =
			m_menu->GetCorrespondents();
		if (param.m_cell < 0 || (size_t)param.m_cell >= peers.size())
			return NULL;

		const PocketStationCorrespondentEntry &peer = peers[param.m_cell];
		Plugin::TemplateOpenParam tplParam;
		m_plugin->TemplateOpen(param.m_parent, IDParam("list_item_03i_template"),
			tplParam);
		ui::Widget *itemWidget = param.m_parent->FindChild(IDParam("list_item03"), 0);
		if (itemWidget == NULL)
			return NULL;

		if (param.m_list_view != NULL) {
			math::v4 cellSize = param.m_list_view->GetCellSize(
				param.m_segment, param.m_cell);
			itemWidget->SetSize(cellSize);
			itemWidget->SetAdjust(0, 0, 0);
		}

		ui::Text *firstText = FindTextWidget(itemWidget, "list_item_1st_text");
		if (firstText != NULL)
			firstText->SetString(peer.peerName);

		ui::Text *secondText = FindTextWidget(itemWidget, "list_item_2nd_text");
		if (secondText != NULL) {
			if (peer.gameTitle.size() != 0)
				secondText->SetString(peer.gameTitle);
			else
				secondText->SetString(wstring());
		}

		ui::Plane *ind = FindPlaneWidget(itemWidget, "list_indicator_on");
		if (ind != NULL)
			ind->SetMetaAlpha(peer.connected ? 1.0f : 0.0f);

		ui::Button *btn = FindButtonWidget(itemWidget, "list_item_button");
		if (btn != NULL) {
			PeerItemClickCtx *ctx = new PeerItemClickCtx();
			ctx->menu = m_menu;
			ctx->index = (SceUInt32)param.m_cell;
			btn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
				new ui::EventCBListener(OnPeerButtonDecide, ctx), false);
		}

		if (itemWidget->IsInherit(ui::ListItem::TypeName()))
			return (ui::ListItem *)itemWidget;
		return (ui::ListItem *)itemWidget;
	}

	virtual void Start(StartParam &param)
	{
		if (param.m_item == NULL || m_menu == NULL)
			return;
		const vector<PocketStationCorrespondentEntry> &peers =
			m_menu->GetCorrespondents();
		if (param.m_cell < 0 || (size_t)param.m_cell >= peers.size())
			return;
		const PocketStationCorrespondentEntry &peer = peers[param.m_cell];
		ui::Text *firstText = FindTextWidget(param.m_item, "list_item_1st_text");
		if (firstText != NULL)
			firstText->SetString(peer.peerName);
		ui::Text *secondText = FindTextWidget(param.m_item, "list_item_2nd_text");
		if (secondText != NULL)
			secondText->SetString(peer.gameTitle);
		ui::Plane *ind = FindPlaneWidget(param.m_item, "list_indicator_on");
		if (ind != NULL)
			ind->SetMetaAlpha(peer.connected ? 1.0f : 0.0f);
	}

private:
	Plugin *m_plugin;
	PocketStationMenu *m_menu;
};

ui::ListItem *PocketStationBuildSingleLineItem(Plugin *plugin, ui::Widget *parent,
	ui::ListView *listView, SceInt32 segment, SceInt32 cell,
	const PocketStationMenuItemSpec &spec, PocketStationMenu *menu)
{
	if (plugin == NULL || parent == NULL)
		return NULL;
	Plugin::TemplateOpenParam tplParam;
	plugin->TemplateOpen(parent, IDParam("list_item_01_template"), tplParam);
	ui::Widget *itemW = parent->FindChild(IDParam("list_item01"), 0);
	if (itemW == NULL)
		return NULL;

	if (listView != NULL) {
		math::v4 cellSize = listView->GetCellSize(segment, cell);
		itemW->SetSize(cellSize);
		itemW->SetAdjust(0, 0, 0);
	}

	ui::Text *firstText = FindTextWidget(itemW, "list_item_1st_text");
	if (firstText != NULL) {
		if (spec.titleText.size() != 0)
			firstText->SetString(spec.titleText);
		else if (spec.titleResHash != 0) {
			const wchar_t *res = plugin->GetString(IDParam(spec.titleResHash));
			if (res != NULL)
				firstText->SetString(wstring(res, sce_paf_wcslen(res)));
		}
		firstText->SetMetaAlpha(spec.enabled ? 1.0f : 0.35f);
	}

	ui::Button *btn = FindButtonWidget(itemW, "list_item_button");
	if (btn != NULL) {
		TopMenuItemClickCtx *ctx = new TopMenuItemClickCtx();
		ctx->menu = menu;
		ctx->action = spec.action;
		ctx->anchor = btn;
		btn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
			new ui::EventCBListener(
				PocketStationTopMenuItemFactory::OnItemButtonDecide, ctx), false);
		btn->SetGestureMask(spec.enabled ? 0xFFFFFFFFu : 0u, false);
		btn->SetMetaAlpha(spec.enabled ? 1.0f : 0.35f);
	}

	if (itemW->IsInherit(ui::ListItem::TypeName()))
		return (ui::ListItem *)itemW;
	return (ui::ListItem *)itemW;
}

ui::ListItem *PocketStationBuildTwoLineItem(Plugin *plugin, ui::Widget *parent,
	ui::ListView *listView, SceInt32 segment, SceInt32 cell,
	const PocketStationMenuItemSpec &spec, PocketStationMenu *menu)
{
	if (plugin == NULL || parent == NULL)
		return NULL;
	Plugin::TemplateOpenParam tplParam;
	plugin->TemplateOpen(parent, IDParam("list_item_03_template"), tplParam);
	ui::Widget *itemW = parent->FindChild(IDParam("list_item03"), 0);
	if (itemW == NULL)
		return NULL;

	if (listView != NULL) {
		math::v4 cellSize = listView->GetCellSize(segment, cell);
		itemW->SetSize(cellSize);
		itemW->SetAdjust(0, 0, 0);
	}

	ui::Text *firstText = FindTextWidget(itemW, "list_item_1st_text");
	if (firstText != NULL) {
		if (spec.titleText.size() != 0)
			firstText->SetString(spec.titleText);
		else if (spec.titleResHash != 0) {
			const wchar_t *res = plugin->GetString(IDParam(spec.titleResHash));
			if (res != NULL)
				firstText->SetString(wstring(res, sce_paf_wcslen(res)));
		}
		firstText->SetMetaAlpha(spec.enabled ? 1.0f : 0.35f);
	}

	ui::Text *secondText = FindTextWidget(itemW, "list_item_2nd_text");
	if (secondText != NULL) {
		if (spec.subText.size() != 0)
			secondText->SetString(spec.subText);
		else if (spec.subResHash != 0) {
			const wchar_t *res = plugin->GetString(IDParam(spec.subResHash));
			if (res != NULL)
				secondText->SetString(wstring(res, sce_paf_wcslen(res)));
		}
		secondText->SetMetaAlpha(spec.enabled ? 1.0f : 0.35f);
	}

	ui::Button *btn = FindButtonWidget(itemW, "list_item_button");
	if (btn != NULL) {
		TopMenuItemClickCtx *ctx = new TopMenuItemClickCtx();
		ctx->menu = menu;
		ctx->action = spec.action;
		ctx->anchor = btn;
		btn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
			new ui::EventCBListener(
				PocketStationTopMenuItemFactory::OnItemButtonDecide, ctx), false);
		btn->SetGestureMask(spec.enabled ? 0xFFFFFFFFu : 0u, false);
		btn->SetMetaAlpha(spec.enabled ? 1.0f : 0.35f);
	}

	if (itemW->IsInherit(ui::ListItem::TypeName()))
		return (ui::ListItem *)itemW;
	return (ui::ListItem *)itemW;
}

ui::ListItem *PocketStationBuildIndicatorItem(Plugin *plugin, ui::Widget *parent,
	ui::ListView *listView, SceInt32 segment, SceInt32 cell,
	const PocketStationMenuItemSpec &spec, PocketStationMenu *menu)
{
	if (plugin == NULL || parent == NULL)
		return NULL;
	Plugin::TemplateOpenParam tplParam;
	plugin->TemplateOpen(parent, IDParam("list_item_03i_template"), tplParam);
	ui::Widget *itemW = parent->FindChild(IDParam("list_item03"), 0);
	if (itemW == NULL)
		return NULL;

	if (listView != NULL) {
		math::v4 cellSize = listView->GetCellSize(segment, cell);
		itemW->SetSize(cellSize);
		itemW->SetAdjust(0, 0, 0);
	}

	ui::Text *firstText = FindTextWidget(itemW, "list_item_1st_text");
	if (firstText != NULL) {
		if (spec.titleText.size() != 0)
			firstText->SetString(spec.titleText);
		else if (spec.titleResHash != 0) {
			const wchar_t *res = plugin->GetString(IDParam(spec.titleResHash));
			if (res != NULL)
				firstText->SetString(wstring(res, sce_paf_wcslen(res)));
		}
		firstText->SetMetaAlpha(spec.enabled ? 1.0f : 0.35f);
	}

	ui::Text *secondText = FindTextWidget(itemW, "list_item_2nd_text");
	if (secondText != NULL) {
		if (spec.subText.size() != 0)
			secondText->SetString(spec.subText);
		secondText->SetMetaAlpha(spec.enabled ? 1.0f : 0.35f);
	}

	ui::Plane *indicator = FindPlaneWidget(itemW, "list_indicator_on");
	if (indicator != NULL) {
		indicator->SetMetaAlpha(spec.indicatorOn ? 1.0f : 0.0f);
		indicator->SetSize(math::v4(110.0f, 32.0f, 0.0f, 0.0f));
	}

	ui::Button *btn = FindButtonWidget(itemW, "list_item_button");
	if (btn != NULL) {
		TopMenuItemClickCtx *ctx = new TopMenuItemClickCtx();
		ctx->menu = menu;
		ctx->action = spec.action;
		ctx->anchor = btn;
		btn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
			new ui::EventCBListener(
				PocketStationTopMenuItemFactory::OnItemButtonDecide, ctx), false);
		btn->SetGestureMask(spec.enabled ? 0xFFFFFFFFu : 0u, false);
		btn->SetMetaAlpha(spec.enabled ? 1.0f : 0.35f);
	}

	if (itemW->IsInherit(ui::ListItem::TypeName()))
		return (ui::ListItem *)itemW;
	return (ui::ListItem *)itemW;
}

ui::ListItem *PocketStationBuildFourLineItem(Plugin *plugin, ui::Widget *parent,
	ui::ListView *listView, SceInt32 segment, SceInt32 cell,
	const PocketStationMenuItemSpec &spec, PocketStationMenu *menu)
{
	if (plugin == NULL || parent == NULL)
		return NULL;
	Plugin::TemplateOpenParam tplParam;
	plugin->TemplateOpen(parent, IDParam("list_item_04_template"), tplParam);
	ui::Widget *itemW = parent->FindChild(IDParam("list_item04"), 0);
	if (itemW == NULL)
		return NULL;

	if (listView != NULL) {
		math::v4 cellSize = listView->GetCellSize(segment, cell);
		itemW->SetSize(cellSize);
		itemW->SetAdjust(0, 0, 0);
	}

	PocketStationUpdateMultiLineText(itemW, spec);
	PocketStationUpdateListItemVisuals(itemW, spec, spec.enabled);

	ui::Button *btn = FindButtonWidget(itemW, "list_item_button");
	if (btn != NULL) {
		TopMenuItemClickCtx *ctx = new TopMenuItemClickCtx();
		ctx->menu = menu;
		ctx->action = spec.action;
		ctx->anchor = btn;
		btn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
			new ui::EventCBListener(
				PocketStationTopMenuItemFactory::OnItemButtonDecide, ctx), false);
		btn->SetGestureMask(spec.enabled ? 0xFFFFFFFFu : 0u, false);
	}

	if (itemW->IsInherit(ui::ListItem::TypeName()))
		return (ui::ListItem *)itemW;
	return (ui::ListItem *)itemW;
}

ui::ListItem *PocketStationBuildHeaderLabelItem(Plugin *plugin, ui::Widget *parent,
	ui::ListView *listView, SceInt32 segment, SceInt32 cell,
	const PocketStationMenuItemSpec &spec)
{
	if (plugin == NULL || parent == NULL)
		return NULL;
	Plugin::TemplateOpenParam tplParam;
	plugin->TemplateOpen(parent, IDParam("list_item_label_template"), tplParam);
	ui::Widget *itemW = parent->FindChild(IDParam("list_item_label"), 0);
	if (itemW == NULL)
		return NULL;

	if (listView != NULL) {
		math::v4 cellSize = listView->GetCellSize(segment, cell);
		itemW->SetSize(cellSize);
		itemW->SetAdjust(0, 0, 0);
	}

	ui::Plane *labelPlane = FindPlaneWidget(itemW, "list_item_label_plane");
	if (labelPlane != NULL)
		labelPlane->SetMetaAlpha(1.0f);

	ui::Text *firstText = FindTextWidget(itemW, "list_item_1st_text");
	if (firstText != NULL) {
		if (spec.titleText.size() != 0)
			firstText->SetString(spec.titleText);
		else if (spec.titleResHash != 0) {
			const wchar_t *res = plugin->GetString(IDParam(spec.titleResHash));
			if (res != NULL)
				firstText->SetString(wstring(res, sce_paf_wcslen(res)));
		}
		firstText->SetMetaAlpha(1.0f);
	}

	if (itemW->IsInherit(ui::ListItem::TypeName()))
		return (ui::ListItem *)itemW;
	return (ui::ListItem *)itemW;
}

ui::listview::ItemFactory *CreatePocketStationTopMenuFactory(Plugin *plugin,
	PocketStationMenu *menu)
{
	return new PocketStationTopMenuItemFactory(plugin, menu);
}

ui::listview::ItemFactory *CreatePocketStationCorrespondentFactory(Plugin *plugin,
	PocketStationMenu *menu)
{
	return new PocketStationCorrespondentItemFactory(plugin, menu);
}

/* Busy dialog decorator for screenshot & disconnect dialogs (0x8101943C / 0x81019750) */
void PocketStationDecorateBusyDialog(SceInt32 dialogId, PocketStationDialogKind kind,
	Plugin *plugin)
{
	if (dialogId < 0 || plugin == NULL)
		return;
	if (kind != POCS_DLG_SCREENSHOT_BUSY && kind != POCS_DLG_DISCONNECT_BUSY)
		return;

	const char *indicatorId = (kind == POCS_DLG_SCREENSHOT_BUSY)
		? "screenshot_busy_indicator" : "disconnect_busy_indicator";

	ui::Widget *boxPart = SceCommonGuiDialog_8947FC23(dialogId, 1);
	if (boxPart == NULL)
		return;

	math::v4 boxSize = *boxPart->GetSize(0);
	float targetWidth = (boxSize.extract_x() > kBusyBoxWidth)
		? boxSize.extract_x() : kBusyBoxWidth;
	float targetHeight = (boxSize.extract_y() > kBusyBoxHeight)
		? boxSize.extract_y() : kBusyBoxHeight;
	boxPart->SetSize(math::v4(targetWidth, targetHeight, 0.0f, 0.0f));

	ui::Widget *msgText = SceCommonGuiDialog_8947FC23(dialogId, 2);
	math::v2 bounds(0.0f, 0.0f);
	if (msgText != NULL && msgText->IsInherit(ui::Text::TypeName()))
		((ui::Text *)msgText)->GetBounds(bounds);

	ui::Widget *existing = boxPart->FindChild(IDParam(indicatorId), 0);
	ui::Widget *busyWidget = existing;
	if (busyWidget == NULL) {
		busyWidget = plugin->CreateWidget(boxPart, "busyindicator",
			IDParam(indicatorId), IDParam("style_busyindicator"));
	}
	if (busyWidget != NULL && busyWidget->IsInherit(ui::BusyIndicator::TypeName())) {
		ui::BusyIndicator *busy = (ui::BusyIndicator *)busyWidget;
		busy->SetSize(math::v4(48.0f, 48.0f, 0.0f, 0.0f));
		busy->SetPos(math::v4(0.0f,
			-(bounds.extract_y() * 0.5f + kBusyIndicatorOffset), 0.0f, 0.0f));
		busy->SetAlign(1, 1, 0, NULL);
		busy->SetMetaAlpha(1.0f);
		busy->Start();
	}
}
