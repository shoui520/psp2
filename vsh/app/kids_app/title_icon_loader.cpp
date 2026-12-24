/*
 * TitleIconLoader (title_icon_loader.h).
 */
#include <stddef.h>
#include <std/new>
#include "../shell/src/livespace_db/lsdb_keys.h"
#include "title_icon_loader.h"

using namespace paf;

TitleIconLoader::TitleIconLoader(Plugin *plugin) : m_plugin(plugin), m_client(NULL)
{
}

TitleIconLoader::~TitleIconLoader()
{
	if (m_client != NULL) {
		delete m_client;
		m_client = NULL;
	}
}

int32_t TitleIconLoader::Find(const string *titleId, LsdbIconPtr *icon)
{
	if (m_client == NULL) {
		m_client = new AppInfoSClientG();

		int32_t error = m_client->Initialize();

		if (error != 0)
			return error;
	}
	return m_client->FindTitleIcon(titleId, icon, false);
}
