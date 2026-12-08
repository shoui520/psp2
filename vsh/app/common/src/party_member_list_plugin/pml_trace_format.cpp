/*
 * ScePmlTrace: message formatting, the reload state and the appender list.
 */
#include "party_member_list_internal.h"

/* the reload state copies its level list out of line */
PAF_VECTOR_NOINLINE_COPY(SceInt32)

using namespace paf;

vector<PmlTraceAppender *> g_pmlTraceAppenders((allocator<PmlTraceAppender *>()));

string PmlTraceFormat(const char *fmt, ...)
{
	va_list args;
	char sizeProbe[4];

	va_start(args, fmt);
	vector<char> buf(sce_paf_vsnprintf(sizeProbe, 0, fmt, args) + 1);
	sce_paf_vsnprintf(&buf[0], buf.size(), fmt, args);
	va_end(args);

	return string(&buf[0]);
}

/* ---- PmlTraceReloadState ---- */

PmlTraceReloadState::PmlTraceReloadState(SceInt32 flags, const vector<SceInt32> &levels)
	: m_flags(flags), m_levels(levels)
{
}

PmlTraceReloadState::~PmlTraceReloadState()
{
}
