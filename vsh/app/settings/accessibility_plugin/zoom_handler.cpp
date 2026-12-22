/*
 * SceSettings AccessibilityPageHandler base & ZoomHandler (0x81014b20..0x810155fc CEX).
 */
#include <std/string>
#include <std/string.h>
#include <widget/w_box.h>
#include <widget/w_plane.h>
#include <widget/w_text.h>
#include <system/system.h>
#include <inputdevice/pad.h>
#include <locale_format/locale_format.h>
#include "accessibility_plugin.h"

using namespace paf;

#define RCO_ID_MSG_MOVE_VB		0x86D7A92Cu
#define RCO_ID_MSG_ZOOM_COMBO		0x63A47EB9u
#define RCO_ID_MSG_ZOOM			0x79499DC9u
#define RCO_ID_MSG_ACC_CANCEL_ZOOM	0x9126A897u

#define RCO_ID_TEX_ZOOM_VITA_O		0xCA3D9FCBu
#define RCO_ID_TEX_ZOOM_VITA_X		0x19FDE058u
#define RCO_ID_TEX_ZOOM_DS3_O		0x3C579A48u
#define RCO_ID_TEX_ZOOM_DS3_X		0xBBCC4DF7u
#define RCO_ID_TEX_ZOOM_DS4_O		0x1B668378u
#define RCO_ID_TEX_ZOOM_DS4_X		0x9432167Au

AccessibilityPageHandler::AccessibilityPageHandler(Plugin *plugin)
	: m_plugin(plugin)
{
}

AccessibilityPageHandler::~AccessibilityPageHandler()
{
}

void AccessibilityPageHandler::onStartPageTransition(const char *pageId, SceInt32 type, ui::Scene *page)
{
	(void)pageId;
	(void)type;
	(void)page;
}

void AccessibilityPageHandler::onPageActivate(const char *pageId, SceInt32 type, ui::Scene *page)
{
	(void)pageId;
	(void)type;
	(void)page;
}

void AccessibilityPageHandler::onPageDeactivate(const char *pageId, SceInt32 type, ui::Scene *page)
{
	(void)pageId;
	(void)type;
	(void)page;
}

SceInt32 AccessibilityPageHandler::onCheckVisible(const char *elementId, bool *visible)
{
	(void)elementId;
	(void)visible;
	return 0;
}

SceInt32 AccessibilityPageHandler::onPreCreate(const char *elementId, Element *element)
{
	(void)elementId;
	(void)element;
	return 0;
}

SceInt32 AccessibilityPageHandler::onPostCreate(const char *elementId, ui::Widget *widget)
{
	(void)elementId;
	(void)widget;
	return 0;
}

SceInt32 AccessibilityPageHandler::onPress(const char *elementId, const char *newValue, ui::Widget *widget)
{
	(void)elementId;
	(void)newValue;
	(void)widget;
	return 0;
}

SceInt32 AccessibilityPageHandler::onPress2(const char *elementId, const char *newValue, ui::Widget *widget)
{
	(void)elementId;
	(void)newValue;
	(void)widget;
	return 0;
}

void AccessibilityPageHandler::onCustomEvent(SceInt32 event)
{
	(void)event;
}

ZoomHandler::ZoomHandler(Plugin *plugin)
	: AccessibilityPageHandler(plugin)
{
}

ZoomHandler::~ZoomHandler()
{
}

SceInt32 ZoomHandler::onCheckVisible(const char *elementId, bool *visible)
{
	if (sce_paf_strcmp(elementId, "zoom_enable") == 0)
		*visible = true;

	if (sce_paf_strcmp(elementId, "zoom_guide") == 0) {
		int val = 0;
		DataAccessor *accessor = SceSystemSettingsCore_51A8F9FA();
		SceInt32 ret = accessor->getInt("/CONFIG/ACCESSIBILITY/zoom", &val);
		if (ret < 0)
			return ret;
		*visible = (val == 1);
	}
	return 0;
}

void ZoomHandler::createZoomGuide(const GuideParam &param)
{
	ui::Plane *plane = new ui::Plane(param.parent, NULL);
	plane->SetSize(param.size, NULL, 0x10004, 0, 0.0f, NULL, NULL);
	plane->SetAlign(1, plane->m_align_y, plane->m_align_z, NULL);
	plane->SetPos(param.pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);

	intrusive_ptr<graph::Surface> tex;
	int buttonAssign = 1;
	DataAccessor *accessor = SceSystemSettingsCore_51A8F9FA();
	accessor->getInt("/CONFIG/SYSTEM/button_assign", &buttonAssign);
	if (buttonAssign != 0)
		tex = m_plugin->GetTexture(param.texCircleOk);
	else
		tex = m_plugin->GetTexture(param.texCrossOk);
	plane->SetTexture(tex);

	ui::Text *moveText = new ui::Text(plane, NULL);
	moveText->SetStyleAttribute(graph::TextStyleAttribute_Point, 0, 0, math::v2(22.0f, 22.0f));
	moveText->SetStyleAttribute(graph::TextStyleAttribute_Bold, 0, 0, true);
	moveText->SetLayoutAttribute(graph::TextLayoutAttribute_AlignX, 2);
	if (system::Model::GetType() == 1)
		moveText->SetAlign(2, 5, 0, NULL);
	else
		moveText->SetAlign(moveText->m_align_x, 8, moveText->m_align_z, NULL);
	moveText->SetAdjust(2, 2, 0);
	moveText->SetPos(param.movePos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
	wstring moveStr(m_plugin->GetString(IDParam("", RCO_ID_MSG_MOVE_VB)));
	moveText->SetString(moveStr);

	ui::Text *zoomText = new ui::Text(plane, NULL);
	zoomText->SetStyleAttribute(graph::TextStyleAttribute_Point, 0, 0, math::v2(22.0f, 22.0f));
	zoomText->SetStyleAttribute(graph::TextStyleAttribute_Bold, 0, 0, true);
	zoomText->SetLayoutAttribute(graph::TextLayoutAttribute_AlignX, 1);
	zoomText->SetAlign(zoomText->m_align_x, 5, zoomText->m_align_z, NULL);
	zoomText->SetAdjust(2, 2, 0);
	const wchar_t *comboFmt = m_plugin->GetString(IDParam("", RCO_ID_MSG_ZOOM_COMBO));
	wstring formatted = vshFormatMessage(comboFmt, L"0xf892", L"0xf882");
	wstring zoomStr = formatted + m_plugin->GetString(IDParam("", RCO_ID_MSG_ZOOM));
	zoomText->SetString(zoomStr);
	zoomText->SetPos(param.zoomPos, NULL, 0x10000, 0, 0.0f, NULL, NULL);

	ui::Text *cancelText = new ui::Text(plane, NULL);
	cancelText->SetStyleAttribute(graph::TextStyleAttribute_Point, 0, 0, math::v2(22.0f, 22.0f));
	cancelText->SetStyleAttribute(graph::TextStyleAttribute_Bold, 0, 0, true);
	cancelText->SetLayoutAttribute(graph::TextLayoutAttribute_AlignX, 1);
	cancelText->SetAlign(cancelText->m_align_x, 5, cancelText->m_align_z, NULL);
	cancelText->SetAdjust(2, 2, 0);
	wstring cancelStr(m_plugin->GetString(IDParam("", RCO_ID_MSG_ACC_CANCEL_ZOOM)));
	cancelText->SetString(cancelStr);
	cancelText->SetPos(param.cancelPos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
}

SceInt32 ZoomHandler::onPostCreate(const char *elementId, ui::Widget *widget)
{
	if (sce_paf_strcmp(elementId, "zoom_guide") == 0) {
		ui::Box *box = NULL;
		if (widget != NULL && widget->IsInherit(ui::Box::TypeName()))
			box = (ui::Box *)widget;

		box->SetLayoutType(ui::Box::LAYOUT_MANUAL);
		ui::Box::LayoutVars vars = box->GetLayoutVars();
		vars.boundary_mode_x = false;
		vars.boundary_mode_y = false;
		box->SetLayoutVars(vars);

		GuideParam param;
		param.parent = box;
		if (system::Model::GetType() != 0) {
			int port = inputdevice::pad::GetCurrPort();
			int portType = inputdevice::pad::GetPortType(port);
			if (portType == 2) {
				param.size = math::v4(500.0f, 280.0f, 0.0f, 0.0f);
				param.pos = math::v4(-260.0f, -41.0f, 0.0f, 0.0f);
				param.texCircleOk = IDParam("", RCO_ID_TEX_ZOOM_DS4_O);
				param.texCrossOk = IDParam("", RCO_ID_TEX_ZOOM_DS4_X);
				param.movePos = math::v4(-240.0f, -29.0f, 0.0f, 0.0f);
				param.zoomPos = math::v4(86.0f, 136.0f, 0.0f, 0.0f);
				param.cancelPos = math::v4(140.0f, -165.0f, 0.0f, 0.0f);
			}
			if (portType == 1) {
				param.size = math::v4(470.0f, 320.0f, 0.0f, 0.0f);
				param.pos = math::v4(-235.0f, -19.0f, 0.0f, 0.0f);
				param.texCircleOk = IDParam("", RCO_ID_TEX_ZOOM_DS3_O);
				param.texCrossOk = IDParam("", RCO_ID_TEX_ZOOM_DS3_X);
				param.movePos = math::v4(-240.0f, -43.0f, 0.0f, 0.0f);
				param.zoomPos = math::v4(80.0f, -174.0f, 0.0f, 0.0f);
				param.cancelPos = math::v4(142.0f, 147.0f, 0.0f, 0.0f);
			}
		} else {
			param.size = math::v4(500.0f, 290.0f, 0.0f, 0.0f);
			param.pos = math::v4(-249.0f, -41.0f, 0.0f, 0.0f);
			param.texCircleOk = IDParam("", RCO_ID_TEX_ZOOM_VITA_O);
			param.texCrossOk = IDParam("", RCO_ID_TEX_ZOOM_VITA_X);
			param.movePos = math::v4(-249.0f, 117.0f, 0.0f, 0.0f);
			param.zoomPos = math::v4(200.0f, 142.0f, 0.0f, 0.0f);
			param.cancelPos = math::v4(251.0f, -160.0f, 0.0f, 0.0f);
		}
		createZoomGuide(param);
	}
	return 0;
}

SceInt32 ZoomHandler::onPress2(const char *elementId, const char *newValue, ui::Widget *widget)
{
	(void)newValue;
	(void)widget;
	if (sce_paf_strcmp(elementId, "zoom_enable") == 0)
		UIManager::reloadElement("zoom_guide", false);
	return 0;
}
