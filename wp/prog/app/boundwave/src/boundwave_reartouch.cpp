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
	int center = (static_cast<int>(info.minDispX) + static_cast<int>(info.maxDispX)) / 2;
	rt->m_hitRight = 0u;
	rt->m_hitLeft = 0u;
	int band = (static_cast<int>(info.maxDispX) - static_cast<int>(info.minDispX)) / 5;

	TouchSlot *slots;
	unsigned int count;
	std::vector<int> curIds;
	if (panel->getCurrentTouches(&slots, &count) != 0) {
		int num = static_cast<int>(count);
		if (num > 0) {
			int leftBound = center - band;
			int rightBound = center + band;
			for (int i = 0; i < num; ++i) {
				int id = static_cast<int>(slots[i].m_id);
				curIds.push_back(id);
				bool seen = false;
				for (std::vector<int>::iterator it = rt->m_prevIds.begin();
				     it != rt->m_prevIds.end(); ++it) {
					if (*it == id) {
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
	}
	rt->m_prevIds.swap(curIds);
}
