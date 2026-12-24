/*
 * ViewBase (view_base.h).
 */
#include "view_base.h"

using namespace paf;

ViewBase::ViewBase(Plugin *plugin) : m_plugin(plugin), m_root(NULL)
{
}

ViewBase::~ViewBase()
{
}

void ViewBase::Show()
{
}

void ViewBase::Hide()
{
}

void ViewBase::Create(ui::Widget *root)
{
}

void ViewBase::Destroy()
{
}
