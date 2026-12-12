#include "be_ts_engine.h"

bool BeTsEngine::QueueSequenceMark()
{
	int number;
	if (!m_pipeline || !m_playback || m_markPending || !m_marks.Add(0, &number))
		return false;
	m_markPending = true;
	return true;
}
