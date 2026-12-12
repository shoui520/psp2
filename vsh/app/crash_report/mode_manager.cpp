/*
 * mode_manager.cpp: ModeBase and hierarchical ModeManager for SceCrashReport.
 */
#include "crash_report.h"
#include <common/main_thread_call_list.h>

using namespace paf;

const char *ModeBase::s_className = "ModeBase";

const char *ModeBase::GetName()
{
	return s_className;
}

ModeBase::ModeBase()
{
}

ModeBase::~ModeBase()
{
}

ModeManager::ModeManager(const ModeTable &table) : ModeTable(table)
{
	m_nextMode = MODE_MANAGER_NONE;
	m_currentMode = MODE_MANAGER_NONE;
	m_previousMode = MODE_MANAGER_NONE;
	if (count != 0)
		m_modes.reserve(count);
	for (int i = 0; i < count; i++)
		m_modes.push_back(NULL);
	common::MainThreadCallList::Register(UpdateCallback, this);
}

void ModeManager::Update()
{
	int next = m_nextMode;
	if (next < 0)
		return;

	int mode = m_currentMode;
	if (mode != next) {
		if (mode != MODE_MANAGER_NONE) {
			int leave = 1;
			for (;;) {
				int up = next;
				while (up != MODE_MANAGER_NONE) {
					if (mode == up)
						leave = 0;
					up = entries[up].parent;
				}
				if (leave == 0)
					break;
				if (m_modes[mode] != NULL) {
					delete m_modes[mode];
					m_modes[mode] = NULL;
				}
				mode = entries[mode].parent;
			}
		}
		while (mode != next) {
			int child = next;
			for (int up = entries[next].parent; mode != up; up = entries[up].parent)
				child = up;
			mode = child;
			if (m_modes[mode] == NULL)
				m_modes[mode] = entries[mode].create();
		}
		int previous = m_currentMode;
		m_currentMode = next;
		m_previousMode = previous;
	}
	OnUpdate();
}

ModeManager::~ModeManager()
{
	common::MainThreadCallList::Unregister(UpdateCallback, this);
	ChangeMode(MODE_MANAGER_EXIT);
	Update();
}

void ModeManager::UpdateCallback(void *manager)
{
	((ModeManager *)manager)->Update();
}
