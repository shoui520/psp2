/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): background page (0x37346133).
 */
#ifndef PANORAMA_BG_PAGE_H
#define PANORAMA_BG_PAGE_H

#include <plugin.h>
#include <std/string>
#include <vsh/cdlg/src/photoreview_dialog/src/dialog_page.h>

class PanoramaBgPage : public DialogPage {
public:
	PanoramaBgPage(paf::Plugin *plugin);
	virtual ~PanoramaBgPage();

	virtual int Open();
	virtual int Activate();

	paf::string m_templateName;
	int m_state;
};

#endif /* PANORAMA_BG_PAGE_H */
