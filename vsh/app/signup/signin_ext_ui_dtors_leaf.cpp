/*
 * signin_ext_ui_dtors_leaf.cpp: inline destructor emission for signin_ext
 * UI leaf classes (matches Sony full D0/D1 bodies with out-of-line callers).
 */
#define PAF_VECTOR_INLINE_WSTRING_DTOR
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string.h>
#include <std/string>
#include <std/vector>
#include <common/shared_ptr.h>
#include <plugin.h>
#include <versatileparam/idparam.h>
#include <widget/core/widget.h>
#include <widget/w_rich_text.h>
#include <widget/w_text_box.h>
#include "signin_ext_internal.h"

using namespace paf;
using namespace paf::common;
using namespace paf::ui;

DialogBase::DialogBase()
	: m_pageId(0U),
	  m_commonDialogId(-1),
	  m_parentScene(NULL),
	  m_scene(NULL),
	  m_panel(NULL)
{
}

SceneBase::SceneBase() : m_finishCallback(NULL), m_result(0x7FFFFFFF)
{
}

SceneBase::~SceneBase()
{
}

PageBase::PageBase(const IDParam &pageId)
	: SceneBase(), m_pageId(pageId), m_scene(NULL)
{
}

PageBase::~PageBase()
{
}

FieldLabel::~FieldLabel()
{
}

FooterBar::~FooterBar()
{
	if (m_onButton != NULL) {
		delete m_onButton;
		m_onButton = NULL;
	}
}

TextBoxController::~TextBoxController()
{
	if (m_onCommit != NULL)
		delete m_onCommit;
}

HeaderBar::~HeaderBar()
{
}

RichTextController::~RichTextController()
{
	if (m_onStatus != NULL)
		delete m_onStatus;
}
