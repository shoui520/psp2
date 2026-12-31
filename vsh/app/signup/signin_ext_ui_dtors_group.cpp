/*
 * signin_ext_ui_dtors_group.cpp: PasswordInputGroup destructor calls
 * TextFieldRow D1 out-of-line.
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

PasswordInputGroup::~PasswordInputGroup()
{
	if (m_onFieldCommit != NULL)
		delete m_onFieldCommit;
}
