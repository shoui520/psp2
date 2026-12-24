/*
 * PsnMailPlugin: top-level application plugin subclassing MailPlugin
 * (0x81000000..0x81000454).
 */
#ifndef VSH_APP_MAIL_MAILCLIENTS_PSN_MAIL_PLUGIN_H
#define VSH_APP_MAIL_MAILCLIENTS_PSN_MAIL_PLUGIN_H

#include <plugin.h>
#include "controller/include/mail_plugin.h"

namespace mail {

class PsnMailPlugin : public MailPlugin {
public:
	explicit PsnMailPlugin(paf::Plugin *plugin);
	virtual ~PsnMailPlugin();

	virtual int32_t Initialize();
	virtual int32_t Finalize();
	virtual void OnMainThreadTick();

	static PsnMailPlugin *GetInstance();
	static PsnMailPlugin *s_instance;
};

} /* namespace mail */

#endif /* VSH_APP_MAIL_MAILCLIENTS_PSN_MAIL_PLUGIN_H */
