/*
 * Looks up applications' icons in the application database. Names ours.
 */
#ifndef TITLE_ICON_LOADER_H
#define TITLE_ICON_LOADER_H

#include <stdint.h>
#include <plugin.h>
#include <std/string>
#include "../shell/src/livespace_db/appinfo_sclient_g.h"

class TitleIconLoader {
public:
	TitleIconLoader(paf::Plugin *plugin);
	~TitleIconLoader();

	int32_t Find(const paf::string *titleId, LsdbIconPtr *icon);

	paf::Plugin *m_plugin;
	AppInfoSClientG *m_client;
};

#endif
