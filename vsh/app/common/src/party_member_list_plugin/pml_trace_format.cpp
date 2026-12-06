/*
 * ScePmlTrace: message formatting, the reload state and the appender list.
 */
#include "party_member_list_internal.h"

using namespace paf;

vector<PmlTraceAppender *> g_pmlTraceAppenders;

string PmlTraceFormat(const char *fmt, ...)
{
	va_list args;
	char sizeProbe[4];

	va_start(args, fmt);
	int len = sce_paf_vsnprintf(sizeProbe, 0, fmt, args) + 1;
	char *buf = (char *)::operator new((size_t)len);
	if (buf != NULL) {
		for (size_t i = 0; i < (size_t)len; ++i)
			buf[i] = '\0';
	}
	sce_paf_vsnprintf(buf, (size_t)len, fmt, args);
	va_end(args);

	string result(buf);
	if (buf != NULL)
		::operator delete(buf);
	return result;
}

/* ---- PmlTraceReloadState ---- */

PmlTraceReloadState::PmlTraceReloadState(SceInt32 flags, const vector<SceInt32> &levels)
	: m_flags(flags), m_levels(levels)
{
}

PmlTraceReloadState::~PmlTraceReloadState()
{
}
