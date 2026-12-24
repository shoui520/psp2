/*
 * The page of the features that can be blocked. Names ours.
 */
#ifndef FEATURES_PAGE_H
#define FEATURES_PAGE_H

#include <stdint.h>
#include <plugin.h>
#include "app_page.h"
#include "features_view.h"

class FeaturesPage : public AppPage {
public:
	FeaturesPage(paf::Plugin *plugin);
	virtual ~FeaturesPage();

	virtual int Open();
	virtual int Close();
	virtual void OnInit(int32_t eventCode, paf::ui::Handler *handler, paf::ui::Event *event);
	virtual void OnDecide(int32_t eventCode, paf::ui::Handler *handler, paf::ui::Event *event);
	virtual void OnButton(int32_t eventCode, paf::ui::Handler *handler, paf::ui::Event *event);
	virtual void OnEvent(EventDispatcher *sender, int32_t event, void *arg);

	FeaturesView m_content;
};

#endif
