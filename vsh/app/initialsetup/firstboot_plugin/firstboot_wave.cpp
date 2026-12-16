/*
 * The first-boot wave effects' setup.
 */
#include <stdint.h>
#include <scetypes.h>
#include <graphics/drawobj/wave_switch_api.h>
#include <graphics/drawobj/effect_path.h>
#include "../initialsetup_plugin/initialsetup_plugin.h"
#include "firstboot_internal.h"

FirstBootWave::FirstBootWave()
	: m_prevWave(0), m_nextWave(0)
{
}

FirstBootWave::~FirstBootWave()
{
}

void FirstBootWave::Init()
{
	ScePafGraphics_3EB90427();
	scePafGraphicsUpdateCurrentWave(1, 0.0f);
}

void FirstBootWave::Term()
{
	ScePafGraphics_2665FBAA();
}
