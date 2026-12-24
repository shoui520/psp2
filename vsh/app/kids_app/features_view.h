/*
 * The view of the features that can be blocked: the applications and the functions of the
 * system, in a list. Names ours.
 */
#ifndef FEATURES_VIEW_H
#define FEATURES_VIEW_H

#include <stdint.h>
#include <plugin.h>
#include <std/memory>
#include <std/vector>
#include <widget/w_file_list.h>
#include "app_view.h"
#include "kids_app_features.h"
#include "title_icon_loader.h"

class FeaturesView : public AppView {
public:
	FeaturesView(paf::Plugin *plugin);
	virtual ~FeaturesView();

	virtual void Create(paf::ui::Widget *root);
	virtual void Destroy();
	virtual void OnCancel();
	virtual void OnOk();
	virtual void OnConfirmYes();
	virtual void OnConfirmNo();
	/* the list's segments: the applications under the description, and the functions */
	virtual paf::intrusive_ptr<paf::ui::filelist::SegmentSource> CreateSegmentSource(
		paf::ui::Widget *parent);

	paf::ui::FileList *CreateFileList(paf::ui::Widget *parent, const paf::string &name);
	void CreateList();
	void CollectFeatures();

	TitleIconLoader *m_loader;
	paf::vector<KidsAppApplication> m_applications;
	paf::vector<KidsAppFunction> m_functions;
};

#endif
