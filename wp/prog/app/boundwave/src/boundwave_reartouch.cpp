#include "sh_heap.h"
#include "touch_sys.h"
#include <stdint.h>
#include <vector>

struct WpBoundWaveRearTouch {
	std::vector<int> m_prevIds;
	uint8_t m_hitRight;
	uint8_t m_hitLeft;
};

/* 0x81016940 */
__attribute__((noinline))
void wpBoundWaveRearTouchUpdate(WpBoundWaveRearTouch *rt, TouchPanel *panel)
{
	const SceTouchPanelInfo &info = panel->getPanelInfo();
	int center = (static_cast<int>(info.minAaX) + static_cast<int>(info.maxAaX)) / 2;
	int band = (static_cast<int>(info.maxAaX) - static_cast<int>(info.minAaX)) / 5;
	rt->m_hitRight = 0u;
	rt->m_hitLeft = 0u;

	TouchSlot *slots = NULL;
	unsigned int count = 0;
	std::vector<int> curIds;
	if (panel->getCurrentTouches(&slots, &count) != 0 && static_cast<int>(count) > 0) {
		int leftBound = center - band;
		int rightBound = center + band;
		for (int i = 0; i < static_cast<int>(count); ++i) {
			int id = static_cast<int>(slots[i].m_id);
			curIds.push_back(id);
			bool seen = false;
			for (size_t j = 0; j < rt->m_prevIds.size(); ++j) {
				if (rt->m_prevIds[j] == id) {
					seen = true;
					break;
				}
			}
			if (!seen) {
				int x = static_cast<int>(slots[i].m_x);
				if (x < center && x > leftBound)
					rt->m_hitLeft = 1u;
				else if (x >= center && x < rightBound)
					rt->m_hitRight = 1u;
			}
		}
	}
	rt->m_prevIds.swap(curIds);
}
