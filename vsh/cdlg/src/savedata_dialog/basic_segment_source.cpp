/*
 * basic_segment_source.cpp: BasicSegmentSource (paf::ui::filelist::SegmentSource
 * subclass with queued insert/delete operations).
 */
#include "savedata_filelist.h"
#include <std/string.h>

PAF_VECTOR_NOINLINE_CLEAR(filelist::BasicSegmentSource::PendingOp,
	paf::allocator<filelist::BasicSegmentSource::PendingOp>)
PAF_VECTOR_NOINLINE_PUSH_BACK(filelist::BasicSegmentSource::PendingOp,
	paf::allocator<filelist::BasicSegmentSource::PendingOp>)

extern "C" int64_t ScePafCommon_AC2F3710(void);

namespace filelist {

namespace {

static const char kBasicSegmentSourceTypeName[] = "basic_segment_source";

enum SegmentOpType {
	SEGMENT_OP_INSERT = 0,
	SEGMENT_OP_REMOVE = 1
};

} /* anonymous namespace */

BasicSegmentSource::PendingOp::PendingOp()
	: opType(SEGMENT_OP_REMOVE),
	  index(0),
	  entry()
{
	sce_paf_memset(&option, 0, sizeof(option));
	option.m_header_disappearance = true;
}

BasicSegmentSource::PendingOp::PendingOp(
	int segIndex,
	const paf::common::SharedPtr<SegmentEntry> &segEntry,
	const paf::ui::filelist::SegmentListAccessor::OptionParam &opt)
	: opType(SEGMENT_OP_INSERT),
	  index(segIndex),
	  entry(segEntry),
	  option(opt)
{
}

BasicSegmentSource::~BasicSegmentSource()
{
}

bool BasicSegmentSource::IsInherit(const char *type) const
{
	if (type == kBasicSegmentSourceTypeName)
		return true;
	return paf::ui::filelist::SegmentSource::IsInherit(type);
}

const char *BasicSegmentSource::GetTypeName() const
{
	return kBasicSegmentSourceTypeName;
}

const char *BasicSegmentSource::TypeName()
{
	return kBasicSegmentSourceTypeName;
}

void BasicSegmentSource::InsertSegment(
	int index,
	const paf::intrusive_ptr<paf::ui::filelist::CellSource> &cellSource,
	const paf::ui::filelist::SegmentListAccessor::OptionParam &option)
{
	SegmentEntry *seg = new SegmentEntry();
	if (seg != NULL) {
		seg->segmentId = ScePafCommon_AC2F3710();
		seg->cellSource = cellSource;
	}
	paf::common::SharedPtr<SegmentEntry> entryRef(seg);
	PendingOp op(index, entryRef, option);
	m_pendingOps.push_back(op);
}

void BasicSegmentSource::RemoveSegment(int index)
{
	PendingOp op;
	op.opType = SEGMENT_OP_REMOVE;
	op.index = index;
	m_pendingOps.push_back(op);
}

paf::intrusive_ptr<paf::ui::filelist::CellSource> BasicSegmentSource::GetSegmentCellSource(
	int index)
{
	paf::vector<paf::common::SharedPtr<SegmentEntry> > simulated(m_segments);

	for (paf::vector<PendingOp>::iterator it = m_pendingOps.begin();
	     it != m_pendingOps.end(); ++it) {
		int opIndex = it->index;
		if (it->opType != SEGMENT_OP_INSERT) {
			if (opIndex >= 0 && static_cast<size_t>(opIndex) < simulated.size())
				simulated.erase(simulated.begin() + opIndex);
		} else {
			if (opIndex >= 0 && static_cast<size_t>(opIndex) <= simulated.size())
				simulated.insert(simulated.begin() + opIndex, it->entry);
		}
	}

	if (index < 0 || static_cast<size_t>(index) >= simulated.size())
		return paf::intrusive_ptr<paf::ui::filelist::CellSource>();

	return simulated[static_cast<size_t>(index)]->cellSource;
}

int64_t BasicSegmentSource::GetID(int32_t index)
{
	if (index < 0 || static_cast<size_t>(index) >= m_segments.size())
		return paf::ui::filelist::SegmentSource::GetID(index);
	return m_segments[static_cast<size_t>(index)]->segmentId;
}

bool BasicSegmentSource::IsDirty()
{
	return m_pendingOps.size() != 0;
}

void BasicSegmentSource::Update(paf::ui::filelist::SegmentListAccessor &accessor)
{
	for (paf::vector<PendingOp>::iterator it = m_pendingOps.begin();
	     it != m_pendingOps.end(); ++it) {
		int opIndex = it->index;
		if (it->opType != SEGMENT_OP_INSERT) {
			if (opIndex >= 0 && static_cast<size_t>(opIndex) < m_segments.size()) {
				m_segments.erase(m_segments.begin() + opIndex);
				accessor.Delete(opIndex, 1);
			}
		} else {
			if (opIndex >= 0 && static_cast<size_t>(opIndex) <= m_segments.size()) {
				m_segments.insert(m_segments.begin() + opIndex, it->entry);
				accessor.Insert(opIndex, 1);
				accessor.SetOption(opIndex, it->option);
			}
		}
	}
	m_pendingOps.clear();
}

paf::intrusive_ptr<paf::ui::filelist::CellSource> BasicSegmentSource::GetCellSource(
	int32_t index, int64_t id)
{
	if (index < 0 || static_cast<size_t>(index) >= m_segments.size())
		return paf::ui::filelist::SegmentSource::GetCellSource(index, id);
	return m_segments[static_cast<size_t>(index)]->cellSource;
}

} /* namespace filelist */
