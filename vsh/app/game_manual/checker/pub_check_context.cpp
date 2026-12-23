#include <stddef.h>
#include "pub_check_context.h"

CheckContext::CheckContext()
{
	m_info = new CheckInfo;
	m_program.clear();
	m_program.m_isFirst = 1;
	m_program.m_hasError = false;
	m_info->clear();
}

CheckContext::~CheckContext()
{
	delete m_info;
	m_info = NULL;
}
