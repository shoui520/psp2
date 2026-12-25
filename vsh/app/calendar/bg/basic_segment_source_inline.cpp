/*
 * SceCalendarBg (vs0:app/NPXS10092/eboot.bin): Sony linked BasicSegmentSource's
 * static kEmptyCellSource (0x810caa26, 0x810de3ec, 0x810de41c) with RefObj::Release
 * inlined into intrusive_ptr<CellSource>::~intrusive_ptr (NPXS10092 does not import
 * paf::common::RefObj::Release).
 */
#include "filelist/filelist_internal.h"

inline int32_t paf::common::RefObj::Release()
{
	int32_t count = sceAtomicDecrement32AcqRel(&m_ref_count) - 1;
	if (count == 0)
		delete this;
	return count;
}

#include "filelist/basic_segment_source.cpp"
