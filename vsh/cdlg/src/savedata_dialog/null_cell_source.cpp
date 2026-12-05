/*
 * null_cell_source.cpp: count-driven FileList CellSource backed by a
 * NullVisualizerFactory (0x81014AE8..0x81014C70).
 */
#include "savedata_filelist.h"

namespace filelist {

static const char s_nullCellSourceTypeName[] = "null_cell_source";

bool NullCellSource::IsInherit(const char *type) const
{
	if (type == s_nullCellSourceTypeName)
		return true;
	return paf::ui::filelist::CellSource::IsInherit(type);
}

const char *NullCellSource::GetTypeName() const
{
	return s_nullCellSourceTypeName;
}

const char *NullCellSource::TypeName()
{
	return s_nullCellSourceTypeName;
}

NullCellSource::NullCellSource(const paf::common::SharedPtr<NullVisualizerFactory> &factory,
	int initialCount)
	: m_factory(factory),
	  m_pendingCount(initialCount),
	  m_focusIndex(0),
	  m_pendingFocus(-1)
{
}

void NullCellSource::SetFocus(int index, int align)
{
	m_focusIndex = index;
	m_pendingFocus = align;
}

NullCellSource::~NullCellSource()
{
}

bool NullCellSource::IsDirty()
{
	return (m_pendingCount != 0 || m_pendingFocus >= 0);
}

void NullCellSource::Update(paf::ui::filelist::CellListAccessor &accessor)
{
	if (m_pendingCount != 0) {
		uint32_t currentCount = accessor.GetNum();
		accessor.Delete(0, currentCount);
		accessor.Insert(0, static_cast<uint32_t>(m_pendingCount));
		m_pendingCount = 0;
	}
	if (m_pendingFocus >= 0) {
		accessor.SetFocus(m_focusIndex,
			static_cast<paf::ui::ListView::FocusAlignType>(m_pendingFocus), NULL);
		m_pendingFocus = -1;
	}
}

int64_t NullCellSource::GetID(int32_t index)
{
	return static_cast<int64_t>(index);
}

paf::intrusive_ptr<paf::ui::filelist::Visualizer> NullCellSource::GetVisualizer(
	paf::ui::filelist::VisualizerBindParam &param)
{
	if (m_factory.get() != NULL)
		return m_factory->CreateVisualizer(param.m_parent, param.m_index);
	return paf::ui::filelist::CellSource::GetVisualizer(param);
}

paf::math::v4 NullCellSource::GetVisualSize()
{
	if (m_factory.get() != NULL)
		return m_factory->GetCellSize();
	return paf::ui::filelist::CellSource::GetVisualSize();
}

} /* namespace filelist */
