/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): background page (0x37346133).
 */
#include <stddef.h>
#include <stdint.h>
#include <std/new>
#include <timer/timer.h>
#include <widget/core/widget.h>
#include <widget/w_scene.h>
#include "panorama_bg_page.h"

using namespace paf;
using namespace paf::ui;

#define PANORAMA_BG_PAGE_ID	0x37346133u
#define PANORAMA_BG_PRIORITY	0xE6u

PanoramaBgPage::PanoramaBgPage(Plugin *plugin)
	: DialogPage(plugin, IDParam("", PANORAMA_BG_PAGE_ID), Plugin::PageOpenParam()),
	  m_templateName()
{
	m_openParam.overwrite_draw_priority = PANORAMA_BG_PRIORITY;
}

PanoramaBgPage::~PanoramaBgPage()
{
}

void PanoramaBgPage::OnInit(int32_t type, Handler *self, Event *e)
{
	(void)type;
	(void)self;
	(void)e;
	Scene *root = GetRoot();

	if (root != NULL) {
		TemplateOpen(root, m_templateName);
		root->m_transition_complete = false;
		root->m_transition = 0xff;
		root->DoTransitionReverse_core(0.0f, true);
		ScePafWidget_4588699E(root, NULL, 2, 0.0f, NULL);
		Timer *t = new Timer(200.0f, 0, 0, -1, NULL);

		if (!root->m_transition_complete) {
			root->m_transition = 0xff;
			root->m_transition_complete = true;
			root->DoTransition_core(0.0f, true);
		}
		ScePafWidget_FF5BC957(root, t, 2, 0.0f, NULL);
	}
}

void PanoramaBgPage::OnHidden()
{
	Close();
}
