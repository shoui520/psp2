/*
 * signup_row_base.cpp: shared form-row base destructor, kept out-of-line so
 * row destructors call it rather than inlining its member teardown.
 */
#include "signup_ui_rows.h"

InputRow::InputRow()
{
}

InputRow::~InputRow()
{
}
