/*
 * SceNpMatching2: the handler factory of a server's connections.
 */

#include "np_matching2_internal.h"

ServerHandlerFactory::ServerHandlerFactory(Server *server)
{
	m_server = server;
}

ServerHandlerFactory::~ServerHandlerFactory()
{
}

/* a server's own connections get no notification worth handling */
Handler *ServerHandlerFactory::create(SceUShort16 type, SceUChar8 option)
{
	return new NullHandler;
}

Handler::~Handler()
{
}
