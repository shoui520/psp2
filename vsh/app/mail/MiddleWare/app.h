/* The message middleware: the modules it needs and its objects. */
#ifndef MAIL_MIDDLEWARE_APP_H
#define MAIL_MIDDLEWARE_APP_H

#include <module/module.h>
#include <scetypes.h>
#include "mw_types.h"

namespace msgmw {

class PowerTick;
class Server;

class App : public HeapObj {
public:
	App();
	virtual ~App();

	int Init();
	void Term();

	Server *m_server;		/* +0x04 */
	int m_webApiContexts[2];	/* +0x08: the libraries' contexts of NP's Web API */
	PowerTick *m_powerTick;		/* +0x10 */
	paf::Module *m_sqlite;		/* +0x14 */
};

/* one of the two contexts of NP's Web API */
int GetWebApiContext(int index);
/* the system does not suspend between them */
void AcquirePowerTick();
void ReleasePowerTick();
void SetPowerTickDisabled(int disabled);

}

#endif
