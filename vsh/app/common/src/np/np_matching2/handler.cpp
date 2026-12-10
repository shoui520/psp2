/*
 * SceNpMatching2: the handler factory of a server's connections.
 */

#include <skeleton.h>
#include "np_matching2_internal.h"

ServerHandlerFactory::ServerHandlerFactory(Server *server)
{
	m_server = server;
}

ServerHandlerFactory::~ServerHandlerFactory()
{
}

STUB_FUNC(Handler *, ServerHandlerFactory::create, (SceUShort16 type, SceUChar8 option))
