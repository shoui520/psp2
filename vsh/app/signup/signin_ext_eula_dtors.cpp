/*
 * signin_ext_eula_dtors.cpp: inline destructor emission for signin_ext eula
 * dialog classes.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string.h>
#include <versatileparam/idparam.h>
#include <widget/core/widget.h>
#include <widget/w_button_base.h>
#include <widget/w_num_spin.h>
#include <widget/w_spin_base.h>
#include "signin_ext_internal.h"

using namespace paf;
using namespace paf::ui;

TextInputField::~TextInputField()
{
	if (m_buf != NULL) {
		if (m_fieldType == 7)
			sce_paf_memset(m_buf, 0, (SceSize)(2 * m_maxLen + 2));
		delete[] m_buf;
	}
}

DialogBase::~DialogBase()
{
}

NumSpinController::~NumSpinController()
{
	if (m_onChanged != NULL)
		delete m_onChanged;
	if (m_spin != NULL)
		m_spin->DeleteEventListener(SpinBase::CB_VALUE_CHANGED, NULL);
}

DobSelectButton::~DobSelectButton()
{
	if (m_onSelected != NULL)
		delete m_onSelected;
}

ListSelectButton::~ListSelectButton()
{
	if (m_onSelected != NULL)
		delete m_onSelected;
}

TextInputField::TextInputField(int32_t maxLen, int32_t fieldType)
	: m_maxLen(maxLen), m_length(0), m_fieldType(fieldType)
{
	SceSize bytes = (SceSize)(2 * (maxLen + 1));
	m_buf = new wchar_t[maxLen + 1];
	sce_paf_memset(m_buf, 0, bytes);
}
